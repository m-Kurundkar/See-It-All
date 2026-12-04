param(
    [string]$InstallDir = "$env:LOCALAPPDATA\Programs\See-It-All"
)

$ErrorActionPreference = "SilentlyContinue"

Write-Host "Uninstalling See-It-All..."

# Stop running app if open
Get-Process -Name "SeeItAllApp" -ErrorAction SilentlyContinue | Stop-Process -Force
Start-Sleep -Milliseconds 300

# Remove shortcuts
$startShortcut = "$env:APPDATA\Microsoft\Windows\Start Menu\Programs\See-It-All.lnk"
if (Test-Path $startShortcut) { Remove-Item $startShortcut -Force }

$desktopShortcut = Join-Path ([Environment]::GetFolderPath("Desktop")) "See-It-All.lnk"
if (Test-Path $desktopShortcut) { Remove-Item $desktopShortcut -Force }

# Remove Add/Remove Programs registry entry
$regPath = "HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\See-It-All"
if (Test-Path $regPath) { Remove-Item $regPath -Recurse -Force }

# Schedule self-deletion of InstallDir if running from inside InstallDir
if (Test-Path $InstallDir) {
    $cmd = "timeout /t 1 /nobreak >nul & rmdir /s /q `"$InstallDir`""
    Start-Process -FilePath "cmd.exe" -ArgumentList "/c $cmd" -WindowStyle Hidden
}

Write-Host "See-It-All has been uninstalled."
