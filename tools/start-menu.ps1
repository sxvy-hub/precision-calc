param(
    [ValidateSet('install', 'uninstall')]
    [string]$Action = 'install',
    [switch]$AllUsers
)
$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent $PSScriptRoot
$exe = Join-Path $root 'PrecisionCalc.exe'
$shortcutName = 'Precision Calc.lnk'

if ($AllUsers) {
    $identity = [Security.Principal.WindowsIdentity]::GetCurrent()
    $principal = New-Object Security.Principal.WindowsPrincipal($identity)
    if (-not $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
        Write-Error 'All-users install requires an elevated (Administrator) prompt. Run install-start-menu.bat -AllUsers as administrator, or omit -AllUsers for a per-user shortcut.'
        exit 1
    }
    $programs = [Environment]::GetFolderPath('CommonPrograms')
} else {
    $programs = [Environment]::GetFolderPath('Programs')
}

if ([string]::IsNullOrWhiteSpace($programs)) {
    Write-Error 'Could not resolve the Start Menu Programs folder.'
    exit 1
}

$linkPath = Join-Path $programs $shortcutName

if ($Action -eq 'install') {
    if (-not (Test-Path -LiteralPath $exe -PathType Leaf)) {
        Write-Error "PrecisionCalc.exe was not found next to the tools folder: $exe"
        exit 1
    }
    if (-not (Test-Path -LiteralPath $programs -PathType Container)) {
        New-Item -ItemType Directory -Path $programs -Force | Out-Null
    }

    $shell = New-Object -ComObject WScript.Shell
    $shortcut = $shell.CreateShortcut($linkPath)
    $shortcut.TargetPath = $exe
    $shortcut.WorkingDirectory = $root
    $shortcut.IconLocation = "$exe,0"
    $shortcut.Description = 'Precision Calc - high precision desktop calculator'
    $shortcut.WindowStyle = 1
    $shortcut.Save()

    Write-Output "Installed Start Menu shortcut: $linkPath"
    Write-Output "Target: $exe"
    Write-Output 'Open Start, search for "Precision Calc" (or see All apps). Right-click it to pin to Start or taskbar.'
} else {
    if (Test-Path -LiteralPath $linkPath) {
        Remove-Item -LiteralPath $linkPath -Force
        Write-Output "Removed Start Menu shortcut: $linkPath"
    } else {
        Write-Output "No shortcut to remove: $linkPath"
    }
}
exit 0
