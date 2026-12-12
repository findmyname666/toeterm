# toeterm
Terminal emulator for Sailfish OS, based on ThumbTerm and FingerTerm

## Tests and releases

Run `node --test tests/*.test.cjs` to check clipboard paste handling. GitHub Actions also builds aarch64 and armv7hl RPMs with the Sailfish OS 5.1.0.11 Platform SDK on branch pushes and pull requests. An additional aarch64 build checks compatibility with the 5.2.0.15 SDK image. Each RPM build checks that the executable reports the package version.

To publish a release, update `VER` and `REL` in `toeterm.pro` and the matching `Version` and `Release` fields in `rpm/toeterm.spec`. Push a new tag named `v<version>-<release>` on that commit. After all three builds pass, the release workflow publishes the two 5.1.0.11 RPMs, the matching source archive, and SHA-256 checksums.

For a test release, use an RPM release of `0.rc.N` and tag the commit `v<version>-rc.N`. GitHub marks it as a prerelease. A stable RPM with the same version and release `1` upgrades the candidate.
