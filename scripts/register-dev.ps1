[CmdletBinding(SupportsShouldProcess)]
param(
    [ValidateSet('Install', 'Uninstall')]
    [string]$Action = 'Install',
    [string]$BuildDirectory = (Join-Path $PSScriptRoot '..\build')
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$installRoot = Join-Path $env:ProgramFiles 'CodeFirstPinyinIme\dev'
$dllName = 'CodeFirstPinyinIme.dll'
$dictionaryName = 'pinyin_mvp.tsv'
$helperName = 'code_first_pinyin_register.exe'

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

function Test-IsElevated {
    $identity = [Security.Principal.WindowsIdentity]::GetCurrent()
    $principal = [Security.Principal.WindowsPrincipal]::new($identity)
    return $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
}

if (-not $WhatIfPreference -and -not (Test-IsElevated)) {
    throw 'TSF registration is machine-wide on this Windows configuration. Re-run PowerShell as Administrator.'
}

if ($Action -eq 'Uninstall') {
    if (-not (Test-Path -LiteralPath $installRoot)) {
        Write-Host 'Code-First Pinyin IME development files are not installed.'
        return
    }
    if ($PSCmdlet.ShouldProcess($installRoot, 'Unregister and remove development IME files')) {
        Invoke-UnregisterHelper $installRoot
        Remove-Item -LiteralPath $installRoot -Recurse -Force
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

if ($PSCmdlet.ShouldProcess($installRoot, 'Install and register development IME for this machine')) {
    if (Test-Path -LiteralPath $installRoot) {
        Invoke-UnregisterHelper $installRoot
    }
    New-Item -ItemType Directory -Path $installRoot -Force | Out-Null
    foreach ($file in $requiredFiles) {
        Copy-Item -LiteralPath (Join-Path $sourceRoot $file) -Destination (Join-Path $installRoot $file) -Force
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
