import json
import os
from pathlib import Path
import runpy
import subprocess
import tempfile
import unittest
from unittest.mock import patch


workflow = runpy.run_path(str(Path(__file__).resolve().parents[1] /
                              ".github/scripts/prepare-releases.py"))


class ReleaseOrderTests(unittest.TestCase):
    def test_newer_push_starts_first(self):
        def git(*args):
            return subprocess.check_output(["git", *args], text=True, stderr=subprocess.PIPE).strip()

        with tempfile.TemporaryDirectory() as tmp, patch.dict(os.environ, {
            "GIT_CONFIG_COUNT": "1", "GIT_CONFIG_KEY_0": "commit.gpgsign",
            "GIT_CONFIG_VALUE_0": "false",
        }):
            root = Path(tmp)
            git("init", "--bare", str(root / "remote"))
            git("clone", str(root / "remote"), str(root / "repo"))
            original = Path.cwd()
            os.chdir(root / "repo")
            try:
                git("config", "user.name", "Test")
                git("config", "user.email", "test@example.invalid")
                Path("rpm").mkdir()
                Path("rpm/toeterm.spec").write_text("Version: 1.9.18\nRelease: 0.rc.1\n")
                Path("toeterm.pro").write_text("REL = 0.rc.1\n")
                git("add", ".")
                git("commit", "-m", "Base")
                Path(".github/scripts").mkdir(parents=True)
                Path(".github/scripts/tag-candidate.sh").touch()
                git("add", ".")
                git("commit", "-m", "Older merge")
                older = {"revision": git("rev-parse", "HEAD"), "pr": "10"}
                git("commit", "--allow-empty", "-m", "Newer merge")
                newer = {"revision": git("rev-parse", "HEAD"), "pr": "11"}
                env = dict(os.environ, GITHUB_REF_TYPE="branch", GITHUB_REF_NAME="master",
                           DEFAULT_BRANCH="master", GITHUB_SHA=newer["revision"], GITHUB_REPOSITORY="owner/repo")
                visible = [newer]
                releases = []
                real_output = subprocess.check_output

                def output(args, **kwargs):
                    if args[0] == "gh":
                        return json.dumps([releases]).encode()
                    return real_output(args, **kwargs)

                def create_object(repo, kind, payload):
                    # Materialize the Git Data API payload in the local object database.
                    if kind == "trees":
                        with patch.dict(os.environ, GIT_INDEX_FILE=str(root / "package-index")):
                            git("read-tree", payload["base_tree"])
                            for entry in payload["tree"]:
                                blob = real_output(["git", "hash-object", "-w", "--stdin"],
                                                   input=entry["content"], text=True).strip()
                                git("update-index", "--cacheinfo", entry["mode"], blob, entry["path"])
                            return git("write-tree")
                    self.assertEqual(kind, "commits")
                    identity = {f"GIT_{role.upper()}_{field.upper()}": value
                                for role in ("author", "committer")
                                for field, value in payload[role].items()}
                    with patch.dict(os.environ, identity):
                        return git("commit-tree", payload["tree"], "-p", payload["parents"][0],
                                   "-m", payload["message"])

                def candidates(commits, branch, repo):
                    return [item for item in visible if item["revision"] in commits]

                with patch.dict(workflow["merged_prs"], candidates=candidates), patch.object(
                        subprocess, "check_output", side_effect=output), patch.dict(
                            workflow["prepare"].__globals__, create_object=create_object):
                    side, = workflow["prepare"](dict(env, GITHUB_REF_NAME="testing"))
                    self.assertEqual(side["tag"], "v1.9.18-0.rc.3.11")
                    latest, = workflow["prepare"](env)
                    self.assertEqual(latest["tag"], "v1.9.18-0.rc.3")
                    self.assertEqual(workflow["prepare"](env), [latest])
                    git("tag", latest["tag"], latest["revision"])
                    # The older PR becomes visible after the newer tag exists.
                    visible.insert(0, older)
                    first, retry = workflow["prepare"](env)
                    self.assertEqual(first["tag"], "v1.9.18-0.rc.2")
                    git("tag", first["tag"], first["revision"])
                    self.assertEqual(retry, latest)
                    self.assertIn("Release:    0.rc.2", git("show", first["tag"] + ":rpm/toeterm.spec"))
                    self.assertEqual(git("show", first["tag"] + ":toeterm.pro"), "REL = 0.rc.2")
                    self.assertEqual(git("rev-parse", first["tag"] + "^"), older["revision"])
                    self.assertEqual(git("rev-parse", latest["tag"] + "^"), newer["revision"])
                    # A later push recovers a cancelled or partially uploaded release,
                    # even if neither PR is returned by discovery on that run.
                    visible.clear()
                    releases.extend([{"tag_name": first["tag"], "draft": True},
                                     {"tag_name": latest["tag"], "draft": False}])
                    self.assertEqual(workflow["prepare"](env), [first])
                    releases[0]["draft"] = False
                    self.assertEqual(workflow["prepare"](env), [])
            finally:
                os.chdir(original)
