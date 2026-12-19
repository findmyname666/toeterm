# Releases

A merged PR that changes the application or its packaging gets one tag matching the RPM version and release, such as `v1.9.18-0.rc.2`. Workflow-only, documentation-only and test-only PRs skip publication. Candidate numbers are reserved in first-parent order on the target branch before the builds run in parallel. Each candidate tags the packaging commit used for the RPMs. GitHub publishes it as a prerelease after the SDK checks pass.

Repository administrators can promote a published candidate from **Actions → Promote a release candidate → Run workflow** on the default branch. Enter the candidate tag, such as `v1.9.18-0.rc.187`. Leave **Preview** selected to see the proposed stable tag and changelog in the run summary. Clear **Preview** on a new run to publish the stable release.

The workflow uses the selected candidate as the source, sets both RPM release fields to `1`, and runs the normal package and publication checks. For version 1.9.18 the stable tag is `v1.9.18-1`. To retry a failed promotion, run all jobs or start a new run so GitHub checks administrator permissions again. Set the next application version before starting another candidate cycle after a stable release.

Stable release notes cover changes since the previous published stable release. The first stable release uses GitHub’s cumulative notes. Candidates compare against the previous published candidate for the same version, or the previous stable release at the start of a new cycle.

The Sailfish app template runs the prerelease process. ToeTerm’s watched paths, qmake release field, tests, and build targets are in `.github/sailfish-release.json`. Run **Actions → Prerelease → Run workflow** to preview unpublished candidates for a branch. The preview creates no tags or releases. Each release includes the RPMs, matching source and SHA256 checksums.
