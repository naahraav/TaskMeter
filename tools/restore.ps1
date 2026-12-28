$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.IO.Compression.FileSystem
$dest = Join-Path (Split-Path $PSScriptRoot) '.build'
New-Item -ItemType Directory -Force $dest | Out-Null
$packages = [ordered]@{
 'microsoft.windows.cppwinrt' = '2.0.250303.1'
 'microsoft.windowsappsdk' = '1.7.260224002'
 'microsoft.windows.sdk.cpp' = '10.0.26100.9457'
 'microsoft.windows.sdk.cpp.x64' = '10.0.26100.9457'
 'nlohmann.json' = '3.12.0'
}
if (!(Test-Path "$HOME\.nuget\packages\microsoft.web.webview2\1.0.2903.40\lib\Microsoft.Web.WebView2.Core.winmd")) {$packages["microsoft.web.webview2"]="1.0.2903.40"}
foreach ($id in $packages.Keys) {
 $v = $packages[$id]
 $folder = Join-Path $dest $id
 $done = Join-Path $folder ".$v.done"
 if (Test-Path $done) {continue}
 $file = Join-Path $dest "$id.$v.nupkg"
 Write-Host "Restoring $id $v"
 if (!(Test-Path $file)){
    curl.exe -fsSL --retry 3 "https://api.nuget.org/v3-flatcontainer/$id/$v/$id.$v.nupkg" -o "$file.tmp"
    if ($LASTEXITCODE) {throw "Download failed for $id"}
    Move-Item -LiteralPath "$file.tmp" -Destination $file
 }
 [IO.Compression.ZipFile]::ExtractToDirectory($file, $folder, $true)
 New-Item -ItemType File -Path $done | Out-Null
}
