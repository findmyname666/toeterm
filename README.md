# toeterm
Terminal emulator for Sailfish OS, based on ThumbTerm and FingerTerm

## Tests

Run `node --test tests/*.test.cjs` to check clipboard paste handling. GitHub Actions also builds aarch64 and armv7hl RPMs with the Sailfish OS 5.1.0.11 Platform SDK on branch pushes and pull requests. An additional aarch64 build checks compatibility with the 5.2.0.15 SDK image. Each RPM build checks that the executable reports the package version.

See [Releases](RELEASING.md) for automatic prereleases and stable release instructions.
