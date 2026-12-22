$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$exe = Join-Path $root 'bin\KeyBacklightSync.exe'
$cli = Join-Path $root 'bin\KeyBacklightSyncCli.exe'
if (-not (Test-Path $exe) -or -not (Test-Path $cli)) {
    throw 'GUI or CLI executable missing'
}
$existing = Get-Process -Name 'KeyBacklightSync' -ErrorAction SilentlyContinue
if ($existing) {
    $pids = ($existing | ForEach-Object { $_.Id }) -join ', '
    throw "KeyBacklightSync is already running (pid $pids); close it before smoke tests"
}
$regPath = 'HKCU:\Software\KeyBacklightSync'
$hadKey = Test-Path $regPath
$originalNames = @()
if ($hadKey) {
    $originalNames = (Get-ItemProperty -Path $regPath).PSObject.Properties.Name |
        Where-Object { $_ -notlike 'PS*' }
}
$regBackup = Join-Path ([IO.Path]::GetTempPath()) ("KeyBacklightSync-reg-" + [guid]::NewGuid().ToString('N') + '.reg')
if ($hadKey) {
    & reg export 'HKCU\Software\KeyBacklightSync' $regBackup /y | Out-Null
}
$runPath = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run'
$runName = 'KeyBacklightSync'
$hadRun = $false
$runValue = $null
try {
    $runValue = (Get-ItemProperty -Path $runPath -Name $runName -ErrorAction Stop).$runName
    $hadRun = $true
} catch {}
function Get-RegDword([string]$Name, [int]$Default) {
    try {
        return [int](Get-ItemProperty -Path $regPath -Name $Name -ErrorAction Stop).$Name
    } catch {
        return $Default
    }
}
function Wait-Until([scriptblock]$Condition, [int]$TimeoutMs = 8000) {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.ElapsedMilliseconds -lt $TimeoutMs) {
        if (& $Condition) { return $true }
        Start-Sleep -Milliseconds 100
    }
    return $false
}
Add-Type @'
using System;
using System.Text;
using System.Collections.Generic;
using System.Runtime.InteropServices;
public static class GuiSmoke {
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern IntPtr FindWindowW(string cls, string title);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetWindowTextW(IntPtr h, StringBuilder sb, int max);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetClassNameW(IntPtr h, StringBuilder sb, int max);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern IntPtr SendMessageW(IntPtr h, uint msg, IntPtr w, string l);
    [DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr h, uint msg, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32.dll")] public static extern bool IsWindow(IntPtr h);
    [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr h, int id);
    [DllImport("user32.dll")] public static extern int GetDlgCtrlID(IntPtr h);
    [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h, IntPtr after, int x, int y, int cx, int cy, uint flags);
    [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    public delegate bool EnumProc(IntPtr h, IntPtr l);
    [DllImport("user32.dll")] public static extern bool EnumChildWindows(IntPtr h, EnumProc p, IntPtr l);
    [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc p, IntPtr l);
    public static string ClassOf(IntPtr h) {
        var sb = new StringBuilder(128);
        GetClassNameW(h, sb, 128);
        return sb.ToString();
    }
    public static IntPtr FindTop(uint pid, string cls) {
        IntPtr found = IntPtr.Zero;
        EnumWindows((h, l) => {
            uint p;
            GetWindowThreadProcessId(h, out p);
            if (p == pid && IsWindowVisible(h) && ClassOf(h) == cls) {
                found = h;
                return false;
            }
            return true;
        }, IntPtr.Zero);
        return found;
    }
    public static IntPtr FindChild(IntPtr parent, string cls, int id) {
        IntPtr found = IntPtr.Zero;
        EnumChildWindows(parent, (h, l) => {
            if (ClassOf(h) == cls && GetDlgCtrlID(h) == id) {
                found = h;
                return false;
            }
            return true;
        }, IntPtr.Zero);
        return found;
    }
    public static int Children(IntPtr h) {
        int n = 0;
        if (h == IntPtr.Zero) return 0;
        EnumChildWindows(h, (c, l) => { n++; return true; }, IntPtr.Zero);
        return n;
    }
    public static List<string> Texts(IntPtr h) {
        var list = new List<string>();
        if (h == IntPtr.Zero) return list;
        EnumChildWindows(h, (c, l) => {
            var sb = new StringBuilder(256);
            GetWindowTextW(c, sb, 256);
            list.Add(sb.ToString());
            return true;
        }, IntPtr.Zero);
        return list;
    }
    public static string Title(IntPtr h) {
        var sb = new StringBuilder(256);
        GetWindowTextW(h, sb, 256);
        return sb.ToString();
    }
    public static bool HasText(IntPtr h, string pattern) {
        var re = new System.Text.RegularExpressions.Regex(pattern);
        foreach (var text in Texts(h)) {
            if (re.IsMatch(text)) return true;
        }
        return false;
    }
}
'@
$proc = Start-Process -FilePath $exe -ArgumentList '--tray' -WorkingDirectory (Split-Path $exe -Parent) -PassThru
try {
    $found = Wait-Until {
        [GuiSmoke]::FindWindowW('KeyBacklightSyncWindow', [NullString]::Value) -ne [IntPtr]::Zero
    }
    if (-not $found) { throw 'main window not found' }
    if ($proc.HasExited) { throw 'started process exited unexpectedly' }
    $hwnd = [GuiSmoke]::FindWindowW('KeyBacklightSyncWindow', [NullString]::Value)
    $windowPid = [uint32]0
    [GuiSmoke]::GetWindowThreadProcessId($hwnd, [ref]$windowPid) | Out-Null
    if ([int]$windowPid -ne $proc.Id) {
        throw "window belongs to another process ($windowPid, expected $($proc.Id))"
    }
    if ([GuiSmoke]::Children($hwnd) -ne 0) {
        throw "expected 0 child controls in tray at startup, got $([GuiSmoke]::Children($hwnd))"
    }

    & $cli open | Out-Null
    $opened = Wait-Until {
        [GuiSmoke]::IsWindowVisible($hwnd) -and [GuiSmoke]::Children($hwnd) -ge 36
    }
    if (-not $opened) { throw 'window did not open with 36 controls' }
    $title = [GuiSmoke]::Title($hwnd)
    if ($title -notmatch '^KeyBacklight Sync \d+\.\d+\.\d+(-[0-9A-Za-z.-]+)? ') {
        throw "unexpected title: $title"
    }
    $syncPattern = '^(Suivi écran → clavier|Screen → keyboard sync) \((activé|on)\)$'
    if (-not [GuiSmoke]::HasText($hwnd, $syncPattern)) {
        throw "sync control accessible name not refreshed: $([GuiSmoke]::Texts($hwnd) | Select-Object -First 3 | Join-String -Separator ' | ')"
    }

    # Two-page navigation: main settings by default, then advanced and back.
    $pageMain = [GuiSmoke]::GetDlgItem($hwnd, 135)
    $pageAdvanced = [GuiSmoke]::GetDlgItem($hwnd, 136)
    if (-not [GuiSmoke]::IsWindowVisible($pageMain) -or
        -not [GuiSmoke]::IsWindowVisible($pageAdvanced)) {
        throw 'page buttons not visible'
    }
    if (-not [GuiSmoke]::IsWindowVisible([GuiSmoke]::GetDlgItem($hwnd, 101)) -or
        [GuiSmoke]::IsWindowVisible([GuiSmoke]::GetDlgItem($hwnd, 133))) {
        throw 'unexpected initial page'
    }
    [GuiSmoke]::PostMessageW($hwnd, 0x0111, [IntPtr]136, [IntPtr]::Zero) | Out-Null
    $switched = Wait-Until {
        -not [GuiSmoke]::IsWindowVisible([GuiSmoke]::GetDlgItem($hwnd, 101)) -and
        [GuiSmoke]::IsWindowVisible([GuiSmoke]::GetDlgItem($hwnd, 133)) -and
        [GuiSmoke]::IsWindowVisible([GuiSmoke]::GetDlgItem($hwnd, 128))
    }
    if (-not $switched) { throw 'page switch to other settings failed' }
    [GuiSmoke]::PostMessageW($hwnd, 0x0111, [IntPtr]135, [IntPtr]::Zero) | Out-Null
    $back = Wait-Until {
        [GuiSmoke]::IsWindowVisible([GuiSmoke]::GetDlgItem($hwnd, 101)) -and
        -not [GuiSmoke]::IsWindowVisible([GuiSmoke]::GetDlgItem($hwnd, 133)) -and
        -not [GuiSmoke]::IsWindowVisible([GuiSmoke]::GetDlgItem($hwnd, 128))
    }
    if (-not $back) { throw 'page switch back to main settings failed' }

    # Resize to force scrolling, scroll, then switch pages and return.
    [GuiSmoke]::SetWindowPos($hwnd, [IntPtr]::Zero, 0, 0, 640, 420, 0x0002 -bor 0x0004 -bor 0x0010) | Out-Null
    Start-Sleep -Milliseconds 200
    [GuiSmoke]::PostMessageW($hwnd, 0x0115, [IntPtr]1, [IntPtr]::Zero) | Out-Null
    [GuiSmoke]::PostMessageW($hwnd, 0x0115, [IntPtr]1, [IntPtr]::Zero) | Out-Null
    Start-Sleep -Milliseconds 100
    if (-not [GuiSmoke]::IsWindowVisible([GuiSmoke]::GetDlgItem($hwnd, 135)) -or
        -not [GuiSmoke]::IsWindowVisible([GuiSmoke]::GetDlgItem($hwnd, 136))) {
        throw 'page buttons hidden after scroll/resize'
    }
    [GuiSmoke]::PostMessageW($hwnd, 0x0111, [IntPtr]136, [IntPtr]::Zero) | Out-Null
    $scrolledSwitch = Wait-Until {
        [GuiSmoke]::IsWindowVisible([GuiSmoke]::GetDlgItem($hwnd, 133)) -and
        -not [GuiSmoke]::IsWindowVisible([GuiSmoke]::GetDlgItem($hwnd, 101))
    }
    if (-not $scrolledSwitch) { throw 'page switch failed after resize/scroll' }
    [GuiSmoke]::PostMessageW($hwnd, 0x0111, [IntPtr]135, [IntPtr]::Zero) | Out-Null
    $scrolledBack = Wait-Until {
        [GuiSmoke]::IsWindowVisible([GuiSmoke]::GetDlgItem($hwnd, 101)) -and
        -not [GuiSmoke]::IsWindowVisible([GuiSmoke]::GetDlgItem($hwnd, 133))
    }
    if (-not $scrolledBack) { throw 'page switch back failed after resize/scroll' }

    # About panel keyboard: Tab does not close, Escape and Enter on Close do.
    function Open-About {
        [GuiSmoke]::PostMessageW($hwnd, 0x0111, [IntPtr]133, [IntPtr]::Zero) | Out-Null
        $openedAbout = Wait-Until {
            [GuiSmoke]::FindWindowW('KeyBacklightSyncAbout', [NullString]::Value) -ne [IntPtr]::Zero
        }
        if (-not $openedAbout) { throw 'About panel did not open' }
        return [GuiSmoke]::FindWindowW('KeyBacklightSyncAbout', [NullString]::Value)
    }
    $about = Open-About
    [GuiSmoke]::PostMessageW($about, 0x0100, [IntPtr]0x09, [IntPtr]::Zero) | Out-Null
    Start-Sleep -Milliseconds 150
    if ([GuiSmoke]::FindWindowW('KeyBacklightSyncAbout', [NullString]::Value) -eq [IntPtr]::Zero) {
        throw 'Tab closed the About panel'
    }
    [GuiSmoke]::PostMessageW($about, 0x0100, [IntPtr]0x1B, [IntPtr]::Zero) | Out-Null
    if (-not (Wait-Until { [GuiSmoke]::FindWindowW('KeyBacklightSyncAbout', [NullString]::Value) -eq [IntPtr]::Zero })) {
        throw 'Escape did not close the About panel'
    }
    $about = Open-About
    [GuiSmoke]::PostMessageW($about, 0x0100, [IntPtr]0x0D, [IntPtr]::Zero) | Out-Null
    if (-not (Wait-Until { [GuiSmoke]::FindWindowW('KeyBacklightSyncAbout', [NullString]::Value) -eq [IntPtr]::Zero })) {
        throw 'Enter on Close did not close the About panel'
    }

    # Timer toggle writes HKCU and refreshes the accessible name; toggle back.
    $initialTimer = Get-RegDword 'TimerEnabled' 1
    $expectedTimer = 1 - $initialTimer
    $expectedTimerPattern = if ($expectedTimer -eq 1) {
        '^(Minuteur d.extinction|Back-off timer) \((activé|on)\)$'
    } else {
        '^(Minuteur d.extinction|Back-off timer) \((désactivé|off)\)$'
    }
    [GuiSmoke]::PostMessageW($hwnd, 0x0111, [IntPtr]102, [IntPtr]::Zero) | Out-Null
    $toggled = Wait-Until {
        (Get-RegDword 'TimerEnabled' 1) -eq $expectedTimer -and
        [GuiSmoke]::HasText($hwnd, $expectedTimerPattern)
    }
    if (-not $toggled) { throw 'timer toggle did not update registry and accessible name' }
    [GuiSmoke]::PostMessageW($hwnd, 0x0111, [IntPtr]102, [IntPtr]::Zero) | Out-Null
    $restored = Wait-Until {
        (Get-RegDword 'TimerEnabled' 1) -eq $initialTimer
    }
    if (-not $restored) { throw 'timer toggle did not restore initial value' }

    # CLI write then reset to defaults (including autostart and window position).
    & $cli threshold low 30 | Out-Null
    if ($LASTEXITCODE -ne 0 -or (Get-RegDword 'ThreshLow' 25) -ne 30) {
        throw 'threshold write failed'
    }
    New-Item -Path $regPath -Force | Out-Null
    New-ItemProperty -Path $regPath -Name 'GuiX' -Value 123 -PropertyType DWord -Force | Out-Null
    New-ItemProperty -Path $regPath -Name 'GuiY' -Value 456 -PropertyType DWord -Force | Out-Null
    & $cli autostart on | Out-Null
    if ($LASTEXITCODE -ne 0) { throw 'autostart enable failed' }
    $runSet = $false
    try {
        $null = (Get-ItemProperty -Path $runPath -Name $runName -ErrorAction Stop).$runName
        $runSet = $true
    } catch {}
    if (-not $runSet) { throw 'autostart key missing after enable' }
    & $cli reset --yes | Out-Null
    if ($LASTEXITCODE -ne 0) { throw 'reset command failed' }
    $defaults = Wait-Until {
        (Get-RegDword 'ThreshLow' 25) -eq 25 -and
        (Get-RegDword 'ThreshHigh' 60) -eq 60 -and
        (Get-RegDword 'TimerEnabled' 1) -eq 1 -and
        (Get-RegDword 'TimerSeconds' 30) -eq 30 -and
        (Get-RegDword 'GuiTheme' 0) -eq 0
    }
    if (-not $defaults) { throw 'reset did not restore default settings' }
    $cleared = Wait-Until {
        $runGone = $false
        try {
            $null = (Get-ItemProperty -Path $runPath -Name $runName -ErrorAction Stop).$runName
        } catch {
            $runGone = $true
        }
        $runGone -and
        -not (Get-ItemProperty -Path $regPath -Name 'GuiX' -ErrorAction SilentlyContinue) -and
        -not (Get-ItemProperty -Path $regPath -Name 'GuiY' -ErrorAction SilentlyContinue)
    }
    if (-not $cleared) { throw 'reset did not clear autostart or window position' }

    # Real GUI import: native file picker, linked threshold rows, empty warning, apply.
    $guiImportFile = Join-Path ([IO.Path]::GetTempPath()) ("KeyBacklightSync-gui-import-" + [guid]::NewGuid().ToString('N') + '.ini')
    try {
        @('[KeyBacklightSync]', 'ThreshLow=50') |
            Set-Content -Path $guiImportFile -Encoding ASCII
        [GuiSmoke]::PostMessageW($hwnd, 0x0111, [IntPtr]129, [IntPtr]::Zero) | Out-Null
        $fileDialog = [IntPtr]::Zero
        $gotFileDialog = Wait-Until {
            $script:fileDialog = [GuiSmoke]::FindTop([uint32]$proc.Id, '#32770')
            $script:fileDialog -ne [IntPtr]::Zero
        }
        if (-not $gotFileDialog) { throw 'import file dialog not found' }
        $edit = [GuiSmoke]::FindChild($fileDialog, 'Edit', 1148)
        if ($edit -eq [IntPtr]::Zero) {
            $edit = [GuiSmoke]::FindChild($fileDialog, 'Edit', 1152)
        }
        if ($edit -eq [IntPtr]::Zero) { throw 'import file dialog edit not found' }
        [GuiSmoke]::SendMessageW($edit, 0x000C, [IntPtr]::Zero, $guiImportFile) | Out-Null
        [GuiSmoke]::PostMessageW($fileDialog, 0x0111, [IntPtr]1, [IntPtr]::Zero) | Out-Null
        $importDlg = [IntPtr]::Zero
        $gotImportDlg = Wait-Until {
            $script:importDlg = [GuiSmoke]::FindTop([uint32]$proc.Id, 'KeyBacklightSyncImportWindow')
            $script:importDlg -ne [IntPtr]::Zero
        }
        if (-not $gotImportDlg) { throw 'import preview dialog not found' }
        # Unchecking one threshold row unchecks the linked row; OK with none keeps the dialog open.
        [GuiSmoke]::PostMessageW($importDlg, 0x0111, [IntPtr]1100, [IntPtr]::Zero) | Out-Null
        Start-Sleep -Milliseconds 150
        [GuiSmoke]::PostMessageW($importDlg, 0x0111, [IntPtr]1, [IntPtr]::Zero) | Out-Null
        Start-Sleep -Milliseconds 250
        if (-not [GuiSmoke]::IsWindow($importDlg)) {
            throw 'import dialog accepted an empty selection'
        }
        # Rechecking the other threshold row rechecks both; OK applies the pair.
        [GuiSmoke]::PostMessageW($importDlg, 0x0111, [IntPtr]1101, [IntPtr]::Zero) | Out-Null
        Start-Sleep -Milliseconds 150
        [GuiSmoke]::PostMessageW($importDlg, 0x0111, [IntPtr]1, [IntPtr]::Zero) | Out-Null
        $applied = Wait-Until {
            -not [GuiSmoke]::IsWindow($importDlg) -and
            (Get-RegDword 'ThreshLow' 25) -eq 50 -and
            (Get-RegDword 'ThreshHigh' 60) -eq 60
        }
        if (-not $applied) { throw 'GUI import did not apply threshold pair' }
        $msgWnd = [IntPtr]::Zero
        $gotMsg = Wait-Until {
            $script:msgWnd = [GuiSmoke]::FindTop([uint32]$proc.Id, 'KeyBacklightSyncMessageWindow')
            $script:msgWnd -ne [IntPtr]::Zero
        }
        if (-not $gotMsg) { throw 'import confirmation not shown' }
        [GuiSmoke]::PostMessageW($msgWnd, 0x0111, [IntPtr]1, [IntPtr]::Zero) | Out-Null
        $closedMsg = Wait-Until {
            [GuiSmoke]::FindTop([uint32]$proc.Id, 'KeyBacklightSyncMessageWindow') -eq [IntPtr]::Zero
        }
        if (-not $closedMsg) { throw 'import confirmation did not close' }
    } finally {
        Remove-Item $guiImportFile -Force -ErrorAction SilentlyContinue
    }

    # Real CLI import writes HKCU and switches the CLI output language.
    $importFile = Join-Path ([IO.Path]::GetTempPath()) ("KeyBacklightSync-import-" + [guid]::NewGuid().ToString('N') + '.ini')
    try {
        @('[KeyBacklightSync]', 'TimerSeconds=45', 'Language=2') |
            Set-Content -Path $importFile -Encoding ASCII
        $importOutput = (& $cli import $importFile --only TimerSeconds,Language --yes | Out-String)
        if ($LASTEXITCODE -ne 0) { throw 'CLI import failed' }
        if ((Get-RegDword 'TimerSeconds' 30) -ne 45) {
            throw 'CLI import did not write TimerSeconds'
        }
        if ((Get-RegDword 'Language' 0) -ne 2) {
            throw 'CLI import did not write Language'
        }
        if ($importOutput -notmatch 'setting\(s\) imported') {
            throw "CLI import output did not use the imported language: $importOutput"
        }
    } finally {
        Remove-Item $importFile -Force -ErrorAction SilentlyContinue
    }

    [GuiSmoke]::PostMessageW($hwnd, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero) | Out-Null
    $hidden = Wait-Until {
        -not [GuiSmoke]::IsWindowVisible($hwnd) -and [GuiSmoke]::Children($hwnd) -eq 0
    }
    if (-not $hidden) { throw 'window did not hide and destroy its controls' }

    & $cli open | Out-Null
    $reopened = Wait-Until {
        [GuiSmoke]::IsWindowVisible($hwnd) -and [GuiSmoke]::Children($hwnd) -ge 36
    }
    if (-not $reopened) { throw 'window did not reopen with 36 controls' }
    if (-not [GuiSmoke]::HasText($hwnd, $syncPattern)) {
        throw "sync control accessible name not refreshed after reopen: $([GuiSmoke]::Texts($hwnd) | Select-Object -First 3 | Join-String -Separator ' | ')"
    }

    [GuiSmoke]::PostMessageW($hwnd, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero) | Out-Null
    $finalHidden = Wait-Until {
        -not [GuiSmoke]::IsWindowVisible($hwnd) -and [GuiSmoke]::Children($hwnd) -eq 0
    }
    if (-not $finalHidden) { throw 'final hide failed' }

    & $cli quit | Out-Null
    if (-not $proc.WaitForExit(5000)) { throw 'app did not exit after quit' }
    Write-Host 'GUI smoke tests: OK'
} finally {
    if (-not $proc.HasExited) {
        try { $proc.Kill() } catch {}
    }
    if ($hadKey) {
        & reg import $regBackup | Out-Null
        $currentNames = (Get-ItemProperty -Path $regPath).PSObject.Properties.Name |
            Where-Object { $_ -notlike 'PS*' }
        foreach ($name in $currentNames) {
            if ($originalNames -notcontains $name) {
                Remove-ItemProperty -Path $regPath -Name $name -ErrorAction SilentlyContinue
            }
        }
    } elseif (Test-Path $regPath) {
        Remove-Item $regPath -Recurse -Force -ErrorAction SilentlyContinue
    }
    if ($hadRun) {
        if (-not (Test-Path $runPath)) { New-Item -Path $runPath -Force | Out-Null }
        Set-ItemProperty -Path $runPath -Name $runName -Value $runValue
    } else {
        Remove-ItemProperty -Path $runPath -Name $runName -ErrorAction SilentlyContinue
    }
    Remove-Item $regBackup -Force -ErrorAction SilentlyContinue
}
