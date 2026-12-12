"""List merged PRs introduced by a branch push in commit order."""
import json
from urllib.parse import urlencode
import subprocess


def output(*args):
    return subprocess.check_output(args, text=True)


APP_DIRECTORIES = ("src/", "qml/", "data/", "icons/", "images/", "translations/")
APP_FILES = {"toeterm.pro", "toeterm.desktop", "resources.qrc", "qml.qrc", "rpm/toeterm.spec",
             "rpm/toeterm.changes", "LICENSE"}


def changes_app(repository, number):
    # The PR-wide file list also covers multi-commit rebase merges.
    pages = json.loads(output("gh", "api", "--paginate", "--slurp",
                              f"repos/{repository}/pulls/{number}/files?per_page=100"))
    for page in pages:
        for change in page:
            for path in (change["filename"], change.get("previous_filename", "")):
                if path in APP_FILES or path.startswith(APP_DIRECTORIES):
                    return True
    return False


def candidates(commits, branch, repository):
    # Read the PR records directly. The commit-to-PR association can lag a merge.
    query = urlencode({"base": branch, "state": "closed", "per_page": 100})
    pages = json.loads(output("gh", "api", "--paginate", "--slurp",
                              f"repos/{repository}/pulls?{query}"))
    merged = {pr["merge_commit_sha"]: pr["number"] for page in pages for pr in page
              if pr["merged_at"] and pr["base"]["ref"] == branch}
    return [{"revision": sha, "pr": str(merged[sha])} for sha in commits
            if sha in merged and changes_app(repository, merged[sha])]
