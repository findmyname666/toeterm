# ToeTerm

ToeTerm is a terminal emulator for Sailfish OS, based on ThumbTerm and FingerTerm. Use the touch keyboard or a physical keyboard to type into your shell. You can scroll back through output, select text to copy, and save commands as actions.

Tap the light in the **top-right corner** to open the menu. Expand **Settings** for terminal and keyboard preferences. **Actions**, **URL grabber**, **Keyboard layout**, and **Color scheme** have their own sections. The pull-down menu offers **New window** for a separate terminal session and **About** for the version, terminal dimensions, charset, and configuration directory.

## Starting a session

| Feature | Default | How to use or configure it |
| --- | --- | --- |
| Startup shell | Your account’s shell | Set **Settings → Startup shell (ToeTerm only)** to an installed executable path. Open a new window to use it. Clear the field to use your account’s shell again. Stored in `gen/execCmd`. |
| Tab completion | Provided by the running shell | ToeTerm sends Tab to the foreground program. At a shell prompt, your shell and its startup files determine which commands, aliases, and functions it can complete. |
| Terminal capabilities | `TERM=xterm-256color`, `COLORTERM=truecolor` | Applications can use ANSI colors, the 256-color palette, and explicit RGB colors. Override the advertised values for new sessions with `terminal/envVarTERM` and `terminal/envVarCOLORTERM`. |
| Text encoding | UTF-8 | **Settings → Charset** also offers ISO 8859-1, Windows-1252, Macintosh, KOI8-R, KOI8-U and **Custom**. Enter a supported codec name and press Enter to apply it. Stored in `terminal/charset`. |
| Terminal bell | Visual flash on | Set `gen/visualBell=false` to turn off the flash when a program sends the bell character. |

From a shell, `toeterm` opens a window, `toeterm --version` prints the installed version, and `toeterm --help` prints usage. Use an executable path such as `toeterm -e /bin/sh` to override the startup shell for one session. The current launcher reads only the argument immediately after `-e`. Use a path without spaces and an executable wrapper script if the program needs arguments.

When starting your account’s shell, ToeTerm adds a login flag for bash, dash, fish, zsh, and tcsh. An explicit startup path or `-e` starts the executable without that flag. Even with the same shell, the choice can change which startup files run and which aliases are available.

## Keyboard and layouts

| Setting | Default | Behavior |
| --- | --- | --- |
| **Keyboard behavior** · `ui/vkbShowMethod` | Move (`move`) | **Move** shifts the terminal when necessary to keep the cursor above the awake keyboard. **Fade** dims the output and shows a separate box with the cursor line. **Off** hides the on-screen keyboard. |
| **Keyboard delay** · `ui/keyboardFadeOutDelay` | 4 seconds (`4000` ms) | To keep the keyboard awake after typing, move the slider all the way right to **No delay** (`0`). You can still fade it with a tap above the keyboard. |
| **Highlight box extra lines** · `ui/showExtraLinesFromCursor` | 2 | While the keyboard is awake in **Fade** mode, the box shows the cursor line plus 0–10 lines above it. |
| **Highlight box position** · `ui/dockLineviewToTop` | Bottom (`false`) | Place the cursor-line box above the keyboard or at the top of the screen. |
| **Keyboard feedback** · `ui/keyPressFeedback` | On | Toggle vibration on key press and release. Keys also show a brief outline when pressed. With the keyboard awake, single-character keys other than Space can show an enlarged preview. |
| **Keyboard layout** · `ui/keyboardLayout` | English (`english`), all layouts enabled | Enable the layouts you want in **Keyboard layout**. Swipe left or right along the spacebar to cycle between enabled layouts. At least one stays enabled. |

The bundled layouts are English, Finnish, French, German, QWERTZ, and Russian. Each has an **extra** variant with function keys. Tap Shift, Ctrl, or Alt once to apply it to the next key, twice to lock it, and again to release it. You can also hold a modifier while pressing another key. Hold an arrow, Page Up, Page Down, Enter, Backspace, or Delete to repeat it. Navigation keys can send input while the keyboard stays faded.

## Scrolling and gestures

