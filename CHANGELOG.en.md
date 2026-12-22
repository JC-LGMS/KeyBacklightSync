# Changelog — KeyBacklight Sync

[Français](CHANGELOG.md) | English

All dates are in YYYY-MM-DD format.

> **Convention**: in each release, the **"Errors and issues"** section
> comes first (✅ fixed, ⚠️ open limitation, ❌ untested).

## ⚠️ Known issues (current state)

- ❌ **Untested**: full Windows restart and actual user sign-in
  (Run key with `--tray` verified, `--tray` launch and single instance
  tested).
- ❌ **Untested**: other Lenovo models (IdeaPad/ThinkBook) and another user
  account.
- ❌ **Untested**: hot DPI change / multiple displays (125%
  DPI validated).
- ⚠️ **Hardware ~15 s power-off without keypress** cannot be disabled: the
  application timer supplements it without removing it.
- ⚠️ **Raw mouse input** `WM_INPUT` (when timer + mouse option
  are active): one message per mouse event in the session, minimal processing;
  not measured on very high-frequency mice (1000 Hz).
- ⚠️ **WMI events**: brightness tracking depends on the
  `__InstanceModificationEvent` subscription; automatic fallback to 1 s polling is
  untested in real-world conditions.
- ⚠️ **CPU measurement**: Windows CPU counter quantum (~15.6 ms).
- ⚠️ **Process killer** during timer power-off: the keyboard
  may remain off (relaunch the application or `Fn + Space`).
- ⚠️ **3 discrete levels** only (Off / Level 1 / Level 2), no
  continuous dimming; EC "auto" mode not exposed (no ambient light
  sensor on this model).
- ⚠️ **External displays** not supported (WMI targets the internal panel).
- ⚠️ **`--selfcheck` output** in ANSI code page: accents replaced when
  output is redirected.
- ⚠️ **CLI**: continuous tracking and the timer only run when
  `KeyBacklightSync.exe` is running; without a resident instance, the CLI saves
  settings and only applies the keyboard level / brightness immediately.
- ❌ **CLI untested** under `cmd.exe` or any terminal other than PowerShell 7 /
  Windows Terminal.
- ⚠️ **Export/import**: launch with Windows is not exported; UTF-16
  files are not recognized (ASCII/UTF-8 only); thresholds and
  delay not in steps of 5 are rounded.
- ⚠️ **Import**: preview and selection are mandatory in the GUI (modal window
  drawn with the active theme); in the CLI, interactive `import` waits for terminal/pipe input,
  otherwise use `--yes` with `--only`/`--all`.
- ⚠️ **Export/import modal windows**: theme frozen on open; other
  application errors (autostart failure) remain native `MessageBox`
  dialogs.
- ⚠️ **Lid-gated backlight management**: active only when the internal
  screen is open and known; physical lid close untested
  (validated via temporary internal simulation removed afterward); lid unknown
  or subscription failure = management suspended and state re-queried every 5 s.
- ⚠️ **Keyboard**: control tested only on the internal keyboard of the Lenovo
  IdeaPad Pro 5 16APH8 (83AR); external keyboards are not controlled.
- ⚠️ **Multilingual**: French and English only; `Auto` mode in
  English is not tested on a Windows with English UI language (equivalent to
  `EN` mode); main window 694 DIP by default (Main settings page), resizable
  and scrollable on shorter screens.

## 2026-12-23 - Version 1.0.10: keyboard-usable About panel

### Fixes

- **About panel**: full keyboard navigation — Tab/Shift+Tab between the
  repository link, the release link (when present), "Check for updates" and
  "Close", Enter/Space to activate, Esc to close, visible focus ring; initial
  focus on **Close**, skipping the absent release link and the update button
  while checking.

### Tests

- `build.cmd` OK; `KeyBacklightSyncCli.exe selfcheck` OK; `tests\smoke-cli.ps1`
  OK; `tests\smoke-gui.ps1` extended (About panel: Tab does not close, Esc and
  Enter on **Close** close) OK; visual check of the focus ring (125% DPI, dark
  theme).

## 2026-12-22 - Version 1.0.9: audit fixes

### Fixes

- **Tray timer**: the theme check timestamp advances at every deadline even when
  the interface is not created; no more 20 ms rescheduling after 60 s in tray.
- **About panel from tray**: fonts are created temporarily when the interface
  does not exist (and the theme is recomputed), then freed on close.
- **Configuration**: `PersistFields` releases the
  `Local\KeyBacklightSyncConfig` lock before showing the error; startup reads
  (and `reset`, `import`, `brightness` reads) are protected by `ConfigLock`.
- **Reset**: also clears the start-with-Windows Run entry and `GuiX`/`GuiY`
  (saved window position).
- **GUI import**: the confirmation message is formatted after the language is
  reloaded.
- **Updates**: errors are returned as codes and formatted in French/English
  (`erreur réseau`, `réponse invalide`, `HTTP N`) instead of English text.
- **CLI**: `CliPrint`/`CliError` no longer have a 1024-character limit; shared
  configuration write helper (`CliEditConfig`) for sync/mouse/timer, delay,
  threshold, map and level commands.
- **Cleanup**: unused message constant and resource IDs removed; shared helpers
  for file dialogs and owner-draw buttons; `ExtractReleaseTag` rejects empty
  version parts (`v1..2`).
- **CI**: pushes touching `tests/**`, `tools/**` or the workflow run the build
  and tests; automatic release remains limited to `src/**` or `build.cmd`
  changes (or manual dispatch).

### Tests

- `build.cmd` OK; `selfcheck` OK (including rejected `v1..2` tag and update
  error messages); `tests\smoke-cli.ps1` OK.
- `tests\smoke-gui.ps1` extended: full GUI import (native file picker, linked
  threshold pair, empty-selection warning, apply and confirmation), reset
  checking autostart and `GuiX`/`GuiY` clearing (Run value backed up/restored).
- Tray measurement after the fix: 0.078 s CPU over 85 s uptime (stable after the
  60 s threshold), versus 0.98 s over 185 s before the fix.

## 2026-12-22 - Version 1.0.8: no theme refresh in tray

### Fixes

- **Theme**: the 60 s fallback check (`RefreshTheme`) is skipped while the
  interface is not created (application in tray); the system theme and accent
  are re-read once when the window is reopened (`EnsureGuiCreated`).
  `WM_SETTINGCHANGE` remains active.

### Tests

- `build.cmd` OK; `KeyBacklightSyncCli.exe selfcheck` OK;
  `tests\smoke-cli.ps1` OK; `tests\smoke-gui.ps1` OK.

## 2026-12-22 - Version 1.0.7: tag-based version, CI without version commits, tidied sources

### ⚠️ Errors and issues

- ⚠️ **Missing local tags**: on a clone without `git fetch --tags`, the local
  version falls back to `1.0.0-dev-dirty` (or `X.Y.Z-dev-dirty` when an older
  tag exists); CI (`fetch-depth: 0`) always injects the clean tag version.
  `tests\smoke-cli.ps1` and `tests\smoke-gui.ps1` accept the `-dev`/`-dirty`
  suffix.
