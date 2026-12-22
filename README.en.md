# KeyBacklight Sync

[Français](README.md) | English

Keyboard backlight synchronized with the internal screen brightness, an
inactivity back-off timer and a notification-area icon, for Lenovo IdeaPad
laptops under Windows 11. Developed and tested on an IdeaPad Pro 5 16APH8
(83AR): keyboard backlight control has been validated **only on the internal
keyboard of this model** (external USB or Bluetooth keyboards are not driven
by `EnergyDrv`).

## Features

- **Screen → keyboard sync**: reads the internal screen brightness and applies
  one of 3 hardware keyboard levels (Off, Level 1, Level 2) according to 3
  configurable ranges. Defaults: ≤ 25 % → off, 25–60 % → level 1,
  > 60 % → level 2.
- **Native Win32/GDI+ graphical interface** following the principles of
  SoundIconHider: `Auto` / `Light` / `Dark` theme with the Windows accent
  color, per-monitor DPI awareness, position memory, per-user settings in
  `HKCU`, no administrator rights required. The window is resizable and shows
  a vertical scrollbar when the screen is shorter than its default height
  (694 DIP).
- **Direct internal screen brightness control** (− / + in 5 % steps) and
  **manual keyboard backlight selection** (used when sync is disabled).
- **Back-off timer**: turns the keyboard off after a configurable delay
  without keystrokes (5 to 600 s, 5 s steps) and turns it back on at the first
  key press. The **“Mouse counts as activity”** option (enabled by default)
  makes mouse movement, clicks and wheel events reset the timer and turn the
  keyboard back on as well.
- **Management suspended when the internal screen is closed**: keyboard
  backlight management is only active while the lid is open. When the lid is
  closed, management stops (keyboard/mouse hooks removed, no command sent to
  the keyboard); when it is reopened, the level matching the current settings
  is applied again. The lid state is shown in the interface (Status card:
  `Lid` / `Keyboard: Suspended`, sync subtitle) and by
  `KeyBacklightSyncCli.exe status`.
- **Notification-area icon**: left click = open the window; right click = menu
  (Open, Screen → keyboard sync, Back-off timer, Screen brightness
  25/50/75/100 %, Keyboard backlight Off/Level 1/Level 2, Quit). Closing the
  window (X) leaves the app in the notification area.
- **Start with Windows** (`HKCU\...\Run` with `--tray`), single instance
  (a second launch reopens the existing window).
- **French / English multilingual UI**: `Auto` / `FR` / `EN` selector in the
  **Language** card (`Language` in HKCU),
  `KeyBacklightSyncCli.exe language auto|fr|en` command, and the `Language` key
  included in export/import. `Auto` follows the Windows display language.
  Changes are applied live to the window, notification icon, export/import
  dialogs and CLI output.
- **Everything is available from the command line** through
  `KeyBacklightSyncCli.exe` (console): status, open/quit, toggles, thresholds,
  ranges, levels, screen brightness, theme, language, start with Windows,
  export/import, self-check.
- **Settings export / import** to a plain-text `.ini` file (buttons
  “Export…” / “Import…” in the **Settings** card of the interface, or CLI
  `export` / `import` commands). Import first shows a preview (current value →
  new value) and lets you choose which settings to import before confirming.
- **Two-page interface**: the **Main settings** page (screen → keyboard sync,
  timer, manual keyboard, start with Windows, status) is shown by default;
  the **Other settings** page groups theme, language, settings,
  diagnostics, reset and About.
- **Version number and About page**: version shown in the window title, the
  **About** card, the modal **About KeyBacklight Sync** panel (name, version,
  description, GPL-3.0-or-later license, copyright, clickable link to the
  repository and to the release when a newer version is available, credits,
  update status, **Check for updates** and **Close** buttons, tray menu,
  `KeyBacklightSyncCli.exe about`), `version`/`--version` and `status` in the
  CLI. Same layout and buttons in TraySlim and WindowShadowTuner. Keyboard-
  usable panel: Tab/Shift+Tab between links and buttons, Enter/Space to
  activate, Esc to close, visible focus ring (initial focus on **Close**).