Tap the terminal above an awake keyboard to fade it, then drag. Choose what the drag does under **Settings → Drag mode** (`ui/dragMode`).

| Mode | What happens |
| --- | --- |
| **Scroll** (`scroll`, default) | Drag vertically to read up to 300 lines of terminal history. Typing returns to live output. Full-screen programs using the alternate screen manage their own history. |
| **Select** (`select`) | Drag across characters or lines to select an exact range. A tap above the faded keyboard leaves it faded so you can select again. Changing drag mode clears the selection. |
| **Gestures** (`gestures`) | A long swipe sends a key sequence to the foreground program. Its response depends on its key bindings. |

| Swipe | Default input | Command setting | On-screen label setting |
| --- | --- | --- | --- |
| Up | Page Down | `gestures/panUpCommand` | `gestures/panUpTitle` |
| Down | Page Up | `gestures/panDownCommand` | `gestures/panDownTitle` |
| Left | Alt+Right | `gestures/panLeftCommand` | `gestures/panLeftTitle` |
| Right | Alt+Left | `gestures/panRightCommand` | `gestures/panRightTitle` |

## Selecting and copying terminal text

You can select text in live output or scrollback. Both switches below are in **Settings** and are off by default.

- **Double-tap to select** (`ui/doubleTapSelect`). Tap twice on `config` in `cat ~/.ssh/config` to select `~/.ssh/config`. Selection stops at whitespace or the edge of the displayed row. This works in any drag mode with the keyboard awake, faded, or switched off. Keys and the cursor highlight box keep their usual behavior. A double-tap leaves the keyboard as it was. A single tap waits briefly before waking or fading it.
- **Drag to select a range.** Set **Drag mode** to **Select**, fade the keyboard if it is awake, and drag from the first character to the last.
- **Copy on selection** (`ui/copyOnSelection`). By default, tap **Copy** beside the selection or in the top-right menu. Turn this switch on to replace the clipboard as soon as you double-tap a word or finish a drag. You can use automatic copying with drag selection even when double-tap is off. An empty automatic selection preserves the clipboard. Copy keeps spaces, indentation and blank lines. Displayed rows are separated by newlines.

Drag either round handle to adjust the selection by one character at a time. While you hold a handle, a 2× preview shows the text around it. The vertical line marks the selection boundary. The preview moves below your finger near the top of the screen and disappears on release. Hold a moving handle near the top or bottom of the terminal to scroll. For a longer range, tap **Extend selection here**, lift your finger, and swipe through the output as many times as needed. Tap the character where the selection should end. Tapping before the selection extends its start instead. With **Copy on selection** enabled, adjusting a handle updates the clipboard on release.

You can select across the live screen and the last 300 rows of scrollback. If new output pushes part of the selection out of history, only the retained part can be copied.

**Paste** in the top-right menu sends clipboard text to the active terminal. Ordinary text pastes directly. Line breaks, control characters, and text that encodes to control bytes trigger a confirmation with a preview. Cancel to leave the terminal input untouched.

**URL grabber** collects distinct links from terminal output. Press and hold a link to **Open** it externally or **Copy** it. By default it scans the current buffer and includes history when you are scrolled back. Set `gen/grabUrlsFromBackbuffer=true` to include history at the live prompt too.

## Actions and persistent sessions

Open **Actions** and tap an entry to send its text to the program you’re typing into, whether that’s a local shell, an SSH session, or a text editor. Tap **New…** to create one, or press and hold an entry to **Edit** or **Delete** it. Each action has a name, a one-line command, and an optional window-title pattern that disables it when the title matches. ToeTerm saves the list in `gen/actions`.

The presets show disk usage, memory usage, and top CPU users, resume GNU Screen, detach tmux, change the window title, open `settings.ini` in nano, or restart the user’s `mpris-proxy` service. They use the commands installed in the current session.