- ⚠️ **Local toolchain**: Visual Studio 2019 Build Tools (MSVC 14.29) only
  supports C++20; `/std:c++23` (or `/std:c++23preview` on recent MSVC) is
  selected automatically when `VCToolsVersion` allows it, otherwise fallback
  to `/std:c++20` (tested on this machine).
- ⚠️ **update-check**: requires network access, only runs on explicit action
  (CLI `update-check` or About button); no download.
- ⚠️ **Untested**: actual CI build on a GitHub runner (workflow checked by
  review and local `APP_VERSION` simulation) and GUI on displays/DPI other
  than this session's.

### New features

- **Tag-based version**: `tools\version.ps1` generates
  `build\Version.generated.h` (`APP_VERSION` in CI; otherwise latest tag with
  `-dev`/`-dirty` suffix), consumed by `src\common\KeyBacklightSyncVersion.h`;
  no hand-edited version number and no automatic version commit.
- **Rewritten CI** (`.github\workflows\release.yml`): push to `main` touching
  `src/**` or `build.cmd` (and manual dispatch) → next patch calculation,
  build with `APP_VERSION`, check that `version` matches the tag, then tag and
  release through `gh release create --target <sha>` with binaries,
  `SHA256SUMS.txt` and portable archive; pull requests → build + self-check +
  CLI/GUI tests without release; actions pinned to SHAs, Dependabot unchanged.
- **C++**: `build.cmd` picks `/std:c++23` or `/std:c++23preview` depending on
  the compiler, with `/std:c++20` fallback; VS detection through `vswhere`
  with VS 2019 Build Tools fallback.
