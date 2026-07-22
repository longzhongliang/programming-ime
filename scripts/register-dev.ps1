[CmdletBinding(SupportsShouldProcess)]
param(
    [ValidateSet('Install', 'Uninstall')]
    [string]$Action = 'Install',
    [string]$BuildDirectory = (Join-Path $PSScriptRoot '..\build')
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$installBase = Join-Path $env:ProgramFiles 'CodeFirstPinyinIme'
$installRoot = Join-Path $installBase 'dev-0.4.2'
$priorInstallRoots = @(
    (Join-Path $installBase 'dev'),
    (Join-Path $installBase 'dev-0.2.0'),
    (Join-Path $installBase 'dev-0.3.0'),
    (Join-Path $installBase 'dev-0.3.1'),
    (Join-Path $installBase 'dev-0.4.0'),
    (Join-Path $installBase 'dev-0.4.1')
)
$dllName = 'CodeFirstPinyinIme.dll'
$dictionaryName = 'pinyin_open_source.tsv'
$helperName = 'code_first_pinyin_register.exe'
$noticeFiles = @(
    'third_party\rime-ice\LICENSE',
    'third_party\rime-ice\SOURCE.md',
    'third_party\microsoft-sample-ime\LICENSE',
    'third_party\microsoft-sample-ime\SOURCE.md'
)

function Invoke-UnregisterHelper {
    param([string]$Root)

    $helper = Join-Path $Root $helperName
    if (Test-Path -LiteralPath $helper -PathType Leaf) {
        & $helper unregister
        if ($LASTEXITCODE -ne 0) {
            throw "The TSF unregister helper failed with exit code $LASTEXITCODE."
        }
    }
}

function Remove-InstallRoot {
    param(
        [string]$Root,
        [switch]$AllowLockedDll
    )

    try {
        Remove-Item -LiteralPath $Root -Recurse -Force
    }
    catch {
        if (-not $AllowLockedDll) {
            throw
        }

        # An in-proc TSF DLL remains mapped until every host process exits.
        # Remove all other stale data now and retry the directory on the next refresh.
        Get-ChildItem -LiteralPath $Root -Recurse -File -ErrorAction SilentlyContinue |
            Where-Object { $_.Name -ne $dllName } |
            Remove-Item -Force -ErrorAction SilentlyContinue
        Write-Warning "An obsolete DLL is still loaded by a Windows process and remains temporarily at $Root. Close or restart its host, then run this script again to remove it."
    }
}

function Test-IsElevated {
    $identity = [Security.Principal.WindowsIdentity]::GetCurrent()
    $principal = [Security.Principal.WindowsPrincipal]::new($identity)
    return $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
}

if (-not $WhatIfPreference -and -not (Test-IsElevated)) {
    throw 'TSF registration is machine-wide on this Windows configuration. Re-run PowerShell as Administrator.'
}

if ($Action -eq 'Uninstall') {
    $candidateRoots = @($installRoot) + $priorInstallRoots
    $installedRoots = @($candidateRoots | Where-Object { Test-Path -LiteralPath $_ })
    if ($installedRoots.Count -eq 0) {
        Write-Host 'Code-First Pinyin IME development files are not installed.'
        return
    }
    if ($PSCmdlet.ShouldProcess($installBase, 'Unregister and remove development IME files')) {
        foreach ($root in $installedRoots) {
            Invoke-UnregisterHelper $root
            Remove-InstallRoot $root -AllowLockedDll
        }
        Write-Host 'Code-First Pinyin IME development registration removed from this machine.'
    }
    return
}

$sourceRoot = [System.IO.Path]::GetFullPath($BuildDirectory)
$requiredFiles = @($dllName, $dictionaryName, $helperName)
foreach ($file in $requiredFiles) {
    if (-not (Test-Path -LiteralPath (Join-Path $sourceRoot $file) -PathType Leaf)) {
        throw "Required build output is missing: $(Join-Path $sourceRoot $file). Run the CMake build first."
    }
}
foreach ($file in $noticeFiles) {
    if (-not (Test-Path -LiteralPath (Join-Path $sourceRoot $file) -PathType Leaf)) {
        throw "Required third-party notice is missing: $(Join-Path $sourceRoot $file). Run the CMake build first."
    }
}

if ($PSCmdlet.ShouldProcess($installRoot, 'Install and register development IME for this machine')) {
    # Keep each prior versioned directory intact for rollback.  Only the one
    # machine-wide TSF registration is replaced by the new version below.
    foreach ($priorRoot in $priorInstallRoots) {
        if (Test-Path -LiteralPath $priorRoot) {
            Invoke-UnregisterHelper $priorRoot
        }
    }
    if (Test-Path -LiteralPath $installRoot) {
        Invoke-UnregisterHelper $installRoot
        Remove-InstallRoot $installRoot
    }
    New-Item -ItemType Directory -Path $installRoot -Force | Out-Null
    foreach ($file in $requiredFiles) {
        Copy-Item -LiteralPath (Join-Path $sourceRoot $file) -Destination (Join-Path $installRoot $file) -Force
    }
    foreach ($file in $noticeFiles) {
        $destination = Join-Path $installRoot $file
        New-Item -ItemType Directory -Path (Split-Path -Parent $destination) -Force | Out-Null
        Copy-Item -LiteralPath (Join-Path $sourceRoot $file) -Destination $destination -Force
    }

    $helper = Join-Path $installRoot $helperName
    $dll = Join-Path $installRoot $dllName
    & $helper register $dll
    if ($LASTEXITCODE -ne 0) {
        throw "The TSF registration helper failed with exit code $LASTEXITCODE."
    }
    Write-Host 'Code-First Pinyin IME development registration completed for this machine.'
    Write-Host "Remove it with: $PSCommandPath -Action Uninstall"
}
