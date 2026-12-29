param([string]$OutputRoot='dist')
$ErrorActionPreference='Stop'
Set-Location (Split-Path $PSScriptRoot)
$dest=Join-Path $OutputRoot 'TaskMeter-0.3.0-x64'
New-Item -ItemType Directory -Path $dest -Force | Out-Null
Copy-Item bin/TaskMeter.exe,bin/TaskMeter.Settings.exe,bin/TaskMeter.Sensors.exe,bin/Microsoft.WindowsAppRuntime.Bootstrap.dll,README.md,THIRD-PARTY.txt $dest
New-Item -ItemType Directory -Path "$dest/docs" -Force | Out-Null
Copy-Item docs/panduan.md,docs/taskbar.png,docs/metrics.png,docs/sensors.png,docs/adaptive-layout.png,docs/quick-view.png "$dest/docs"
Copy-Item .build/COPYING "$dest/PawnIO.Modules-COPYING.txt"
Copy-Item .build/PawnIO.Modules-0.2.12-src.zip $dest
Copy-Item .build/microsoft.windowsappsdk/license.txt "$dest/WindowsAppSDK-license.txt"
Copy-Item .build/microsoft.windowsappsdk/NOTICE.txt "$dest/WindowsAppSDK-NOTICE.txt"
Copy-Item .build/microsoft.windows.cppwinrt/LICENSE "$dest/CppWinRT-LICENSE.txt"
Compress-Archive -Path "$dest/*" -DestinationPath "$dest.zip" -Force
$hash=(Get-FileHash -Algorithm SHA256 "$dest.zip").Hash.ToLowerInvariant()
"$hash  $(Split-Path "$dest.zip" -Leaf)" | Set-Content -LiteralPath "$dest.zip.sha256" -Encoding ascii
Get-Content "$dest.zip.sha256"