- **Tidied sources**: `src\common\` (`KeyBacklightSync.h`, `Resource.h`,
  `UpdateCheck.*`, `KeyBacklightSyncVersion.h`), `src\core\Core.cpp`,
  `src\gui\Ui.cpp` and `Window.cpp`, `src\cli\Cli.cpp`, `src\main\Main.cpp`;
  `UpdateCheck` now takes the application name and repository as parameters.
- **Tests**: self-check extended (version comparison with `-dev` suffix, tag
  extraction, response without tag and invalid tag); CLI/GUI smoke tests accept
  `-dev`/`-dirty` versions.
- **Documentation**: `README.md`/`README.en.md` updated (version/CI/C++/files);
  `AGENTS.md` consolidated (common rules, no link to deleted `AGENTS.en.md`);
  `CHANGELOG.md`/`CHANGELOG.en.md` updated.
- **Harmonised About panel**: structured modal window (title, version,
  description, GPL-3.0-or-later license, copyright, clickable repository link,
  credits, update status, clickable release link when a newer version is
  found, "Check for updates" button greyed out while checking, accented
  **Close** button, rounded corners, icon, Esc/Enter to close) aligned with
  TraySlim and WindowShadowTuner; the `update-check` command also prints the
  release link; `BuildAboutText()` (CLI/self-check) now includes credits.

### Tests

- `build.cmd` OK (C++20 fallback); `KeyBacklightSyncCli.exe selfcheck` OK;
  `tests\smoke-cli.ps1` OK; `tests\smoke-gui.ps1` OK; visual check of the About
  panel (125% DPI, dark theme).

## 2026-12-22 - Version 1.0.6: audit fixes

### Fixes

- **Scrolling**: scrolled content is masked under the page bar and controls are
  clipped to the area below it; no more cards or buttons rising behind the tabs
  on short screens.
- **Startup**: the second instance waits up to 20 s for the first window
  (slow WMI probe at startup) instead of 2 s.
- **WMI**: subscription retry also recreates the WMI connection (`Shutdown`
  then `Init`) instead of reusing a possibly dead proxy.
- **Configuration**: multi-key reads in `ReloadFromRegistry` and `status` are
  protected by `ConfigLock`.
- **Updates**: WinHTTP check moved to a short worker thread; the window stays
  responsive and the result is posted to the modal box.
- **Window**: minimum size of 400 × 240 DIP to keep controls usable.
- **CLI**: case-insensitive `help`/`version`; import reloads language before
  printing its final message.
- **Cleanup**: shared control-name table, shared sync/timer toggles between
  window and tray, shared row metrics between layout and paint, duplicate
  declarations and stale comments removed.
- **Tests**: GUI smoke guard against an already running instance (PID check),
  resize + scroll + page switch, real CLI import with language check; CLI
  smoke: uppercase `VERSION`/`HELP`; `selfcheck` checks release tag extraction.

## 2026-12-22 — Version 1.0.5: two-page interface

### Changes

- **Navigation**: two segmented buttons at the top of the window — **Main
  settings** (default page: screen → keyboard sync, timer, manual keyboard,
  start with Windows, status) and **Other settings** (theme, language,
  settings, diagnostics, reset, About).
- **Layout**: only cards and controls of the active page are laid out and
  visible; `Layout` hides controls from the other page; painting and scrollbar
  follow the page; default height reduced to 694 DIP (472 DIP for the other
  page).
- **Tests**: GUI smoke test checks the initial page, switching to the other
  page (visible/hidden controls) and switching back (36 controls total).

## 2026-12-22 — Version 1.0.4: reset, diagnostics, updates, archive and modules

### Additions

- **Reset**: **Reset** card in the window (confirmation) and CLI command
  `reset [--yes|-y]`; restores default settings, theme, language and
  diagnostics with rollback on failure.
- **Diagnostics**: **Diagnostics** card (WMI events/1 s fallback/unavailable,
  EnergyDrv, last WMI/HKCU/keyboard hook error) and dedicated `status` lines;
  error code persisted in `LastError`.
- **About page**: **Project page** (opens GitHub) and **Check for updates**
  buttons; CLI command `update-check` (WinHTTP, opt-in, no automatic call)
  with semantic version comparison tested by `--selfcheck`.
- **Portable archive**: the workflow publishes
  `KeyBacklightSync-vX.Y.Z-win64.zip` (executables, FR/EN READMEs, license,
  SHA-256 checksums).
- **Tests**: GUI smoke test extended with timer toggle (HKCU write +
  accessible name), `threshold`, `reset --yes` and registry
  backup/restore; existing CLI smoke tests kept.
- **Modules**: the single source file `src\KeyBacklightSync.cpp` is split into
  `KeyBacklightSync.h`, `Core.cpp`, `Ui.cpp`, `Window.cpp`, `Cli.cpp`,
  `Main.cpp` and `UpdateCheck.cpp`, built together by `build.cmd`.

## 2026-12-22 — Final audit fixes (display, transactions, version, CI)

### Fixes

- **Display refresh**: `Refresh(bool forceGui)` bypasses the visibility check
  from `WM_SHOWWINDOW`, so accessible names and title update on open and after
  GUI recreation; the duplicate invalidation in `RefreshTheme` is removed.
- **Version**: the workflow commits `src\KeyBacklightSyncVersion.h` with the
  release tag (message `[skip ci]`) when it differs, then targets the release
  at that commit; repository, tags and published binaries stay aligned.
- **Registry transactions**: `PersistFields` saves and restores values on
  failure; `ApplyImportSelection` also restores configuration, theme and
  language if a later write fails.
- **Locked reads**: `ExportSettingsFile` and `ParseImportFile` take
  `ConfigLock` to read a consistent snapshot.
- **GUI tests**: added `tests\smoke-gui.ps1` (tray startup 0 controls, open 33
  controls, versioned title, refreshed accessible name, close with destruction,
  reopen with recreation) run by CI.
- **CI**: permissions split into two jobs — read-only `build` for pull
  requests, write-enabled `release` for pushes/dispatch.
- **Cleanup**: removed the unused `HBRUSH cardBrush` (`CreateThemeBrushes` and
  its calls); memory documentation adjusted (working set trimmed, private
  memory reserved by the heap).

## 2026-12-22 — Interface and memory optimizations (version 1.0.2)

### Optimizations

- **Hidden window**: `Refresh` now only updates the tooltip (and tray icon if
  needed) when the window is not visible; `WM_SHOWWINDOW` forces a full refresh
  when shown again.
- **Decoupled accessible names**: the 33 control names and title are rebuilt
  only when language or switch states change (`NamesState`), not on every
  brightness change; child controls are invalidated only when their drawing
  changes, otherwise only the window is repainted.
- **Fewer allocations**: window title formatted into a stack buffer, tooltip
  built in reused strings (`g.trayTip`/`g.lastTrayTip`) and
  `Shell_NotifyIcon(NIM_MODIFY)` skipped when the text did not change.
- **Tray memory**: on close (X), `DestroyGui` destroys controls and fonts, then
  resident pages are trimmed; the interface is recreated on reopen
  (`EnsureGuiCreated`). `WM_DPICHANGED` only recreates fonts when the interface
  exists.

## 2026-12-22 — Version number and About page

### Additions

- **Version**: `src\KeyBacklightSyncVersion.h` (`KEYBACKLIGHTSYNC_VERSION`,
  currently `1.0.1`); shown in the window title, **About** card, **About
  KeyBacklight Sync** dialog, CLI `status`, `version`/`--version`/`-v` and
  `about`. The workflow rewrites the header with the release tag before
  building.
- **About page**: new **About** card in the main window (default height raised
  to 942 DIP, scrolling kept), **About…** button, tray menu entry and themed
  bilingual modal dialog (description, version, GPL-3.0-or-later license,
  repository URL).
- **CLI and tests**: `about` and `version` commands in help; self-check
  verifying the version appears in the About text; CLI smoke tests extended to
  `version` and `about`.

## 2026-12-21 — Renamed to KeyBacklight Sync

### Changes

- **Full rename**: the application, executables
  (`bin\KeyBacklightSync.exe`, `bin\KeyBacklightSyncCli.exe`), sources
  (`src\KeyBacklightSync.cpp`, `.rc`, `.ico`), CLI macro
  (`KEYBACKLIGHTSYNC_CLI`), registry key `HKCU\Software\KeyBacklightSync`,
  mutex `Local\KeyBacklightSync`, window classes, autostart value
  `KeyBacklightSync`, import/export format (`[KeyBacklightSync]`, file
  `KeyBacklightSync.ini`), releases and documentation move from BacklightSync
  to KeyBacklight Sync.
## 2026-12-22 — Audit fixes (lock, WMI, CI, tests, cleanup)

### Fixes

- **Configuration lock**: `ConfigLock` checks acquisition
  (`WAIT_OBJECT_0`/`WAIT_ABANDONED`) and only releases the mutex when owned;
  GUI and CLI refuse to write when acquisition fails.
- **Registry writes**: `SaveConfig` saves the previous values and restores them
  if a write fails midway; `ApplyImportSelection` only writes `GuiTheme` and
  `Language` when they are present and selected.
- **WMI**: subscription retried every 60 s when unhealthy (`Unsubscribe`,
  `Init`, `Subscribe`); `eventWindow_` is atomic and `Unsubscribe` is called
  from `WM_DESTROY`; `Read`/`Write` boilerplate merged into
  `QueryFirstInstance`.
- **Interface**: error message when WMI brightness write fails or is
  unavailable; import confirmation message built before switching language;
  accessible names of import rows now include `current → new`.
- **CLI**: `--only` stops at any option starting with `-` (so `-y` works); the
  selection parser is extracted into `SelectImportKeys` and covered by
  `--selfcheck`.
- **Tests**: 6 new checks in `--selfcheck` (invalid values, file with no
  recognized key, valid values, selection by key and by number) and
  `tests\smoke-cli.ps1` run by the workflow (dry-run, `--only`, `-y`, atomic
  export).
- **CI**: `pull_request` trigger so Dependabot updates are tested too; release
  only outside PRs; `bin\` removed from the repository and ignored, binaries
  remain published in Releases with `SHA256SUMS.txt`.
- **Cleanup**: removed the dead `preview` parameter and local import in
  `tools\make_icon.py` and duplicate library pragmas (`build.cmd` keeps the
  list).

## 2026-12-21 — Bilingual documentation, automatic releases and stack update

### Changes

- **Bilingual documentation**: `README.md`, `CHANGELOG.md` and `AGENTS.md` in
  French by default, with English versions `README.en.md`, `CHANGELOG.en.md`,
  `AGENTS.en.md` and language links at the top of each file.
- **Published binaries**: `bin\KeyBacklightSync.exe` and `bin\KeyBacklightSyncCli.exe`
  are tracked in the repository; every GitHub release publishes both
  executables and `SHA256SUMS.txt`.
- **Release workflow**: `.github/workflows/release.yml` triggered by pushes to
  `main` touching `src/` or `build.cmd` (or manually), building, running
  `KeyBacklightSyncCli.exe selfcheck` before publishing, incrementing the patch
  version from the latest `vX.Y.Z` tag, and skipping releases when the commit
  is already tagged.
- **Stack**: C++20 build (`/std:c++20`, GDI+ `FillRectangle` calls explicitly
  typed as `INT`), `actions/checkout` pinned to `v7.0.1` (SHA
  `3d3c42e5aac5ba805825da76410c181273ba90b1`), weekly Dependabot updates for
  GitHub Actions, Visual Studio detection through `vswhere` in `build.cmd`.
- **GitHub repository**: releases `v1.0.0` and `v1.0.1` published, topics added.

## 2026-12-21 — Audit fixes (import, persistence, CLI, lid, small screens)

### ✅ Errors and issues fixed

- ✅ **Partial import of thresholds**: `ParseImportData`/`ApplyImportToConfig`
  treat both thresholds as a linked pair; if one is in the
  file, both are presented (linked GUI checkboxes, CLI `--only`) and
  applied together, in accordance with the preview. An unselected threshold is no
  longer changed without the user's knowledge.
- ✅ **HKCU write failures ignored**: the UI and tray menu go
  through `PersistField`/`PersistFields` (under lock); on failure, error
  message and reload of the configuration actually saved. Linked
  setting groups (manual level + tracking stop) are written
  together.
- ✅ **Window too tall on small screens**: resizable style
  (`WS_THICKFRAME`, `WS_MAXIMIZEBOX`), height clamped to the work area at
  startup, automatic vertical scrollbar (`WM_VSCROLL`,
  wheel) and layout offset by `g.scrollY`.
- ✅ **Keyboard/mouse hooks failing silently**: if the keyboard hook is not
  installed, the timer no longer turns off the keyboard (no way to turn it back on
  would be available), the UI indicates it and `UpdateHooks` is retried every
  5 s; registration of raw mouse input is also retried.
- ✅ **CLI/GUI concurrency**: read-modify-write cycle protected by
  `ConfigLock` (`Local\KeyBacklightSyncConfig`) in CLI commands and
  GUI/import writes; no more setting loss between two simultaneous
  commands.
- ✅ **Lid without fallback**: `QueryLidState` waits at most 200 ms; lid
  unknown or subscription failure = keyboard management suspended and
  re-queried every 5 s (`kLidPollMs`); hooks and direct CLI
  applications require a known and open lid.
- ✅ **`import --dry-run`**: `--only`/`--all` are validated before the preview
  stops; an unknown key always returns code 1, and the retained
  parameters are displayed.
- ✅ **CLI**: `CliEnv` (COM/WMI) is built only for `status`,
  `brightness` and direct application with active tracking; `CliNotifyReload`
  reports a warning if the resident UI does not respond.
- ✅ **Single instance**: the second launch waits up to 2 s for the first
  instance's window before exiting.
- ✅ **Launch with Windows**: `RunEntryExists` compares the
  registered command with the current path (`"...\KeyBacklightSync.exe" --tray`).
- ✅ **Atomic export**: write to `<file>.tmp`, `FlushFileBuffers`
  then `MoveFileExW(MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)`.
- ✅ **Dead code and duplication**: removal of `kWindowTitle`,
  `Engine::kbdCapability`, `ImportDialogContext::okButton`/`cancelButton`,
  `ThemedMessageContext::okButton`; factoring of
  `TrimText`/`ParseIntText`, `GetAdjustForDpi`, `ComputePopupPlacement` and
  `RunModalPopup`.
- ✅ **Self-check**: `--selfcheck` additionally covers partial import of
  thresholds (`ThreshLow=90` → 90/95, `ThreshHigh=15` → 25/30, no threshold
  selected = unchanged).

### Tests performed

- `build.cmd`: GUI + CLI build without errors or warnings.
- `KeyBacklightSyncCli.exe selfcheck`: 14 logic checks OK, WMI and
  EnergyDrv probes OK (screen 40%, keyboard level 2).
- CLI: `import --dry-run --only Bidule` → code 1; `--dry-run --only ThreshLow`
  → preview 25/60 → 90/95, retained parameters (2), no write; actual import
  → `ThreshLow=90`, `ThreshHigh=95`; `sync off` and `timer off` run in
  parallel → both settings saved; atomic export (no leftover `.tmp`,
  file replaced).
- GUI (2560×1600 screen, 125% DPI): 32 controls created, window 593×1128 px
  without a scrollbar at the default size; resized to 600 px in
  height → scrollbar active (page 553, max position 522), `SB_BOTTOM`
  and wheel verified by screenshot (Status card visible); click on
  Timer and Low threshold → HKCU write verified then values restored.
- Resident instance relaunched with `--tray`, user configuration restored
  (Sync=1, 25/60, levels 1/2/0, timer 30 s, mouse, manual 1, auto theme).
- Untested: physical lid close, actual failure of
  `SetWindowsHookEx`/`RegisterPowerSettingNotification`, Windows in English,
  other DPI/displays.

## 2026-12-21 — Optimization (lazy creation, spaced resynchronization)

### ⚠️ Errors and issues

- ⚠️ **Measurement**: Windows CPU counter quantum (~15.6 ms); a one-off
  discrepancy of 31–47 ms over 30 s had been observed before optimization (during
  a WMI resynchronization or an external event), then 0 ms over 45 s
  afterward.
- ⚠️ **Open limitation**: after the window is first opened and then
  hidden, the 32 controls/fonts remain allocated (private memory ~3.5 MB,
  trimmed working set ~1.6 MB); only a session that has never opened the
  window stays at 0 controls (WS ~0.4–1.2 MB, private ~2.6 MB).
- ⚠️ **Kernel handles**: unchanged (~214–217, dominated by WMI/COM); the
  savings concern GDI/USER objects and startup CPU.

### Changes

- **Lazy UI creation**: `EnsureGuiCreated()` (called by
  `ShowMainWindow` or in `WM_CREATE` if `--tray` is not requested) creates
  the brush, fonts, controls and layout only on first display;
  `RefreshTheme` does nothing while the UI is not created;
  `Refresh` remains a no-op for absent controls. The engine, notification
  icon, tray menu and CLI work without a created UI.
- **Spaced wakeups**: WMI resynchronization increased from 30 s to 5 min
  (`kScreenResyncMs = 300000`) and theme fallback check from 10 s to 60 s
  (`kThemeCheckMs = 60000`); `WM_SETTINGCHANGE` and WMI events remain
  immediate.

### Measurements (IdeaPad Pro 5 16APH8, `--tray`, config: timer 30 s, mouse)

| Metric | Before | After |
|---|---|---|
| CPU of process at t+3 s | 93.8 ms | 62.5 ms |
| CPU over 45 s in tray | up to 31–47 ms one-off / 30 s | 0 ms measured (45 s) |
| Working set at t+3 s | 0.37 MB | 0.36 MB |
| Working set after 30–45 s | 3.03 MB | 1.19–1.21 MB |
| Private memory | 2.66–2.68 MB | 2.50–2.61 MB |
| Child controls in tray | 32 | 0 (created on first open) |

### Tests performed

- `--tray` launch (CLI `start`): 0 child controls, keyboard level 2
  (screen 40%, mid range = 2), WS 0.36 MB, private 2.61 MB, CPU 62.5 ms.
- Without UI created: `brightness 25` → WMI event → keyboard level 1
  (low range); `brightness 40` → level 2, after opening.
- `open`: creation of 32 controls + visible window, `Suivi écran → clavier
  (activé)` and `Langue française` present; `language en` → title
  "KeyBacklightSync — keyboard backlight", "Screen → keyboard sync (on)",
  "English language"; `language auto` → back to French.
- Hiding X: window invisible, WS 1.64 MB (private 3.5 MB after UI
  creation); `open` → visible re-open; `quit` → process terminated.
- 45 s tracking in tray, 1 s sampling: no CPU delta > 0.5 ms, brightness
  constant at 40%, final WS 1.2 MB, private 2.5 MB, 8 threads.
- User configuration restored (Language deleted, GuiX/GuiY
  deleted) and application relaunched.

## 2026-12-21 — French / English multilingual support

### ⚠️ Errors and issues

- ⚠️ **Open limitation**: only French and English are available;
  in `Auto` mode, the English language (`GetUserDefaultUILanguage()` not
  French) has not been tested on a Windows with English UI language (validated via
  `EN` mode).
- ⚠️ **Enlarged window**: 865 DIP high instead of 798 for the new
  "Language" card.
- ⚠️ **Theme/dialogs**: export/import modal windows remain in the
  language active when they open (a change via the CLI while they
  are open is not reflected).
- ❌ **Untested**: truncated English texts on extreme DPI/sizes
  (125% screenshot checked); other languages.

### Additions

- **Language engine**: `g_langMode` (0 auto, 1 fr, 2 en), `g_english`,
  `T(fr, en)`, `ResolveEnglish` (`GetUserDefaultUILanguage`/`LANG_FRENCH`),
  `LoadLanguageFromRegistry` (`Language` in HKCU). Localized tables
  `kLevelNames` / `kLevelInlineNames` / `kLevelSegmentNames` and
  `kSettingLabels` (same indexes as before).
- **UI**: **Language** card (`Auto` / `FR` / `EN`, subtitle
  "Français (choix manuel)" / "Anglais (choix manuel)" / "Suit la langue
  de Windows" and English equivalents), applied live: window title,
  painted texts, segments, accessible names of all controls, tooltip
  and tray menu, export/import dialogs and themed messages, errors.
- **CLI**: `language auto|fr|en`, translated `help`, `status` with
  `Langue`/`Language` line, all messages/errors/prompts/preview and
  `selfcheck` translated; `export`/`import` include the `Language` key
  (preview, selection, validation 0..2).
- Documentation (`README.md`): feature, command, operation,
  limitations and export key.

### Tests performed

- CLI: `language en` → English output; English `status` (Capot/Lid,
  internal keyboard, thresholds, timer, mouse, manual mode, theme, language,
  autostart); English `help`; English errors (`Invalid delay ...`);
  `language auto` → `Langue : auto (français)` on French Windows;
  `language fr`/`en`; `export` contains `Language=2` and the English header;
  `import --dry-run` in English then French after `language fr`; import
  error in English (`Invalid value for TimerSeconds ...`).
- GUI: toggles by clicking segments — `French language` →
  `Language=1`, French title, accessible name "Suivi écran → clavier
  (activé)"; `Langue anglaise` → `Language=2`, English title, name
  "Screen → keyboard sync (on)"; `Language auto` → `Language=0`, back to
  French (French Windows); full screenshot in English checked
  (no truncation).
- Import dialog in English (file `TimerSeconds=25`): title
  `KeyBacklightSync — Import settings`, line `Inactivity delay [TimerSeconds] :
  30 s → 25 s`, buttons `Deselect all` / `Import selected` / `Cancel`,
  height adapted to 1 line (screenshot), English success message, import
  applied (`TimerSeconds=25`, keyboard level 2).
- User configuration restored at end of tests.

## 2026-12-21 — Keyboard management suspended when lid closed

### ⚠️ Errors and issues

- ⚠️ **Open limitation**: physically closing the lid has not been tested
  (test via temporary internal simulation of the lid message, code removed
  before the final build); open lid validated by the real probe.
- ⚠️ **Open limitation**: if Windows does not provide a lid state (no lid
  device or lost notification), the lid is considered open;
  behavior untested in locked session / hibernation.
- ⚠️ **Open limitation**: control has only been tested on the **internal
  keyboard of the Lenovo IdeaPad Pro 5 16APH8 (83AR)**; external keyboards are
  not supported (EnergyDrv targets the internal keyboard).
- ❌ **Untested**: actual lid close/open with an external display
  (clamshell), other models.

### Additions

- **Lid detection**: `QueryLidState` (temporary probe window +
  `RegisterPowerSettingNotification` on `GUID_LIDSWITCH_STATE_CHANGE`:
  the current state is delivered immediately) and permanent registration in
  the main window (`WM_POWERBROADCAST` / `PBT_POWERSETTINGCHANGE`,
  `OnLidStateChanged`). State added to `Engine` (`lidOpen`, `lidKnown`) and
  `UiState`.
- **Gated management**: `ApplyKbdLevel`, `EngineTick`, inactivity timer
  scheduling (`ScheduleNextTimer`) and `UpdateHooks` (keyboard hook and
  raw mouse input) are active only when the lid is open; no `EnergyDrv`
  command is sent when the lid is closed. On opening, the inactivity
  counter is reset and the desired level reapplied. The CLI without a
  resident instance also checks the lid before any direct application
  of the keyboard level (`CliWriteConfigAndApply`, `brightness`).
- **UI**: Status card `Écran` / `Capot` (`Ouvert`/`Fermé`) / `Clavier`
  (`Suspendu` lid closed) / `Suivi` / `Minuteur` / `EnergyDrv clavier`;
  tracking subtitle "Internal display closed: keyboard management suspended.";
  tray tooltip "management suspended (internal display closed)".
- **CLI**: `status` displays `Capot (écran interne) : ouvert` or
  `fermé — gestion du clavier suspendue`, and `Clavier interne` instead of
  `Clavier`.
- **Documentation**: README specifies that control is tested only on
  the internal keyboard of the Lenovo IdeaPad Pro 5 (83AR), and how the
  lid lock works.

### Tests performed

- Real probe: Python probe window then `KeyBacklightSyncCli.exe status`
  → `Capot (écran interne) : ouvert`; GUI launch → initial state open,
  keyboard level 2 (screen 40%, mid range = 2).
- Temporary internal simulation of lid closed (message `WM_APP+8`, removed
  afterward): keyboard stays at level 2; `brightness 25` (which should have given
  level 1) → keyboard stays 2; `level 0` (manual mode) → registry
  `Sync=0 Manual=0`, keyboard stays 2; screenshot: subtitle
  "Internal display closed: keyboard management suspended.", Status `Capot Fermé`,
  `Clavier Suspendu`.
- Simulated reopening → manual level 0 applied (keyboard 0); `level 2` →
  keyboard 2; `sync on` at 25% (low range = 1) → keyboard 1; back to screen
  40% → keyboard 2.
- Final build without the simulation hook; user configuration
  restored; application relaunched.

## 2026-12-21 — Import window with light/dark theme

### ⚠️ Errors and issues

- ⚠️ **Fixed — invisible and blocking confirmation message**: the modal window
  `KeyBacklightSyncMessageWindow` was created without `ShowWindow`; the main
  thread remained blocked in its modal loop without displaying anything (detected
  during testing: `visible=False`). → `EnableWindow(owner, FALSE)` + `ShowWindow` +
  `UpdateWindow` + `SetForegroundWindow` before the loop, owner restoration
  afterward.
- ⚠️ **Open limitation**: the theme is frozen when modal windows open
  (a theme change via the CLI while they are open is not
  reflected).
- ⚠️ **Open limitation**: other application errors (autostart
  failure) remain native `MessageBox`es.
- ❌ **Untested**: DPI other than 125%, multiple displays for these windows.

### Changes

- **Import preview**: replacement of the native dialog
  `IDD_IMPORT_PREVIEW` (light content, fixed height 11 lines) with a modal
  window drawn in GDI+ with `g.theme` (background, cards, accent, texts) and
  the dark DWM title: `KeyBacklightSyncImportWindow` (`ImportWndProc`,
  `ShowImportDialog`, `DrawImportCheckRow`, `DrawDialogButton`). Owner-draw checkboxes
  with accented checkmark, owner-draw buttons (accented primary),
  dynamic height based on the number of parameters present, warning
  "Select at least one parameter to import." integrated into the window
  (no more `MessageBox`), `Esc`/close = cancel.
- **Export/import messages**: generic modal window
  `KeyBacklightSyncMessageWindow` (`MessageWndProc`, `ShowThemedMessage`) for
  export/import confirmations and errors (width 500 DIP, text measured
  with `DrawText` + `DT_CALCRECT`, owner-draw OK button, errors in red);
  replaces `ShowInfo`/`ShowError` in these two flows.
- `src\KeyBacklightSync.rc` returns to the icon only; `src\Resource.h` keeps only
  `IDC_IMPORT_TOGGLE` and `IDC_IMPORT_ROW_BASE`.

### Tests performed

- Dark theme (`GuiTheme=2`) + import: dark preview (screenshot: background 28/28/28,
  accented checkboxes, dark buttons), **Deselect all** then **Import
  selection** → pink warning displayed, window kept open;
  check `ThreshHigh` + `TimerSeconds` → import → dark confirmation
  message visible (screenshot), registry `T=25/70`, `Timer=1/45`, other values
  unchanged; clicking OK closes the message.
- Light theme (`GuiTheme=1`) + import: light preview (screenshot), **Cancel** →
  window closed, registry unchanged.
- Export in dark theme: save dialog → file created → dark confirmation
  message visible and closed by OK.
- CLI unchanged (`--dry-run`, `--only`, `--all --yes`); user configuration
  restored at end of tests.

## 2026-12-21 — Import preview and selection

### ⚠️ Errors and issues

- ⚠️ **Fixed — `--only Key1,Key2` in PowerShell**: the unquoted comma
  is split into multiple arguments by PowerShell (`Unknown option:
  ThreshHigh`). → `--only` now consumes all following arguments
  until the next `--` option; `--only A,B`, `--only A B` and
  `--only "A,B"` work.
- ⚠️ **Open limitation**: the GUI preview window is a native dialog
  (dark title, light content) with a fixed height designed for 11
  parameters (empty lines if the file contains fewer).
- ⚠️ **Open limitation**: interactive `import` requires a terminal or piped
  responses; for scripts, use `--yes` with `--only`/`--all`.
- ❌ **Untested**: interactive input in a real keyboard terminal (tests
  via piped input); light theme of the preview window.

### Additions

- **Two-step import model** (`ParseImportFile` / `ApplyImportSelection`
  shared by GUI/CLI): read + validate without writing, preview of
  `current → new` values (actual new values after normalization),
  then write only the selected parameters.
- **GUI**: `IDD_IMPORT_PREVIEW` dialog
  (`src\KeyBacklightSync.rc`, `src\Resource.h`, `ImportDialogProc`) after
  choosing the file — one checkbox per parameter present with
  `label [Key]: current → new`, **Check all / Uncheck all** button,
  **Import selection** / **Cancel** buttons, refusal if no box is
  checked, confirmation message with the number of imported parameters.
- **CLI**: `import <file>` displays the numbered preview, offers `a`, `q` or
  numbers, redisplays the retained parameters then asks for confirmation
  `[o/N]`; options `--dry-run`/`--preview`, `--only Key1,Key2`,
  `--all`, `--yes`/`-y`; updated `help`; keyboard/pipe reading via
  `CliReadLine` (`ReadConsoleW` or `ReadFile` + UTF-8).

### Tests performed

- CLI (hidden resident instance):
  - `--dry-run`: 11-line preview (`[n] label (Key): current → new`),
    exit 0, registry unchanged;
  - piped interactive `1 3` + `o`: only `SyncEnabled` and `LevelMid` change
    (`L=1/2/2`, keyboard 2); `q`: cancelled, exit 0; number `99`: exit 1;
  - `--only TimerSeconds,ThreshHigh --yes` and `--only ManualLevel GuiTheme`
    `--yes`: only the listed keys change; unknown key or key absent from the
    file: exit 1;
  - `--all` + `o`: 11 parameters imported, registry and keyboard updated live;
    `--all --yes`: same without confirmation.
- GUI (automated via messages/`SendKeys`): **Import…** →
  file → preview dialog with 11 checked boxes and texts
  `label [Key]: current → new`, buttons verified; **Uncheck all** →
  button becomes **Check all** → check only `ThreshHigh` and
  `TimerSeconds` → **Import selection** → confirmation → registry
  `T=25/70`, `Timer=1/45`, all other values unchanged; dialog
  screenshot checked.
- User configuration restored at end of tests.

## 2026-12-21 — Settings export / import

### ⚠️ Errors and issues

- ⚠️ **Open limitation**: launch with Windows (`Run`) is not exported
  (machine-specific setting).
- ⚠️ **Format**: ASCII/UTF-8 text file `key=value`; a UTF-16
  file (Notepad "Unicode") is not recognized. Thresholds/delay not in steps of 5
  are rounded by normalization.
- ⚠️ **Enlarged window**: 798 DIP high instead of 721 for the new
  "Settings" card.
- ❌ **Untested**: files with exotic comments/spaces beyond the covered
  cases (UTF-8 BOM, unknown keys, section), import from another
  PC/account.

### Additions

- **Shared GUI/CLI**: `ExportSettingsFile` / `ImportSettingsFile` in
  `src\KeyBacklightSync.cpp` — format `[KeyBacklightSync]` + `SyncEnabled`,
  `LevelLow/Mid/High`, `ThreshLow/High`, `TimerEnabled`, `TimerSeconds`,
  `MouseActivity`, `ManualLevel`, `GuiTheme`. Import starts from the current
  config, applies only keys present, ignores unknown keys,
  validates all values before writing (failure = no change) then
  normalizes.
- **GUI**: **"Settings"** card with owner-draw buttons
  **"Export…"** / **"Import…"** (`GetSaveFileNameW` /
  `GetOpenFileNameW`, `*.ini` filter), live reload
  (`ReloadFromRegistry`) and confirmation/error message.
- **CLI**: `export <file.ini>` and `import <file.ini>` (updated `help`
  output); import with resident instance = live reload,
  without instance = keyboard level applied directly.
- `build.cmd`: `comdlg32.lib` added; `README.md` updated (commands,
  format, limitations).

### Tests performed

- CLI with resident instance (hidden): `export` → compliant file
  (12 keys + header); changes (`level 2`, `delay 30`, `map low 0`,
  `threshold low 10`, `mouse off`, `theme dark`, `timer off` → registry
  `Sync=0 T=10/60 L=0/1/2 Timer=0/30 Mouse=0 Manual=2 Theme=2`, keyboard 2);
  `import` of the file → registry restored (`Sync=1 T=25/60 L=1/1/2
  Timer=1/15 Mouse=1 Manual=1 Theme=0`), keyboard 1, screen 40%.
- Partial import (`TimerSeconds=40` + unknown key) → only the duration changes
  (`Timer=1/40`). Invalid import (`TimerSeconds=3`) → exit 1, message line 2,
  registry unchanged. File with no recognized key → exit 1. Missing file →
  exit 1. `export` without argument → exit 1.
- GUI (automated via messages/`SendKeys`):
  **Export…** opens "Export settings", saves
  `bs_gui_export.ini` (content checked) then confirmation message;
  CLI change (`delay 30`, `theme dark`), **Import…** opens "Import
  settings", selects the file → registry and UI restored
  (`TimerSeconds=15`, `GuiTheme=0`, keyboard 1); screenshot of the new
  card checked.
- User configuration restored at end of tests (timer 15 s, mouse
  enabled, autostart, brightness 40%, keyboard level 1).

## 2026-12-21 — Command-line interface

### ⚠️ Errors and issues

- ⚠️ **Fixed — `open` from the CLI did not show the window** after a
  hidden `start` launch: the first `ShowWindow` call from a process
  started with `STARTUPINFO.wShowWindow = SW_HIDE` remained hidden (Windows
  rule). → explicit `ShowWindow(hwnd, SW_HIDE)` at `--tray` startup
  consumes this first call; `open` then displays the window.
- ⚠️ **Open limitation**: without a resident instance, screen→keyboard tracking
  and the timer do not run continuously; only the configuration,
  keyboard level and brightness are applied immediately.
- ⚠️ **`selfcheck` output** still in ANSI code page (accents replaced
  when redirected).
- ❌ **Untested**: `cmd.exe`/batch integration, other terminals.

### Additions

- **`KeyBacklightSyncCli.exe`** (same source compiled with `/DKEYBACKLIGHTSYNC_CLI`,
  console subsystem): `status`, `start`, `open`, `quit`, `sync on|off`,
  `mouse on|off`, `timer on|off`, `delay <5..600>`,
  `threshold low|high <0..100>`, `map low|mid|high <0|1|2>`, `level <0|1|2>`,
  `brightness [<0..100>|+N|-N]`, `theme auto|light|dark`, `autostart on|off`,
  `selfcheck`, `help`. Return codes 0/1; `WriteConsoleW` output or UTF-8
  if redirected.
- **Live reload**: the CLI writes `HKCU` then sends `kMsgReload`
  (`SendMessageTimeout` 3 s) to the resident instance; `ReloadFromRegistry`
  reloads the configuration, updates hooks/theme/icon and only applies
  the keyboard if a keyboard-related setting changed. `open`/`quit` use
  `kMsgShow`/`kMsgQuit`.
- **Direct application without resident instance**: the CLI reads brightness
  (WMI) and applies the keyboard level (`\\.\EnergyDrv`); `start`/`open`
  launch `KeyBacklightSync.exe` if it is not running.
- `build.cmd` builds both executables; `README.md` documents all
  commands and operation.

### Tests performed

- `help`, unknown command (exit 1), invalid argument `delay 3` (exit 1),
  `status` with application stopped then running (pid), `brightness` read.
- `start` (hidden window, one process), `open` (visible window),
  `quit` (process terminated, window destroyed).
- Resident instance (hidden) + CLI: `level 2` → keyboard 2, `level 0` → 0;
  `sync on` → computed level (1 at 40%); `map high 1` + `brightness 65` →
  level 1, `map high 2` → level 2; `threshold low 20/30`, `map low` →
  keyboard recalculated live; `delay 5`, `mouse off/on` (power-off after
  idle, mouse ignored when the option is off, keypress turns it back on),
  `timer off/on`; `theme dark/light/auto` (`GuiTheme` 2/1/0); `autostart
  off/on` (Run key deleted/recreated with `--tray`); screenshot after
  CLI: UI updated (dark theme, threshold 30%, low range level 1,
  delay 20 s, manual mode off, mouse enabled).
- Without resident instance: `level 2/0` → keyboard 2/0; `sync on` → level 1;
  `map mid 2` → keyboard 2; `brightness 25` → keyboard 0 (`low=0`);
  `brightness 40` → keyboard 2 (`mid=2`); `map mid 1` → keyboard 1;
  `open` → visible application; `selfcheck` → exit 0.
- Note: during testing, real physical mouse/keyboard activity occasionally
  turned the keyboard back on during the timer's idle phases
  (expected behavior); the logic was revalidated with `GetLastInputInfo`.
- User configuration saved then restored at end of tests.

## 2026-12-21 — Acknowledgments in documentation

### ⚠️ Errors and issues

- No code changes; documentation only (no rebuild).

### Documentation

- `README.md`: **"Acknowledgments"** section (gonwan/ideapad-keyboard-backlight,
  Linux driver `ideapad-laptop` / Rong Zhang, Pillow).

## 2026-12-21 — CPU and memory optimization

### ⚠️ Errors and issues

- ⚠️ **Open limitation**: brightness tracking relies on WMI events
  (`__InstanceModificationEvent WITHIN 1`); fallback to 1 s polling if
  subscription fails is untested in real-world conditions.
- ⚠️ **Measurement**: Windows CPU counter quantum (~15.6 ms); "0 ms
  over 50 s" = less than one quantum, not a microsecond-accurate measurement.
- ⚠️ **WMI subscription**: adds system notification threads (6 to 8
  threads displayed depending on the moment) with no measurable CPU cost.
- ❌ **Untested**: prolonged behavior (hours) of the WMI subscription, long
  sleep.

### Changes

- **Event-driven brightness**: WMI subscription to changes of
  `WmiMonitorBrightness` (received on WMI thread, value stored via
  `InterlockedExchange` + posted message) instead of a WQL request per second
  in the process; resynchronization every 30 s; automatic fallback to
  1 s polling if `ExecNotificationQueryAsync` fails or reports an error
  (`SetStatus`).
- **Dynamic timer**: no more periodic 500 ms tick. A single `SetTimer`
  is rescheduled for the next useful deadline (end of inactivity delay,
  10 s theme check, 30 s WMI resync); wake-up after timer power-off
  goes through `kMsgActivity` posted by the keyboard hook or `WM_INPUT`.
- **Theme**: `GuiTheme` is no longer re-read from the registry in a loop
  (`g.themeMode` in memory, updated on click); `WM_SETTINGCHANGE` remains
  immediate, fallback check every 10 s instead of 500 ms.
- **Refresh**: comparison of a `UiState` struct of integers (no
  allocation) instead of building a status string on every tick; labels,
  tooltip and controls updated only when there is an actual
  change.
- **Mouse**: replacement of the global `WH_MOUSE_LL` hook with raw input
  `RegisterRawInputDevices` (`RIDEV_INPUTSINK`, `WM_INPUT`), registered
  only if timer + mouse option are active; keyboard hook
  `WH_KEYBOARD_LL` installed only if the timer is active.
- **Memory**: release of resident pages (`SetProcessWorkingSetSize`)
  when hiding the window (X) and at `--tray` startup.

### Measurements (IdeaPad Pro 5 16APH8, window in tray, config 30 s / mouse)

| Metric | Before | After |
|---|---|---|
| CPU over 30 s (process) | 171.9 ms (~0.57% of one core) | 0 ms measured (< 1 quantum) |
| CPU over the next 20 s | — | 0 ms measured |
| CPU at startup (at t+3 s) | 125 ms | 78 ms |
| Hidden working set | 22.9 MB | 3.2 MB (1.1 MB after an X→tray) |
| Private memory | 3.34 MB | 2.48 MB |
| Handles | 249 | 209 |

### Tests performed

- `--selfcheck`: exit 0, 11/11 OK.
- Brightness events (timer disabled): 65% → level 2, 25% → 0,
  40% → 1, 50% → 1, 40% → 1 (updated in ≤ ~2 s).
- 5 s timer: idle → level 0; simulated mouse (`mouse_event`, raw input)
  → level 1; idle → level 0; simulated keypress → level 1.
- UI: light/auto theme toggle (`GuiTheme` 1/0), mouse and timer
  switches (`MouseActivity` 1/0, `TimerEnabled` 1/0), screenshot
  checked; X → window hidden, process alive, working set 20.5 → 1.1 MB;
  reopening → visible (5.1 MB).
- Non-regression: user configuration saved then restored after
  the tests (timer 10 s, mouse enabled), screen brightness 40%, keyboard
  level 1.

## 2026-12-21 — Mouse activity support

### ⚠️ Errors and issues

- ⚠️ **Open limitation**: the global mouse hook adds one call per mouse event
  in the session; effect not measured on 1000 Hz mice.
- ❌ **Untested**: very high-frequency mice, RDP/locked sessions.

### Additions

- **"Mouse counts as activity"** option in the "Power-off timer"
  card (enabled by default, `MouseActivity` setting in HKCU):
  global `WH_MOUSE_LL` hook; movements, clicks and wheel reset the
  inactivity counter to zero and turn the keyboard back on, including after a
  timer power-off.
- "Power-off timer" card enlarged (150 DIP instead of 114, window
  721 DIP high); subtitle adapted ("without keypress or mouse" or "without
  keypress").
- `--selfcheck`: 10 assertions (timer + mouse defaults included).

### Tests performed

- `MouseActivity=1`, `TimerSeconds=5`: keyboard level 1 → off (level 0)
  after 5 s idle → simulated mouse movement (`mouse_event`) → level 1.
- Option disabled via the switch (`MouseActivity=0`): idle → level 0;
  mouse movement → stays level 0; simulated keyboard keypress → level 1.
- Option re-enabled: `MouseActivity=1`, keyboard level 1.
- `--selfcheck`: exit 0, 10/10 OK; dark theme screenshot checked
  (subtitle not truncated).

## 2026-12-21 — Initial version

### ⚠️ Errors and issues

- ⚠️ **Fixed — screen brightness adjustment having no effect**: the WMI COM
  call `WmiSetBrightness` triggered in `BN_CLICKED` failed with
  `0x8001010D` (`RPC_E_CANTCALLOUT_ININPUTSYNCCALL`) when a click was sent by
  synchronous message. → The write is deferred via posted message
  (`kMsgApplyBrightness`) and uses the pending value as the base for rapid
  clicks.
- ⚠️ **Fixed — truncated subtitle** in the "Keyboard (manual mode)" card
  (text shortened to "Used when tracking is disabled.").
- ⚠️ **Open limitation**: `--selfcheck` output in ANSI (accents lost when
  redirected).

### Additions

- Win32/GDI+ application (`bin\KeyBacklightSync.exe`): screen → keyboard tracking by
  thresholds (default 25 / 60%, levels 0 / 1 / 2), direct screen brightness
  adjustment (−/+ 5%), manual keyboard mode, inactivity timer (5–600 s, step
  5 s), launch with Windows, Auto/Light/Dark theme and system accent, per-monitor
  DPI, position remembered.
- Notification area icon: left click = open, right click = menu
  (Open, Tracking, Timer, Screen brightness 25/50/75/100%, Keyboard
  backlight, Quit); closing the window = stays in tray; single
  instance; re-adding the icon after Explorer restart (`TaskbarCreated`).
- `--selfcheck`: 9 logic assertions (mapping, threshold normalization,
  delay bounds) + read-only hardware probe.
- `assets\appicon.png` icon + `src\KeyBacklightSync.ico`, tool
  `tools\make_icon.py`, `build.cmd`, `README.md`, `.gitignore`, `LICENSE`.

### Tests performed

- `--selfcheck`: exit 0, 9/9 assertions OK; WMI probe = 40%; EnergyDrv
  probe = capability `0x7`, level 1.
- UI: dark theme and light theme screenshots (125% DPI), toggle
  `Clair`/`Auto` (`GuiTheme` 1 then 0).
- Real correspondence: −/+ brightness clicks (40 → 25 → 20%, keyboard
  level 0; 20 → 30 → 65%, keyboard level 1 then 2; thresholds and levels
  changed → keyboard 2/1/0 consistent); external brightness change
  (direct WMI 65% → level 2, 25% → level 0, 40% → level 1).
- Timer: `TimerSeconds=5`, keyboard off after 5 s idle (level 0,
  state "Off (timer)"), turned back on by simulated keypress (level 1).
- Manual mode: tracking disabled → levels 2 then 1 applied; tracking re-enabled
  → computed level restored.
- Settings: delay ±5 s, timer on/off, Run key `--tray` created then
  deleted, keyboard in manual mode from tray menu (`SyncEnabled=0`).
- Window: X = hidden and process alive; `--tray` = hidden at
  startup; 2nd run = window reopened, single process; tray menu
  "Quit" = clean exit and position saved (`GuiX=300`, `GuiY=200`).
- Reset after tests: `HKCU\Software\KeyBacklightSync` deleted,
  Run key absent, screen brightness 40%, keyboard level 1.
