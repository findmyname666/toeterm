"""Prepare stable ToeTerm packaging and verify manually pushed RPM tags."""
import json
import os
from pathlib import Path
import re
import subprocess


def git(*args):
    return subprocess.check_output(["git", *args], text=True).strip()


def create_object(repo, kind, payload):
    return json.loads(subprocess.check_output(
        ["gh", "api", f"repos/{repo}/git/{kind}", "--input", "-"],
        input=json.dumps(payload), text=True))["sha"]


def read_spec(revision):
    return subprocess.check_output(
        ["git", "show", f"{revision}:rpm/toeterm.spec"], text=True)


def packaging_files(sha, spec, release):
    files = []
    for path, content, pattern, replacement in [
        ("rpm/toeterm.spec", spec, r"^Release:[^\n]*", f"Release:    {release}"),
        ("toeterm.pro", subprocess.check_output(["git", "show", f"{sha}:toeterm.pro"], text=True),
         r"^REL[ \t]*=[^\n]*", f"REL = {release}"),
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
    fields = dict(line.split(":", 1) for line in read_spec("HEAD").splitlines()
                  if line.startswith(("Version:", "Release:")))
    tag = f"v{fields['Version'].strip()}-{fields['Release'].strip()}"
    if tag != env["GITHUB_REF_NAME"]:
        raise ValueError(f"Expected tag {tag}")
    return [{"tag": tag, "revision": git("rev-parse", "HEAD")}]


if __name__ == "__main__":
    packages = prepare(os.environ)
    with open(os.environ["GITHUB_OUTPUT"], "a") as out:
        print("packages=" + json.dumps(packages, separators=(",", ":")), file=out)