| What to do | Text to enter in **Command to run** |
| --- | --- |
| Run an alias or function already defined in your current shell | `devbox\n` if yours is named `devbox`. Omit `\n` to leave it at the prompt for editing. |
| Reattach to a named tmux session | `tmux attach -t work\n` |
| Detach from tmux and leave its programs running | `\x02d` sends the default Ctrl+B prefix followed by `d`. Edit the prefix if your tmux configuration changes it. |
| Detach from GNU Screen using its default prefix | `\x01d` sends Ctrl+A followed by `d`. The built-in **Resume screen** action sends `screen -Dr\n`. |

To keep a remote job running after you disconnect, start a named session on the devbox with `tmux new -s work` and run the job there. After reconnecting over SSH, use the attach action to return to that session. Actions accept `\n`, `\r`, `\t`, `\b`, `\e`, and hexadecimal or octal character escapes.

## Appearance

| Setting | Default | How it affects the terminal |
| --- | --- | --- |
| **Color scheme** · `ui/colorScheme` | Default | Choose Default, Solarized Dark, Solarized Dark Alternative, Solarized Light, Slate Dark, or Slate Warm. The palette sets default text and ANSI colors. Applications can request explicit RGB colors of their own. |
| **Transparent background** · `ui/showBackground` | On (`showBackground=false`) | Turn this off to use the scheme’s solid background and matching keyboard colors. **Slate Warm**, for example, pairs a dark background with warm off-white text. |
| **Font size** · `ui/fontSize` | 11 pt | The slider ranges from 11 to `ui/maxFontSize` (35 by default). Set `ui/fontFamily` in the INI file to choose a different installed font. The default is `monospace`. |
| **Allowed orientations** · `ui/allowedOrientations` | All (`15`) | Choose portrait (`1`), landscape (`2`), inverted portrait (`4`), or inverted landscape (`8`) to lock the terminal orientation. |

## Configuration files

ToeTerm stores preferences, keyboard layouts, and color schemes in `~/.config/ToeTerm/`. In this guide, `ui/fontSize` means the `fontSize` entry in the `[ui]` section of `settings.ini`. Close ToeTerm before editing the file externally, then reopen it. For example, these entries select a solid Slate Warm background and enable double-tap selection and automatic copying.

```ini
[ui]
colorScheme=Slate_Warm
showBackground=true
doubleTapSelect=true
copyOnSelection=true
```

- **Custom palette.** Copy a bundled `.colors` file in the configuration directory to a new name. Edit the six-digit RGB values in `[colors]`, `[paletteNormal]`, and `[paletteBright]`, then choose the new name under **Color scheme**. [Slate Warm example](data/Slate_Warm.colors)
- **Custom keyboard.** Copy a bundled `.layout` file to a new name in the same directory. Each key has a label and a hexadecimal Qt key code and can have a shifted symbol and code. Letters switch case automatically. Modifier keys and icon keys have a single label, and a single letter cannot be a shifted label. A shifted icon replaces the primary key. Blank lines separate rows, `[]` makes a spacer, and extra brackets widen a key. Restart ToeTerm, enable the new layout, and switch to it using the spacebar. [English layout example](data/english.layout)

ToeTerm installs missing bundled layouts and palettes at startup and preserves existing copies. ToeTerm migrates the original, unedited **Detach screen** preset to **Detach tmux** on upgrade. [Default settings](src/main.cpp)

The generated file also contains legacy keys. In this version, `gen/backgroundBellNotify`, `ui/allowSwipe`, and `ui/specialKeys` have no user-visible effect. The layout picker saves disabled layouts under `[General]` as `disabledKeyboardLayouts`, even though the defaults also create `ui/disabledKeyboardLayouts`.

## Tests

Run `node --test tests/*.test.cjs` to check tap recognition and clipboard paste handling. RPM builds run the headless C++ terminal tests. To test automatic copying through Qt’s clipboard API, run `QT_QPA_PLATFORM=offscreen ./terminal-tests --clipboard` with the Qt offscreen platform plugin installed.

GitHub Actions builds aarch64 and armv7hl RPMs with the Sailfish OS 5.1.0.11 Platform SDK on branch pushes and on pull requests that change the application, packaging, or applicable tests. An additional aarch64 build checks compatibility with the 5.2.0.15 SDK image. Each RPM build checks that the executable reports the package version.

See [Releases](RELEASING.md) for automatic prereleases and stable release instructions.
