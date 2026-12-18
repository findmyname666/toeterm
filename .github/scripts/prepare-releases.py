"""Prepare the exact packaging commits and RPM tag names for the release matrix."""
import json
import os
from pathlib import Path
import re
import runpy
import subprocess

tools = Path(__file__).resolve().parent
merged_prs = runpy.run_path(str(tools / "merged-prs.py"))


def git(*args):
    return subprocess.check_output(["git", *args], text=True).strip()


def installed_history(head):
    history = []
    for sha in git("rev-list", "--first-parent", head).splitlines():
        # Older installations used a separate shell allocator.
        markers = (".github/scripts/prepare-releases.py", ".github/scripts/tag-candidate.sh")
        if not any(subprocess.run(["git", "cat-file", "-e", f"{sha}:{path}"],
                                  stderr=subprocess.DEVNULL).returncode == 0 for path in markers):
            break
        history.append(sha)
    return list(reversed(history))


def unpublished_candidates(env):
    history = installed_history(env["GITHUB_SHA"])
    repo = env["GITHUB_REPOSITORY"]
    releases = json.loads(subprocess.check_output([
        "gh", "api", "--paginate", "--slurp", f"repos/{repo}/releases?per_page=100"]))
    published = {release["tag_name"] for page in releases for release in page
                 if not release["draft"]}
    reserved = {}
    records = git("for-each-ref", "--format=%(refname:short) %(parent) %(subject)",
                  "refs/tags/v*-0.rc.*")
    for record in records.splitlines():
        match = re.fullmatch(r"(\S+) (\w+) Package PR #\d+ from \2", record)
        if match:
            tag, sha = match.groups()
            reserved[sha] = tag

    missing = [sha for sha in history if sha not in reserved]
    new = {}
    if missing:
        for item in merged_prs["candidates"](missing, env["GITHUB_REF_NAME"], repo):
            new[item["revision"]] = item
    packages = []
    for sha in history:
        if sha in reserved:
            tag = reserved[sha]
            if tag not in published:
                packages.append({"revision": git("rev-parse", tag + "^{commit}"), "tag": tag})
        elif sha in new:
            packages.append(new[sha])
    return packages


def create_object(repo, kind, payload):
    return json.loads(subprocess.check_output(
        ["gh", "api", f"repos/{repo}/git/{kind}", "--input", "-"],
        input=json.dumps(payload), text=True))["sha"]


def read_spec(revision):
    return subprocess.check_output(
        ["git", "show", f"{revision}:rpm/toeterm.spec"], text=True)


def package_candidate(candidate, env):
    sha, number = candidate["revision"], candidate["pr"]
    repo = env["GITHUB_REPOSITORY"]
    height = git("rev-list", "--first-parent", "--count", sha)
    release = f"0.rc.{height}"
    spec = read_spec(sha)
    version = re.search(r"^Version:[ \t]*(\S+)", spec, re.MULTILINE)[1]
    occupied = git("tag", "--list", f"v{version}-{release}", f"v{version}-rc.{height}")
    if env["GITHUB_REF_NAME"] != env["DEFAULT_BRANCH"] or occupied:
        release += f".{number}"

    revision = package_revision(repo, sha, spec, release, f"Package PR #{number} from {sha}")
    return {"revision": revision, "tag": f"v{version}-{release}"}


def packaging_files(sha, spec, release):
    files = []
    for path, content, pattern, replacement in [
        ("rpm/toeterm.spec", spec, r"^Release:[^\n]*", f"Release:    {release}"),
        ("toeterm.pro", subprocess.check_output(["git", "show", f"{sha}:toeterm.pro"], text=True),
         r"^REL = [^\n]*", f"REL = {release}"),
    ]:
        updated, count = re.subn(pattern, replacement, content, flags=re.MULTILINE)
        if count != 1:
            raise ValueError(f"Expected one release field in {path} at {sha}")
        files.append({"path": path, "type": "blob", "mode": "100644", "content": updated})

    return files


def package_revision(repo, sha, spec, release, message):
    files = packaging_files(sha, spec, release)
    # Upload objects without creating a branch. The tag action attaches the ref.
    tree = create_object(repo, "trees", {"base_tree": git("rev-parse", sha + "^{tree}"),
                                         "tree": files})
    identity = {"name": "github-actions[bot]",
                "email": "41898282+github-actions[bot]@users.noreply.github.com",
                "date": git("show", "-s", "--format=%cI", sha)}
    return create_object(repo, "commits", {"tree": tree, "parents": [sha],
                                          "message": message,
                                          "author": identity, "committer": identity})


def prepare(env):
    if env["GITHUB_REF_TYPE"] == "tag":
        version = git("show", "HEAD:rpm/toeterm.spec")
        fields = dict(line.split(":", 1) for line in version.splitlines()
                      if line.startswith(("Version:", "Release:")))
        tag = f"v{fields['Version'].strip()}-{fields['Release'].strip()}"
        if tag != env["GITHUB_REF_NAME"]:
            raise ValueError(f"Expected tag {tag}")
        return [{"tag": tag, "revision": git("rev-parse", "HEAD")}]

    return [candidate if "tag" in candidate else package_candidate(candidate, env)
            for candidate in unpublished_candidates(env)]


if __name__ == "__main__":
    packages = prepare(os.environ)
    with open(os.environ["GITHUB_OUTPUT"], "a") as out:
        print("packages=" + json.dumps(packages, separators=(",", ":")), file=out)
