[CmdletBinding()]
param([string] $Compiler = 'cl.exe', [string] $Linker = 'link.exe')
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path "$PSScriptRoot/../..").Path
$out = Join-Path $PSScriptRoot build
$package = Join-Path $out plugins
$client = Join-Path $package KrillUsage
New-Item -ItemType Directory -Force "$client/src" | Out-Null
function Check([string] $step) { if ($LASTEXITCODE -ne 0) { throw "$step failed ($LASTEXITCODE)" } }
$compilerPath = (Get-Command $Compiler -CommandType Application -TotalCount 1 -ErrorAction Stop).Source
$linkerPath = (Get-Command $Linker -CommandType Application -TotalCount 1 -ErrorAction Stop).Source
Push-Location $out
try {
    & $compilerPath /nologo /c /O2 /MT /EHsc /utf-8 /std:c++14 /D_WIN32_WINNT=0x0601 /FoPlugin.obj "$PSScriptRoot/Plugin.cpp"
    Check 'C++ compilation'
    $systemLib = if ($env:KRILL_TM_SYSTEM_LIB) { $env:KRILL_TM_SYSTEM_LIB -split ';' } else { 'kernel32.lib', 'gdi32.lib', 'user32.lib', 'advapi32.lib' }
    & $linkerPath /nologo /DLL /MACHINE:X64 /OUT:plugins/KrillUsage.dll /IMPLIB:KrillUsage.lib Plugin.obj $systemLib
    Check 'DLL link'
    $csc = "$env:WINDIR/Microsoft.NET/Framework64/v4.0.30319/csc.exe"
    & $csc /nologo /codepage:65001 /platform:x64 /target:winexe /optimize+ "/out:$client\KrillClient.exe" /r:System.Security.dll /r:System.Web.Extensions.dll /r:System.Windows.Forms.dll /r:System.Drawing.dll "$PSScriptRoot\KrillClient.cs"
    Check 'Client compilation'
    [IO.File]::WriteAllText("$client/package.json", '{"name":"krill-usage-trafficmonitor","version":"0.1.4","krillUserAgent":"Krill-Usage-TrafficMonitor"}')
    Copy-Item "$PSScriptRoot/worker.cjs", "$root/LICENSE", "$root/NOTICE" $client
    Copy-Item "$PSScriptRoot/sdk/LICENSE" "$client/TrafficMonitor-SDK-LICENSE.txt"
    foreach ($file in 'api','model','format','constants','jwt') { Copy-Item "$root/src/$file.js" "$client/src" }
    Copy-Item "$PSScriptRoot/README.md" $out
    Compress-Archive -Path $package,"$out/README.md" -DestinationPath "$out/KrillUsage-TrafficMonitor-0.1.4-x64.zip" -Force
} finally { Pop-Location }
Write-Output "$out/KrillUsage-TrafficMonitor-0.1.4-x64.zip"
