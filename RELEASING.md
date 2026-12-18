# Releases

A merged PR that changes the application or its packaging gets one tag matching the RPM version and release, such as `v1.9.18-0.rc.2`. Workflow-only, documentation-only and test-only PRs skip publication. Candidate numbers are reserved in first-parent order on the target branch before the builds run in parallel. Each candidate tags the packaging commit used for the RPMs. GitHub publishes it as a prerelease after the SDK checks pass.

To promote a tested candidate, branch from its tag. Keep the same version and change both `REL` in `toeterm.pro` and `Release` in `rpm/toeterm.spec` to `1` for the first stable release. Commit those edits, then push the matching tag. For version 1.9.18:

```sh
git tag -a v1.9.18-1 -m "ToeTerm 1.9.18 stable"
git push origin refs/tags/v1.9.18-1
```

The stable tag rebuilds the RPMs and publishes them with their checksums and matching source. RPM orders release `1` above `0.rc.N`. Set the next application version before starting another candidate cycle after a stable release.

Stable release notes cover changes since the previous published stable release. The first stable release uses GitHub’s cumulative notes. Candidates compare against the previous published candidate for the same version, or the previous stable release at the start of a new cycle.
