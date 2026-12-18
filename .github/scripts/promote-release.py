"""Plan a stable RPM release from a tested candidate."""
import json
import os
from pathlib import Path
import re
import runpy
import subprocess


packaging = runpy.run_path(str(Path(__file__).with_name("prepare-releases.py")))
git = packaging["git"]


def api(repo, path, *args):
    return json.loads(subprocess.check_output(
        ["gh", "api", f"repos/{repo}/{path}", *args], text=True))


def version_tuple(version):
    return tuple(map(int, version.split(".")))


def previous_stable(repo, version):
    pages = api(repo, "releases?per_page=100", "--paginate", "--slurp")
    prior = []
    for page in pages:
        for release in page:
            if release["draft"] or release["prerelease"]:
                continue
            match = re.fullmatch(r"v(\d+\.\d+\.\d+)-([1-9]\d*)", release["tag_name"])
            if match:
                key = (version_tuple(match[1]), int(match[2]))
                if key < (version_tuple(version), 1):
                    prior.append((key, release["tag_name"]))
    return max(prior)[1] if prior else None


def read_spec(revision):
    return subprocess.check_output(
        ["git", "show", f"{revision}:rpm/toeterm.spec"]).decode("utf-8")


def check_packaging_commit(revision, parent, release):
    if git("rev-list", "--parents", "-n", "1", revision).split() != [revision, parent]:
        raise ValueError(f"{revision} must have exactly the expected source parent")
    files = packaging["packaging_files"](parent, read_spec(parent), release)
    paths = set(git("diff", "--name-only", "-z", "--no-renames", parent, revision).split("\0")) - {""}
    if not paths.issubset({file["path"] for file in files}):
        raise ValueError(f"{revision} changes files outside RPM packaging")
    for file in files:
        actual = subprocess.check_output(
            ["git", "show", f"{revision}:{file['path']}"])
        mode = git("ls-tree", revision, "--", file["path"]).split()[0]
        if mode != file["mode"] or actual != file["content"].encode("utf-8"):
            raise ValueError(f"{file['path']} differs from the expected RPM packaging")


def prepare(env):
    repo = env["GITHUB_REPOSITORY"]
    candidate = env["CANDIDATE_TAG"]
    match = re.fullmatch(r"v(\d+\.\d+\.\d+)-(0\.rc\.\d+(?:\.\d+)?)", candidate)
    if not match:
        raise ValueError("Enter a candidate tag of the form v1.9.18-0.rc.187")

    release = api(repo, f"releases/tags/{candidate}")
    if release["draft"] or not release["prerelease"]:
        raise ValueError("The candidate must be a published prerelease")

    revision = api(repo, f"commits/refs/tags/{candidate}")["sha"]
    ref = f"refs/tags/{candidate}"
    if git("rev-parse", f"{ref}^{{commit}}") != revision:
        raise ValueError("The candidate tag changed after checkout")
    version, rpm_release = match.groups()
    if git("show", "-s", "--format=%s", revision).startswith("Package PR #"):
        source = git("rev-parse", f"{revision}^")
        check_packaging_commit(revision, source, rpm_release)
    else:
        source = revision
    if subprocess.run(["git", "merge-base", "--is-ancestor", source, "HEAD"]).returncode != 0:
        raise ValueError("The candidate source must belong to the default branch history")

    spec = read_spec(revision)
    project = git("show", f"{revision}:toeterm.pro")
    expected = ((spec, "Version:", version), (spec, "Release:", rpm_release),
                (project, "VER =", version), (project, "REL =", rpm_release))
    for content, field, value in expected:
        if re.findall(rf"^{re.escape(field)}[ \t]*(\S+)[ \t]*$", content, re.M) != [value]:
            raise ValueError(f"{field} in the candidate does not match {candidate}")

    tag = f"v{version}-1"
    refs = api(repo, f"git/matching-refs/tags/{tag}")
    stable = None
    if any(entry["ref"] == f"refs/tags/{tag}" for entry in refs):
        stable = api(repo, f"commits/refs/tags/{tag}")["sha"]
        try:
            check_packaging_commit(stable, revision, "1")
        except (ValueError, subprocess.CalledProcessError) as error:
            raise ValueError(f"{tag} already exists and does not match {candidate}") from error

    if env["PREVIEW"] == "true":
        fields = ["-f", f"tag_name={tag}", "-f", f"target_commitish={stable or revision}"]
        previous = previous_stable(repo, version)
        if previous:
            fields += ["-f", f"previous_tag_name={previous}"]
        notes = api(repo, "releases/generate-notes", *fields)
        with open(env["GITHUB_STEP_SUMMARY"], "a") as summary:
            print(f"## Preview of {tag}\n\nCandidate `{candidate}` at `{revision}`\n\n"
                  f"{notes['body']}", file=summary)
        return

    if stable is None:
        stable = packaging["package_revision"](
            repo, revision, spec, "1", f"Promote {candidate} to {tag}")
    # The publisher checks that any existing tag points to this exact commit.
    with open(env["GITHUB_OUTPUT"], "a") as out:
        print(f"tag={tag}\nrevision={stable}", file=out)


if __name__ == "__main__":
    prepare(os.environ)