- **Reset**: **Reset…** button (confirmation) and `reset [--yes|-y]` command
  to restore defaults, including start with Windows and the saved window
  position.
- **Diagnostics**: **Diagnostics** card (WMI events/1 s fallback/unavailable,
  EnergyDrv, last error) and dedicated `status` lines (WMI availability,
  EnergyDrv, last WMI, HKCU write or keyboard hook error).
- **Opt-in update check**: button in the About page or `update-check` command
  (GitHub Releases API through WinHTTP, no automatic background call); when a
  newer version is found, the CLI prints the release link and the About panel
  offers that link as clickable text.

## Usage

```powershell
cd bin

.\KeyBacklightSync.exe              # GUI + notification-area icon
.\KeyBacklightSync.exe --tray       # start directly in the notification area
.\KeyBacklightSync.exe --selfcheck  # self-check (logic + read-only hardware probe)
```

Choosing a level in “Keyboard backlight” from the tray menu switches to manual
mode (`SyncEnabled=0`); enabling “Screen → keyboard sync” turns sync back on.
In the **Settings** card of the window, **Export…** opens the save dialog
(`*.ini`); **Import…** chooses a file and then shows a window listing every
setting present in the file with its current and new value
(`current → new`), checkboxes (all checked by default, **Select all / Deselect
all** button) and the **Import selected** / **Cancel** buttons. Only checked
settings are applied. The preview window, confirmation message and
export/import errors are drawn with the current theme (dark or light) and
accent color, like the main window; the window height adapts to the number of
settings present, and selecting no checkbox shows a warning inside the window.

### Command line (`KeyBacklightSyncCli.exe`)

```powershell
cd bin

.\KeyBacklightSyncCli.exe status
.\KeyBacklightSyncCli.exe start                     # start in the notification area
.\KeyBacklightSyncCli.exe open                      # open the window (or start the app)
.\KeyBacklightSyncCli.exe quit

.\KeyBacklightSyncCli.exe sync on|off               # screen → keyboard sync
.\KeyBacklightSyncCli.exe mouse on|off              # mouse counts as activity
.\KeyBacklightSyncCli.exe timer on|off              # back-off timer
.\KeyBacklightSyncCli.exe delay 15                  # inactivity delay (5 to 600 s, 5 s steps)
.\KeyBacklightSyncCli.exe threshold low 30          # low or high threshold (0 to 100 %, 5 % steps)
.\KeyBacklightSyncCli.exe threshold high 60
.\KeyBacklightSyncCli.exe map low|mid|high 0|1|2    # keyboard level for each range
.\KeyBacklightSyncCli.exe level 2                   # manual level (disables sync, like the tray menu)
.\KeyBacklightSyncCli.exe brightness                # read internal screen brightness
.\KeyBacklightSyncCli.exe brightness 45             # set absolute value (0 to 100)
.\KeyBacklightSyncCli.exe brightness +5             # or relative (+N / -N)
.\KeyBacklightSyncCli.exe theme auto|light|dark     # interface theme
.\KeyBacklightSyncCli.exe language auto|fr|en       # language (auto = Windows language)
.\KeyBacklightSyncCli.exe autostart on|off          # start with Windows
.\KeyBacklightSyncCli.exe export C:\path\KeyBacklightSync.ini
.\KeyBacklightSyncCli.exe import C:\path\KeyBacklightSync.ini --dry-run   # preview only
.\KeyBacklightSyncCli.exe import C:\path\KeyBacklightSync.ini             # preview, choice, confirmation
.\KeyBacklightSyncCli.exe import C:\path\KeyBacklightSync.ini --all --yes
.\KeyBacklightSyncCli.exe import C:\path\KeyBacklightSync.ini --only TimerSeconds,ThreshHigh --yes
.\KeyBacklightSyncCli.exe version                   # version number
.\KeyBacklightSyncCli.exe about                     # application information
.\KeyBacklightSyncCli.exe reset --yes               # restore defaults
.\KeyBacklightSyncCli.exe update-check              # check for updates (opt-in)
.\KeyBacklightSyncCli.exe selfcheck
.\KeyBacklightSyncCli.exe help
```

