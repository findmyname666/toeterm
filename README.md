# toeterm
Terminal emulator for Sailfish OS, based on ThumbTerm and FingerTerm

## Selecting and copying terminal text

Open the top-right menu and expand **Settings**. Both selection switches are off by default.

- Enable **Double-tap to select** to highlight a token in the terminal output in any drag mode, with the keyboard awake, faded, or switched off. For example, tapping twice on `config` in `cat ~/.ssh/config` selects `~/.ssh/config`. Selection stops at whitespace or the edge of the displayed row. Keyboard keys and the cursor highlight box keep their usual behavior.
- With double-tap enabled, a single tap in the output waits briefly before waking or fading the keyboard. A double-tap leaves the keyboard in its current state.
- For an exact range, set **Drag mode** to **Select**, fade the keyboard if it is awake, and drag across the text.
- Tap **Copy** in the top-right menu to copy the selection. Enable **Copy on selection** to copy immediately after a successful double-tap selection or when you lift your finger after a drag selection. This replaces the previous clipboard contents.

## Tests

Run `node --test tests/*.test.cjs` to check tap recognition and clipboard paste handling. RPM builds run the headless C++ terminal tests. To test automatic copying through Qt’s clipboard API, run `QT_QPA_PLATFORM=offscreen ./terminal-tests --clipboard` with the Qt offscreen platform plugin installed. GitHub Actions also builds aarch64 and armv7hl RPMs with the Sailfish OS 5.1.0.11 Platform SDK on branch pushes and pull requests. An additional aarch64 build checks compatibility with the 5.2.0.15 SDK image. Each RPM build checks that the executable reports the package version.

See [Releases](RELEASING.md) for automatic prereleases and stable release instructions.
