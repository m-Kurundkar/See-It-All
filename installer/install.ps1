param(
    [string]$SourceDir = "$PSScriptRoot\..\build\dist",
    [string]$InstallDir = "$env:LOCALAPPDATA\Programs\See-It-All",
    [switch]$DesktopShortcut
)

$ErrorActionPreference = "Stop"

$resolvedSource = (Resolve-Path $SourceDir).Path
if (-not (Test-Path (Join-Path $resolvedSource "bin\SeeItAllApp.exe"))) {
    throw "SeeItAllApp.exe not found in '$resolvedSource\bin'. Run 'cmake --install' first."
}

Write-Host "Installing See-It-All to '$InstallDir'..."
if (Test-Path $InstallDir) {
    Remove-Item -Path $InstallDir -Recurse -Force
}
New-Item -ItemType Directory -Path $InstallDir -Force | Out-Null
Copy-Item -Path "$resolvedSource\*" -Destination $InstallDir -Recurse -Force

# Copy uninstaller into install directory
Copy-Item -Path "$PSScriptRoot\uninstall.ps1" -Destination "$InstallDir\uninstall.ps1" -Force
$uninstallCmd = "@echo off`r`npowershell -NoProfile -ExecutionPolicy Bypass -File `"%~dp0uninstall.ps1`"`r`n"
Set-Content -Path "$InstallDir\Uninstall.cmd" -Value $uninstallCmd -Encoding ASCII

$exePath = Join-Path $InstallDir "bin\SeeItAllApp.exe"
$ws = New-Object -ComObject WScript.Shell

# Start Menu shortcut
$startMenuDir = "$env:APPDATA\Microsoft\Windows\Start Menu\Programs"
$startShortcut = $ws.CreateShortcut((Join-Path $startMenuDir "See-It-All.lnk"))
$startShortcut.TargetPath = $exePath
$startShortcut.WorkingDirectory = Split-Path $exePath
$startShortcut.IconLocation = "$exePath,0"
$startShortcut.Description = "See-It-All: Process and Disk Resource Analyzer"
$startShortcut.Save()

# Optional Desktop shortcut
if ($DesktopShortcut) {
    $desktopDir = [Environment]::GetFolderPath("Desktop")
    $deskShortcut = $ws.CreateShortcut((Join-Path $desktopDir "See-It-All.lnk"))
    $deskShortcut.TargetPath = $exePath
    $deskShortcut.WorkingDirectory = Split-Path $exePath
    $deskShortcut.IconLocation = "$exePath,0"
    $deskShortcut.Description = "See-It-All: Process and Disk Resource Analyzer"
    $deskShortcut.Save()
}

# Register in Windows Settings -> Apps -> Installed apps (HKCU, no admin required)
$regPath = "HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\See-It-All"
New-Item -Path $regPath -Force | Out-Null
Set-ItemProperty -Path $regPath -Name "DisplayName" -Value "See-It-All: Process and Disk Resource Analyzer"
Set-ItemProperty -Path $regPath -Name "DisplayVersion" -Value "1.0.0"
Set-ItemProperty -Path $regPath -Name "Publisher" -Value "See-It-All"
Set-ItemProperty -Path $regPath -Name "DisplayIcon" -Value "$exePath,0"
Set-ItemProperty -Path $regPath -Name "InstallLocation" -Value $InstallDir
Set-ItemProperty -Path $regPath -Name "UninstallString" -Value "powershell.exe -NoProfile -ExecutionPolicy Bypass -File `"$InstallDir\uninstall.ps1`""
Set-ItemProperty -Path $regPath -Name "NoModify" -Value 1 -Type DWord
Set-ItemProperty -Path $regPath -Name "NoRepair" -Value 1 -Type DWord

ie4uinit.exe -show
Write-Host "See-It-All installed successfully! You can launch it from the Start Menu or uninstall it from Windows Settings -> Apps."