`import` always shows the numbered preview (`[n] label (Key): current → new`),
then:
- interactively: asks for `a` (all), `q` (cancel) or numbers separated by
  spaces/commas, lists the selected settings again, then asks for confirmation
  `[y/N]`;
- with `--only Key1,Key2` (or several arguments after `--only`): keeps only
  those keys, then asks for confirmation unless `--yes` is given;
- with `--all`: selects everything, then asks for confirmation unless `--yes`
  is given;
- with `--yes` / `-y` alone: imports everything without confirmation;
- with `--dry-run` / `--preview`: also validates `--only` / `--all`, shows the
  preview (and the selected settings when specified) then stops without
  writing anything.

- If `KeyBacklightSync.exe` is running, every setting is applied live in the
  resident instance (interface, notification icon and hardware updated
  immediately).
- If it is not running, the CLI saves the setting in `HKCU` and immediately
  applies the corresponding keyboard level (or screen brightness); continuous
  sync and the timer only start when the app is launched (`start`, `open` or
  start with Windows).
- Return codes: `0` success, `1` error (invalid command/argument, hardware
  unavailable, write failed). UTF-8 / Unicode output.

## How it works

- **Screen brightness**: WMI `root\wmi`. The process subscribes to
  `__InstanceModificationEvent WITHIN 1 WHERE TargetInstance ISA
  'WmiMonitorBrightness'` events: the WMI service monitors and only wakes the
  app when the value changes (simple resync every 5 min, fallback to 1 s
  polling if the subscription fails, subscription retried every 60 s).
  Setting through
  `WmiMonitorBrightnessMethods.WmiSetBrightness`, deferred via a posted
  message (an outgoing COM call is not allowed during an incoming
  input/synchronization Windows call).
- **Keyboard backlight**: `\\.\EnergyDrv` interface of the Lenovo ACPI Virtual
  Power Controller driver (`ACPIVPC`), IOCTL `0x83102144`, values `0x00033`
  (off), `0x10033` (level 1), `0x20033` (level 2), based on gonwan's
  reverse engineering (`ideapad-keyboard-backlight`). Read-only probe:
  capability `0x01` / status `0x32`. The EC “auto” mode (`0x30033`) is not
  exposed: it depends on an ambient light sensor missing on this model (ToF
  only).
- **Timer**: global keyboard hook `WH_KEYBOARD_LL` (only while the timer is
  enabled) and raw mouse input `RegisterRawInputDevices` (`RIDEV_INPUTSINK`,
  `WM_INPUT` messages, without a global mouse hook; only when the timer and
  `MouseActivity` are enabled). A single dynamic timer (`SetTimer`
  reprogrammed on each change) only wakes the thread for the inactivity
  deadline, the theme fallback check (60 s, only when the window has been
  created; in tray, the theme is re-read when the window is reopened) or the
  WMI resync (5 min) — no periodic tick. Any action in the interface or tray
  menu also resets the
  counter and turns the keyboard back on. If the keyboard hook cannot be
  installed, automatic back-off by the timer is suspended (so the keyboard is
  not left off with no way to turn it back on), the interface reports it, and
  installation is retried every 5 s; raw mouse input registration is also
  retried if it fails.
- **Lazy interface creation**: when started with `--tray`, the hidden window
  creates no fonts or 36 child controls; they are only built when the
  window is first opened (`EnsureGuiCreated`) and destroyed when closing to the
  tray (`DestroyGui`). While hidden, `Refresh` only updates the tooltip;
  accessible names and title are rebuilt only when language or switches change.
- **Lid / internal screen**: power notification
  `GUID_LIDSWITCH_STATE_CHANGE` (`RegisterPowerSettingNotification`,
  `WM_POWERBROADCAST` `PBT_POWERSETTINGCHANGE` message, data `0` = closed,
  `1` = open). The initial state is read through a temporary probe window
  (`QueryLidState`, 200 ms maximum wait): Windows immediately sends the current
  state upon registration. Lid closed or state unknown: `ApplyKbdLevel`,
  `EngineTick` and direct CLI applications do not touch the keyboard, the
  inactivity timer is no longer scheduled and hooks are not installed. If the
  subscription fails or the state is unknown, `OnTimer` re-queries the lid
  every 5 s. On opening, the inactivity counter starts from zero and the
  desired level is applied again. `KeyBacklightSyncCli.exe status` reports
  `Lid (internal screen): open`, `closed — keyboard management suspended` or
  `unknown state`.
