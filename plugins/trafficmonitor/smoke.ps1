$ErrorActionPreference = 'Stop'
# This test seeds a synthetic DPAPI token and starts the upstream GUI. Do not run it
# over an existing profile/install. It is intended for disposable Windows runners.
if ($env:GITHUB_ACTIONS -ne 'true' -or $env:RUNNER_OS -ne 'Windows') {
    throw 'Use a disposable Windows GitHub Actions runner.'
}
$build = Join-Path $PSScriptRoot build
$root = Join-Path $env:RUNNER_TEMP ('krill-tm-' + [guid]::NewGuid().ToString('N'))
$token = Join-Path ([Environment]::GetFolderPath('LocalApplicationData')) 'KrillUsage/TrafficMonitor/session.dat'
$settings = 'HKCU:/Software/KrillUsage/TrafficMonitor'
if ((Test-Path $token) -or (Test-Path $settings) -or (Get-Process TrafficMonitor -ErrorAction SilentlyContinue)) {
    throw 'Existing TrafficMonitor test state; refusing to modify the profile.'
}
New-Item -ItemType Directory $root | Out-Null
$hostProcess = $null
$tokenStream = $null
$createdToken = $false
try {
    $archive = Join-Path $root upstream.zip
    $url = 'https://github.com/zhongyang219/TrafficMonitor/releases/download/V1.85.1/TrafficMonitor_V1.85.1_x64_Lite.zip'
    Invoke-WebRequest -Uri $url -OutFile $archive
    if ((Get-FileHash $archive -Algorithm SHA256).Hash -ne '7805ea17336faffe51346e0f4e8dc9d487cc1b8c80499cc1a6312a28ccac3dc1') {
        throw 'Unexpected TrafficMonitor release ZIP hash'
    }
    Expand-Archive -LiteralPath $archive -DestinationPath $root
    $hostDir = Join-Path $root TrafficMonitor
    Expand-Archive -LiteralPath "$build/KrillUsage-TrafficMonitor-0.1.4-x64.zip" -DestinationPath $hostDir
    $pluginDir = Join-Path $hostDir plugins
    $client = Join-Path $pluginDir KrillUsage
    if ((Get-Content "$client/TrafficMonitor-SDK-LICENSE.txt" -Raw) -notmatch '^MIT License') {
        throw 'The ZIP does not include the expected SDK license'
    }

    # Only the extracted test copy receives this offline fixture. The packaged
    # worker, DLL and .NET helper are unmodified. No account or network is used.
    @'
"use strict";
exports.fetchSubscription = async (token) => {
  if (token !== "krill-ci-synthetic" || process.env.NODE_TLS_REJECT_UNAUTHORIZED !== undefined)
    throw new Error("Unexpected worker input or TLS environment");
  return { creditBalance: 3, subscriptions: [
    { name: "CI plan", status: "active", remaining: 23, limit: 60, type: "daily",
      resetAt: new Date(Date.now() + 86400000).toISOString() }
  ] };
};
'@ | Set-Content -LiteralPath "$client/src/api.js" -Encoding ascii
    Add-Type -AssemblyName System.Security.Cryptography.ProtectedData
    New-Item -ItemType Directory -Path (Split-Path $token) -Force | Out-Null
    $protected = [Security.Cryptography.ProtectedData]::Protect(
        [Text.Encoding]::UTF8.GetBytes('krill-ci-synthetic'), $null,
        [Security.Cryptography.DataProtectionScope]::CurrentUser)
    $tokenStream = [IO.File]::Open($token, [IO.FileMode]::CreateNew)
    $createdToken = $true
    $tokenStream.Write($protected, 0, $protected.Length)
    $tokenStream.Dispose()
    $tokenStream = $null

    $dll = Join-Path $pluginDir KrillUsage.dll
    $hostProcess = Start-Process -FilePath "$hostDir/TrafficMonitor.exe" -WorkingDirectory $hostDir -PassThru
    $loaded = $false
    for ($i = 0; $i -lt 60; $i++) {
        if ($hostProcess.HasExited) { throw "TrafficMonitor exited early ($($hostProcess.ExitCode))" }
        $hostProcess.Refresh()
        if ($hostProcess.Modules.FileName -contains $dll) { $loaded = $true; break }
        Start-Sleep -Milliseconds 500
    }
    if (!$loaded) { throw 'Official TrafficMonitor did not load the packaged DLL' }
    Write-Host 'Official TrafficMonitor V1.85.1 x64 Lite loaded the packaged DLL'
    Stop-Process -Id $hostProcess.Id
    $hostProcess.WaitForExit()

    $probe = Join-Path $root smoke.exe
    Push-Location $root
    try {
        & cl.exe /nologo /EHsc /MT /utf-8 /std:c++14 "/Fe$probe" "$PSScriptRoot/smoke.cpp" gdi32.lib user32.lib
        if ($LASTEXITCODE -ne 0) { throw "ABI probe compilation failed ($LASTEXITCODE)" }
        $env:NODE_TLS_REJECT_UNAUTHORIZED = '0'
        & $probe $dll
        if ($LASTEXITCODE -ne 0) { throw "ABI/render probe failed ($LASTEXITCODE)" }

        # Exercise the DLL's account-change state machine without driving WinForms.
        # Swap in a deterministic fake helper only in the disposable extracted copy.
        $csc = "$env:WINDIR/Microsoft.NET/Framework64/v4.0.30319/csc.exe"
        $fixtureSource = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot 'smoke-cooldown.cs'))
        $fixtureOutput = [IO.Path]::GetFullPath((Join-Path $client 'KrillClient.exe'))
        & $csc /nologo /platform:x64 /target:winexe "/out:$fixtureOutput" $fixtureSource
        if ($LASTEXITCODE -ne 0) { throw "Cooldown fixture compilation failed ($LASTEXITCODE)" }
        & $probe $dll cooldown
        if ($LASTEXITCODE -ne 0) { throw "Cooldown probe failed ($LASTEXITCODE)" }

        $refreshSource = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot 'smoke-refresh.cs'))
        & $csc /nologo /platform:x64 /target:winexe "/out:$fixtureOutput" $refreshSource
        if ($LASTEXITCODE -ne 0) { throw "Refresh fixture compilation failed ($LASTEXITCODE)" }
        try {
            foreach ($mode in 'auto','manual') {
                $phaseDir = Join-Path $root $mode
                New-Item -ItemType Directory $phaseDir | Out-Null
                $env:KRILL_SMOKE_REFRESH_DIR = $phaseDir
                $env:KRILL_SMOKE_REFRESH_MODE = $mode
                & $probe $dll $mode $phaseDir
                if ($LASTEXITCODE -ne 0) { throw "$mode refresh probe failed ($LASTEXITCODE)" }
            }
        } finally {
            Remove-Item Env:KRILL_SMOKE_REFRESH_DIR, Env:KRILL_SMOKE_REFRESH_MODE -ErrorAction SilentlyContinue
        }
    } finally { Pop-Location }
} finally {
    if ($hostProcess -and !$hostProcess.HasExited) {
        Stop-Process -Id $hostProcess.Id
        $hostProcess.WaitForExit()
    }
    if ($tokenStream) { $tokenStream.Dispose() }
    if ($createdToken) { Remove-Item -LiteralPath $token -Force }
    Remove-Item -LiteralPath $root -Force -Recurse
}
