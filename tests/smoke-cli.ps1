$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$cli = Join-Path $root 'bin\KeyBacklightSyncCli.exe'
if (-not (Test-Path $cli)) {
    throw "CLI not found: $cli"
}
$tmp = Join-Path ([IO.Path]::GetTempPath()) ("KeyBacklightSync-smoke-" + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $tmp | Out-Null
try {
    $versionText = (& $cli version | Out-String).Trim()
    if ($LASTEXITCODE -ne 0 -or $versionText -notmatch '^KeyBacklight Sync \d+\.\d+\.\d+(-[0-9A-Za-z.-]+)?$') {
        throw "version output invalid: $versionText"
    }

    $upperVersion = (& $cli VERSION | Out-String).Trim()
    if ($LASTEXITCODE -ne 0 -or $upperVersion -notmatch '^KeyBacklight Sync \d+\.\d+\.\d+(-[0-9A-Za-z.-]+)?$') {
        throw "uppercase version output invalid: $upperVersion"
    }

    $helpText = (& $cli HELP | Out-String)
    if ($LASTEXITCODE -ne 0 -or $helpText -notmatch 'Commands:|Commandes') {
        throw "uppercase help output invalid"
    }

    $aboutText = (& $cli about | Out-String).Trim()
    if ($LASTEXITCODE -ne 0 -or $aboutText -notmatch 'KeyBacklight Sync \d+\.\d+\.\d+') {
        throw "about output invalid"
    }

    $ini = Join-Path $tmp 'import.ini'
    @('; smoke test', '[KeyBacklightSync]', 'ThreshLow=90') |
        Set-Content -Path $ini -Encoding ASCII

    & $cli import $ini --dry-run --only ThreshLow -y | Out-Null
    if ($LASTEXITCODE -ne 0) {
        throw "dry-run --only ThreshLow -y failed ($LASTEXITCODE)"
    }

    & $cli import $ini --dry-run --only Bidule 2>$null | Out-Null
    if ($LASTEXITCODE -ne 1) {
        throw "dry-run --only Bidule should fail ($LASTEXITCODE)"
    }

    $out = Join-Path $tmp 'export.ini'
    & $cli export $out | Out-Null
    if ($LASTEXITCODE -ne 0) {
        throw "export failed ($LASTEXITCODE)"
    }
    if (-not (Test-Path $out)) {
        throw "export file missing"
    }
    if (Test-Path ($out + '.tmp')) {
        throw "export temporary file left behind"
    }
    $text = Get-Content -Raw $out
    if ($text -notmatch '(?m)^\[KeyBacklightSync\]') {
        throw "export section missing"
    }
    if ($text -notmatch '(?m)^ThreshLow=\d+\r?$') {
        throw "export ThreshLow missing"
    }
    Write-Host 'CLI smoke tests: OK'
} finally {
    Remove-Item $tmp -Recurse -Force -ErrorAction SilentlyContinue
}
