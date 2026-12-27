$ErrorActionPreference = 'Stop'
$folder = [Environment]::GetFolderPath('Startup')
$link = (New-Object -ComObject WScript.Shell).CreateShortcut((Join-Path $folder 'Uno Flight Stick.lnk'))
$link.TargetPath = Join-Path $PSScriptRoot 'FlightBridge.exe'
$link.WorkingDirectory = $PSScriptRoot
$link.WindowStyle = 7
$link.Save()
Write-Host 'Bridge will start minimized at sign-in. Remove Uno Flight Stick from shell:startup to disable.'
