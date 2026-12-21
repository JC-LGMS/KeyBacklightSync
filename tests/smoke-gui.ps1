$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$exe = Join-Path $root 'bin\KeyBacklightSync.exe'
$cli = Join-Path $root 'bin\KeyBacklightSyncCli.exe'
if (-not (Test-Path $exe) -or -not (Test-Path $cli)) {
    throw 'GUI or CLI executable missing'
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
}
'@
function Wait-Until([scriptblock]$Condition, [int]$TimeoutMs = 8000) {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.ElapsedMilliseconds -lt $TimeoutMs) {
        if (& $Condition) { return $true }
        Start-Sleep -Milliseconds 100
    }
    return $false
}
$proc = Start-Process -FilePath $exe -ArgumentList '--tray' -WorkingDirectory (Split-Path $exe -Parent) -PassThru
try {
    $found = Wait-Until {
        [GuiSmoke]::FindWindowW('KeyBacklightSyncWindow', [NullString]::Value) -ne [IntPtr]::Zero
    }
    if (-not $found) { throw 'main window not found' }
    $hwnd = [GuiSmoke]::FindWindowW('KeyBacklightSyncWindow', [NullString]::Value)
    $initialChildren = [GuiSmoke]::Children($hwnd)
    if ($initialChildren -ne 0) {
        throw "expected 0 child controls in tray at startup, got $initialChildren"
    }

    & $cli open | Out-Null
    $opened = Wait-Until {
        [GuiSmoke]::IsWindowVisible($hwnd) -and [GuiSmoke]::Children($hwnd) -ge 33
    }
    if (-not $opened) { throw 'window did not open with 33 controls' }
    $title = [GuiSmoke]::Title($hwnd)
    if ($title -notmatch '^KeyBacklight Sync \d+\.\d+\.\d+ ') {
        throw "unexpected title: $title"
    }
    $texts = [GuiSmoke]::Texts($hwnd)
    $syncLabel = $texts | Where-Object {
        $_ -match '^(Suivi écran → clavier|Screen → keyboard sync) \((activé|on)\)$'
    } | Select-Object -First 1
    if (-not $syncLabel) {
        throw "sync control accessible name not refreshed: $($texts | Select-Object -First 3 | Join-String -Separator ' | ')"
    }

    [GuiSmoke]::PostMessageW($hwnd, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero) | Out-Null
    $hidden = Wait-Until {
        -not [GuiSmoke]::IsWindowVisible($hwnd) -and [GuiSmoke]::Children($hwnd) -eq 0
    }
    if (-not $hidden) { throw 'window did not hide and destroy its controls' }

    & $cli open | Out-Null
    $reopened = Wait-Until {
        [GuiSmoke]::IsWindowVisible($hwnd) -and [GuiSmoke]::Children($hwnd) -ge 33
    }
    if (-not $reopened) { throw 'window did not reopen with 33 controls' }
    $texts = [GuiSmoke]::Texts($hwnd)
    $syncLabel = $texts | Where-Object {
        $_ -match '^(Suivi écran → clavier|Screen → keyboard sync) \((activé|on)\)$'
    } | Select-Object -First 1
    if (-not $syncLabel) {
        throw "sync control accessible name not refreshed after reopen: $($texts | Select-Object -First 3 | Join-String -Separator ' | ')"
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
}
