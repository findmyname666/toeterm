import importlib.util
import json
from pathlib import Path
import unittest
from unittest.mock import patch


path = Path(__file__).resolve().parents[1] / ".github/scripts/merged-prs.py"
spec = importlib.util.spec_from_file_location("merged_prs", path)
merged_prs = importlib.util.module_from_spec(spec)
spec.loader.exec_module(merged_prs)


class MergePushTests(unittest.TestCase):
    def test_batch_with_direct_commits_and_unrelated_pull_requests(self):
        def pr(number, sha, branch="safety", merged=True):
            return {"number": number, "merge_commit_sha": sha,
                    "merged_at": "today" if merged else None, "base": {"ref": branch}}

        with patch.object(merged_prs, "output", side_effect=[
            json.dumps([[pr(101, "one"), pr(201, "two", "other")],
                        [pr(202, "two", merged=False), pr(303, "three")]]),
            json.dumps([[{"filename": ".github/workflows/test.yml"}]]),
            json.dumps([[{"filename": "README.md"}], [{"filename": "qml/Main.qml"}]]),
        ]) as calls:
            candidates = merged_prs.candidates(["one", "two", "three", "four"], "safety", "owner/repo")
        self.assertEqual(candidates, [
            {"revision": "three", "pr": "303"},
        ])
        self.assertEqual(calls.call_args_list[0].args, (
            "gh", "api", "--paginate", "--slurp",
            "repos/owner/repo/pulls?base=safety&state=closed&per_page=100"))

    def test_removed_renamed_and_non_app_files(self):
        for change, expected in [
            ({"filename": "src/old.cpp", "status": "removed"}, True),
            ({"filename": "tests/old.qml", "previous_filename": "qml/old.qml"}, True),
            ({"filename": "rpm/toeterm.spec"}, True),
            ({"filename": "rpm/toeterm.changes"}, True),
            ({"filename": "LICENSE"}, True),
            ({"filename": "tests/terminal-tests.cpp"}, False),
            ({"filename": "README.md"}, False),
        ]:
            with self.subTest(change=change), patch.object(
                    merged_prs, "output", return_value=json.dumps([[change]])):
                self.assertEqual(merged_prs.changes_app("owner/repo", 1), expected)


if __name__ == "__main__":
    unittest.main()