- **Settings**: `HKCU\Software\KeyBacklightSync` — `SyncEnabled`, `ThreshLow`,
  `ThreshHigh`, `LevelLow`, `LevelMid`, `LevelHigh`, `TimerEnabled`,
  `TimerSeconds`, `MouseActivity`, `ManualLevel`, `GuiTheme` (0 auto, 1 light,
  2 dark), `Language` (0 auto, 1 French, 2 English), `GuiX`, `GuiY`.
  GUI/CLI changes are serialized by the named mutex
  `Local\KeyBacklightSyncConfig`; the interface only applies a setting if its
  write to `HKCU` succeeded (otherwise it shows an error and reloads the
  actually saved configuration).
- **Language**: `Language` in HKCU — `0` auto (Windows display language:
  French if `PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_FRENCH`,
  otherwise English), `1` French, `2` English. All visible text (window, tray,
  themed export/import dialogs, errors, help and CLI output, `--selfcheck`) is
  chosen through `T(fr, en)` pairs. Changes are applied live by
  `ReloadFromRegistry` + `Refresh` (title, accessible control names, tooltip,
  repaint); `KeyBacklightSyncCli.exe` reloads `Language` on every run.
- **Export / import**: ASCII/UTF-8 `key=value` text file with a
  `[KeyBacklightSync]` section: `SyncEnabled`, `LevelLow`, `LevelMid`,
  `LevelHigh`, `ThreshLow`, `ThreshHigh`, `TimerEnabled`, `TimerSeconds`,
  `MouseActivity`, `ManualLevel`, `GuiTheme`, `Language`. `ParseImportFile`
  reads and validates the whole file without writing and builds the preview
  (current values and effective new values after normalization);
  `ApplyImportSelection` only writes the checked/chosen settings, validates
  through normalization then goes through the same live reload as the CLI (or
  applies the keyboard level directly if the app is not running). The two
  thresholds form a linked pair: as soon as one is present in the file, both
  are shown and applied together (normalization may adjust the other one).
  Export is atomic (neighboring `.tmp` file then replace). Unknown keys are
  ignored, an invalid value cancels the whole import. Start with Windows
  (`Run`) is not exported. The interface uses two modal windows drawn in GDI+
  with `g.theme` (dark/light mode + accent) and the DWM dark title bar: the
  preview window (`KeyBacklightSyncImportWindow`, owner-drawn checkboxes and
  buttons, `IDC_IMPORT_TOGGLE` / `IDC_IMPORT_ROW_BASE` in `src\Resource.h`)
  and a generic message window (`KeyBacklightSyncMessageWindow`) for
  export/import confirmations and errors.
- **Command line**: `KeyBacklightSyncCli.exe` (same source compiled as a console
  subsystem; COM/WMI is only initialized by commands that need it) writes
  settings to `HKCU` then sends `kMsgReload` (`SendMessageTimeout`, 3 s) to
  the resident `KeyBacklightSync.exe` window, which reloads the configuration and
  applies it live (same path as the interface: hooks, hardware, tray, theme);
  if it does not respond, the CLI prints a warning that the setting will take
  effect when it restarts. `open`/`quit` send `kMsgShow`/`kMsgQuit`. Without a
  resident instance, the CLI reads brightness through WMI and directly applies
  the keyboard level (`\\.\EnergyDrv`); `open` launches `KeyBacklightSync.exe`.

## Building

```bat
build.cmd
```

