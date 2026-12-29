# Run with PowerShell 7, x64.
param([ValidateSet('all','monitor','settings','sensors','test','env')][string]$Target='all',
      [string]$OutputDir='bin')
$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
& .\tools\restore.ps1
$work = "$PSScriptRoot\.build"
$vc = Get-ChildItem "$work\Contents\VC\Tools\MSVC" -Directory -ErrorAction SilentlyContinue | Sort-Object Name -Descending | Select-Object -First 1
if (!$vc) {
    $vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (!$vs) {throw 'Install the VS 2022 C++ x64 tools first.'}
    $vc = Get-ChildItem "$vs\VC\Tools\MSVC" -Directory | Sort-Object Name -Descending | Select-Object -First 1
}
$sdk="$work\microsoft.windows.sdk.cpp\c"
$libs="$work\microsoft.windows.sdk.cpp.x64\c"
$app="$work\microsoft.windowsappsdk"
$inc="$sdk\Include\10.0.26100.0"
$env:PATH="$vc\bin\Hostx64\x64;$sdk\bin\10.0.26100.0\x64;$env:PATH"
$env:INCLUDE="$vc\include;$inc\um;$inc\shared;$inc\winrt;$inc\ucrt;.build\Generated;$app\include;.build\nlohmann.json\build\native\include"
$env:LIB="$vc\lib\x64;$libs\um\x64;$libs\ucrt\x64;$app\lib\win10-x64"
New-Item -Type Directory -Force $OutputDir | Out-Null
if (!(Test-Path "$work\Generated\.ready")) {
    $web = "$HOME\.nuget\packages\microsoft.web.webview2\1.0.2903.40\lib\Microsoft.Web.WebView2.Core.winmd"
    if (!(Test-Path $web)) {$web = "$work\microsoft.web.webview2\lib\Microsoft.Web.WebView2.Core.winmd"}
    & "$work\microsoft.windows.cppwinrt\bin\cppwinrt.exe" -input "$sdk\UnionMetadata\10.0.26100.0\Windows.winmd" -input "$app\lib\uap10.0" -input "$app\lib\uap10.0.17763" -input $web -output "$work\Generated"
    if ($LASTEXITCODE) { throw 'Header generation failed' }
    New-Item -Type File "$work\Generated\.ready" | Out-Null
}
rc.exe /nologo /fo .build\TaskMeter.res src\TaskMeter.rc
if ($LASTEXITCODE) {throw 'Resource build failed'}
$flags = @('/nologo','/std:c++20','/utf-8','/EHsc','/O2','/MT','/W3','/bigobj','/permissive-','/DNOMINMAX','/DUNICODE','/D_UNICODE','/D_WIN32_WINNT=0x0A00','/DWIN32_LEAN_AND_MEAN','/Fo.build\')
$link = @('.build\TaskMeter.res','/link','/MANIFEST:EMBED','/MANIFESTINPUT:src\app.manifest','/OPT:REF','/OPT:ICF','kernel32.lib','user32.lib','ole32.lib','shell32.lib','advapi32.lib','dwmapi.lib','gdi32.lib','shlwapi.lib','uuid.lib','windowsapp.lib')
if ($Target -in 'all','sensors','monitor') {
    & .\tools\thermal-assets.ps1
    rc.exe /nologo /fo .build\Sensors.res src\Sensors.rc
    if ($LASTEXITCODE) {throw 'Sensor resource build failed'}
    cl.exe @flags src\sensors.cpp "/Fe:$OutputDir\TaskMeter.Sensors.exe" .build\Sensors.res /link /SUBSYSTEM:WINDOWS /OPT:REF /OPT:ICF /MANIFEST:EMBED /MANIFESTINPUT:src\app.manifest /MANIFESTUAC:"level='requireAdministrator' uiAccess='false'" kernel32.lib user32.lib ole32.lib shell32.lib advapi32.lib wbemuuid.lib oleaut32.lib uuid.lib
    if ($LASTEXITCODE) {throw 'Sensor helper build failed'}
    if ($Target -eq 'sensors') {return}
}
if (!(Test-Path .build/config.obj) -or (Get-Item .build/config.obj).LastWriteTime -lt (Get-ChildItem build.ps1,src/config.cpp,src/model.h,src/thermal.h | Sort-Object LastWriteTime -Descending)[0].LastWriteTime) {
    cl.exe @flags /c src\config.cpp
    if ($LASTEXITCODE) {throw 'Config build failed'}
}
$link = @('.build\config.obj') + $link
if ($Target -in 'all','monitor') {
    cl.exe @flags src\monitor.cpp src\hardware.cpp "/Fe:$OutputDir\TaskMeter.exe" @link /SUBSYSTEM:WINDOWS iphlpapi.lib pdh.lib d2d1.lib dwrite.lib wbemuuid.lib oleaut32.lib
    if ($LASTEXITCODE) {throw 'Monitor build failed'}
}
if ($Target -in 'all','settings') {
    Copy-Item "$app\runtimes\win-x64\native\Microsoft.WindowsAppRuntime.Bootstrap.dll" $OutputDir
    cl.exe @flags src\settings.cpp "/Fe:$OutputDir\TaskMeter.Settings.exe" @link /SUBSYSTEM:WINDOWS Microsoft.WindowsAppRuntime.Bootstrap.lib windowscodecs.lib
    if ($LASTEXITCODE) {throw 'WinUI build failed'}
}
if ($Target -in 'all','test') {
    cl.exe @flags tests\tests.cpp /Fe:.build\tests.exe @link /SUBSYSTEM:CONSOLE d2d1.lib dwrite.lib
    if ($LASTEXITCODE) {throw 'Test compilation failed'}
    & .\.build\tests.exe
    if ($LASTEXITCODE) {throw 'Tests failed'}
}
