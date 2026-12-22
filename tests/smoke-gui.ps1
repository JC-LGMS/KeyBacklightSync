$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$exe = Join-Path $root 'bin\KeyBacklightSync.exe'
$cli = Join-Path $root 'bin\KeyBacklightSyncCli.exe'
if (-not (Test-Path $exe) -or -not (Test-Path $cli)) {
    throw 'GUI or CLI executable missing'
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
    [DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr h, uint msg, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr h, int id);
    public delegate bool EnumProc(IntPtr h, IntPtr l);
    [DllImport("user32.dll")] public static extern bool EnumChildWindows(IntPtr h, EnumProc p, IntPtr l);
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
    $hwnd = [GuiSmoke]::FindWindowW('KeyBacklightSyncWindow', [NullString]::Value)
    if ([GuiSmoke]::Children($hwnd) -ne 0) {
        throw "expected 0 child controls in tray at startup, got $([GuiSmoke]::Children($hwnd))"
    }

    & $cli open | Out-Null
    $opened = Wait-Until {
        [GuiSmoke]::IsWindowVisible($hwnd) -and [GuiSmoke]::Children($hwnd) -ge 36
    }
    if (-not $opened) { throw 'window did not open with 36 controls' }
    $title = [GuiSmoke]::Title($hwnd)
    if ($title -notmatch '^KeyBacklight Sync \d+\.\d+\.\d+ ') {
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

    # CLI write then reset to defaults.
    & $cli threshold low 30 | Out-Null
    if ($LASTEXITCODE -ne 0 -or (Get-RegDword 'ThreshLow' 25) -ne 30) {
        throw 'threshold write failed'
    }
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
    Remove-Item $regBackup -Force -ErrorAction SilentlyContinue
}