Requirements: Visual Studio 2019 Build Tools (MSVC 14.29 x64, `vcvars64.bat`)
or later (automatically located through `vswhere`), Windows SDK 10.0.19041 or
later; latest C++ standard supported by the compiler (`/std:c++23` or
`/std:c++23preview` with a recent Visual Studio, `/std:c++20` fallback). Outputs in `bin\`: `KeyBacklightSync.exe`
(GUI + tray, Windows subsystem) and `KeyBacklightSyncCli.exe` (command line,
console subsystem). Prebuilt binaries are not tracked in the repository: they
are published as GitHub Release assets. The version number comes from Git tags
`vX.Y.Z`: `tools\version.ps1` generates `build\Version.generated.h` at build
time (in CI, from the computed version; locally, latest tag with `-dev`/`-dirty`
suffix when HEAD is not exactly on a tag). No version file is committed. Close
the app before rebuilding (the running executable is locked).

On every push to `main` touching `src/`, `build.cmd`, `tests/`, `tools/` or
`.github/workflows/release.yml`, GitHub Actions
(`.github/workflows/release.yml`) rebuilds both executables and runs
`KeyBacklightSyncCli.exe selfcheck` and the CLI/GUI tests (`tests\smoke-cli.ps1`,
`tests\smoke-gui.ps1`). If the push changes `src/` or `build.cmd`, the workflow
computes the next patch version from the latest `vX.Y.Z` tag, rebuilds with that
version, checks that the binary reports the tag version, then automatically
publishes a tagged release with the binaries, `SHA256SUMS.txt` and the portable
archive `KeyBacklightSync-vX.Y.Z-win64.zip`. A push limited to tests, tools or
the workflow therefore runs the tests without publishing a release; a
documentation-only push triggers nothing. Pull requests run the build,
self-check and CLI/GUI tests without publishing a release, with a read-only
token. The workflow can also be run manually. `actions/checkout` is pinned to an
exact commit (SHA) and Dependabot proposes updates weekly.

## Known limitations

- The keyboard only has 3 discrete states: mapping is done with thresholds.
- Only the internal panel is managed (WMI); external screens are not.
- The firmware turns the keyboard off after ~15 s without keystrokes, with no
  accessible setting. The app timer turns it off and back on on keystrokes or
  mouse activity; it does not disable that hardware auto-off.
- Raw mouse input receives one `WM_INPUT` message per session mouse event when
  the option is enabled (minimal processing: a timestamp); `WM_INPUT`
  messages are no longer sent when the option or timer is disabled
  (registration removed).
- Event-driven WMI brightness tracking depends on the WMI service; if the
  subscription fails, the automatic fallback polls WMI every 1 s (behaviour
  from the previous version, not tested in real conditions).
- Low CPU measurements are limited by the Windows process time counter quantum
  (~15.6 ms): “0 ms over 45 s” means “less than one quantum over 45 s”.
- Memory in tray mode: as long as the window has never been opened, the
  controls do not exist; after closing (X), controls and fonts are destroyed
  (`DestroyGui`) and the working set is trimmed by `SetProcessWorkingSetSize`.
  They are recreated when the window is reopened; private memory may remain
  reserved by the heap and process (several MB) even when the working set is
  low.
- If the process is killed abruptly while the timer has turned the keyboard
  off, the backlight may remain off: restart the app or press `Fn + Space`.
- Multilingual: only French and English are available; `Auto` in English
  (non-French Windows display language) has not been tested on an actual
  English Windows installation (equivalent to `EN` mode). The main window is
  694 DIP tall by default (Main settings page; the Other settings page is
  472 DIP), with resizing and automatic vertical scrolling on shorter screens.
- Continuous sync and the back-off timer only work while `KeyBacklightSync.exe`
  is running (notification area); without a resident instance, the CLI saves
  settings and only applies the immediate keyboard level or brightness.
- `--selfcheck` (and `KeyBacklightSyncCli.exe selfcheck`) writes to the console
  using the ANSI code page: accents may be replaced when output is redirected.
- CLI not tested under `cmd.exe` or any terminal other than PowerShell 7 /
  Windows Terminal; only `export` and `import` take a file path argument.
- Export/import: start with Windows is not included; values outside 5-unit
  steps (thresholds, delay) are rounded by normalization; a UTF-16 file
  (Notepad “Unicode”) is not recognized (use ANSI/UTF-8).
- The import preview and export/import message windows are drawn with the
  theme active when they open (a theme change made by the CLI while they are
  open is not reflected live); the app's other error messages (autostart
  failure) remain native `MessageBox` dialogs.
- Interactive `import` waits for input on standard input (terminal or piped
  answers, for example “1 3” then “o”); for non-interactive use, use `--yes`
  with `--only` or `--all`.
- Control tested **only on the internal keyboard of the Lenovo IdeaPad Pro 5
  16APH8 (83AR)**; external keyboards (USB/Bluetooth) are not supported (the
  `\\.\EnergyDrv` interface targets the Lenovo internal keyboard). Not tested:
  other IdeaPad/ThinkBook models, other keyboards.
- Closed-lid handling: physically closing the lid has not been tested
  (behaviour validated with a temporary internal simulation of the lid
  message, removed afterwards); if Windows does not send a lid state (no lid
  device or subscription refused), keyboard management stays suspended and the
  state is re-queried every 5 s. A state change during a locked/hibernated
  session is not specifically tested.
- Tested only on IdeaPad Pro 5 16APH8 (83AR), Windows 11 26H2, DPI 125 %.
  Not tested: full Windows reboot / real sign-in, another user account, other
  IdeaPad/ThinkBook models, different DPI displays.

## Files

```
build.cmd                  build both executables (icon included in the GUI exe)
src\common\KeyBacklightSync.h      shared types, constants and declarations
src\common\UpdateCheck.cpp/.h      opt-in update check (WinHTTP)
src\common\KeyBacklightSyncVersion.h version (KEYBACKLIGHTSYNC_VERSION, from Version.generated.h)
src\common\Resource.h              import dialog control IDs
src\core\Core.cpp            configuration, import/export, theme, WMI, EnergyDrv, engine
src\gui\Ui.cpp               tray, drawing, layout, refresh, controls
src\gui\Window.cpp           dialogs, commands, window and message loop
src\cli\Cli.cpp              command-line interface (KEYBACKLIGHTSYNC_CLI)
src\main\Main.cpp            self-check and entry points
src\KeyBacklightSync.rc      icon resource
src\KeyBacklightSync.ico     multi-size icon (16 to 256 px)
assets\appicon.png         1024 px source
tools\make_icon.py         regenerate appicon.png and the .ico (Pillow)
tools\version.ps1          generates build\Version.generated.h from Git tags / APP_VERSION
.github\workflows\release.yml  build, self-check, CLI tests and automatic release
.github\dependabot.yml     weekly GitHub Actions updates
tests\smoke-cli.ps1        CLI smoke tests (version, help, dry-run, --only, export)
tests\smoke-gui.ps1        GUI smoke tests (tray, pages, resize/scroll, CLI/GUI import, reset, close, reopen)
README.md                  documentation in French (default)
README.en.md               documentation in English
LICENSE                    GPL-3.0
CHANGELOG.md               history, limitations and tests (French)
CHANGELOG.en.md            history, limitations and tests (English)
```

## Credits

KeyBacklight Sync would not exist without the following projects and work:

- **[gonwan/ideapad-keyboard-backlight](https://github.com/gonwan/ideapad-keyboard-backlight)**
  and its article [“Keyboard Backlight Control on Lenovo Ideapad & Xiaoxin
  Models”](https://gonwan.com/2025/04/11/keyboard-backlight-control-on-lenovo-ideapad-xiaoxin-models):
  reverse engineering of the Lenovo driver's `\\.\EnergyDrv` interface
  (`IOCTL 0x83102144`, level values, capability/status queries), which makes
  keyboard backlight control possible on IdeaPad laptops.
- **Linux `ideapad-laptop` driver** and **Rong Zhang**'s work on the keyboard
  backlight “auto” mode (“Fully support auto kbd backlight” patches, LKML
  discussions): they documented that this mode is driven by the EC from the
  ambient light sensor, which made it possible to knowingly leave it out on
  this model without an ALS.
- **[Pillow](https://python-pillow.org/)**: icon generation through
  `tools\make_icon.py`.

## License

Copyright © 2026 Jean-Cyril Poiraud <jclgms@gmail.com>.

GPL-3.0-or-later (`LICENSE`).
