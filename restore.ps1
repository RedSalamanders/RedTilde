<#
.SYNOPSIS
Restores the exact RedTilde and DxUi dependencies.
.PARAMETER Platform
x64 or ARM64 target architecture.
.PARAMETER Configuration
Selects Debug, Release, or ASan Debug dependencies. Defaults to Debug.
.EXAMPLE
./restore.ps1 -Platform ARM64 -Configuration 'ASan Debug'
#>
#Requires -Version 7.0
[CmdletBinding()]
param(
    [ValidateSet('x64','ARM64')][string]$Platform='x64',
    [ValidateSet('Debug','Release','ASan Debug')][string]$Configuration='Debug'
)

Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
$binarySources=$env:VCPKG_BINARY_SOURCES
try {
    $env:VCPKG_BINARY_SOURCES='clear'
    & (Join-Path $PSScriptRoot 'restore-dxui.ps1') -Platform $Platform
    & (Join-Path $PSScriptRoot 'vcpkg-install.ps1') -Platform $Platform -Asan:($Configuration -eq 'ASan Debug')
} finally {
    $env:VCPKG_BINARY_SOURCES=$binarySources
}
