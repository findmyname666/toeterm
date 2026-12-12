# toeterm
Terminal emulator for Sailfish OS, based on ThumbTerm and FingerTerm

## Tests and releases

Run `node --test tests/*.test.cjs` to check clipboard paste handling. GitHub Actions also builds aarch64 and armv7hl RPMs with the Sailfish OS 5.1.0.11 Platform SDK on branch pushes and pull requests. The RPM build checks that the executable reports the package version.

To publish a release, update `VER` and `REL` in `toeterm.pro` and the matching `Version` and `Release` fields in `rpm/toeterm.spec`. Push a new tag named `v<version>-<release>` on that commit. After both builds pass, the release workflow publishes the two RPMs, the matching source archive, and SHA-256 checksums.
