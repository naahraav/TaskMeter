$ErrorActionPreference='Stop'
$work=Join-Path (Split-Path $PSScriptRoot) '.build'
$version='0.2.12'
function Get-TaskMeterAsset([string]$url,[string]$file,[string]$hash){
    if (!(Test-Path -LiteralPath $file)){
        curl.exe -fsSL --retry 3 $url -o "$file.tmp"
        if($LASTEXITCODE -or (Get-FileHash "$file.tmp").Hash -ne $hash){throw "Failed to verify $file"}
        Move-Item -LiteralPath "$file.tmp" -Destination $file
    }
    if ((Get-FileHash $file).Hash -ne $hash){throw "Unexpected SHA-256 for $file"}
}
$zipPath="$work\pawnio-$version.zip"
Get-TaskMeterAsset "https://github.com/namazso/PawnIO.Modules/releases/download/$version/release_0_2_12.zip" $zipPath '09698897ce19b92f1043a2e322cfcf0b1fe823e0b576971b178a65244fb0af9d'
Get-TaskMeterAsset "https://codeload.github.com/namazso/PawnIO.Modules/zip/refs/tags/$version" "$work\PawnIO.Modules-$version-src.zip" '7ef5858098c1ff117319037401662182c3cc16d17cac900ede5370ed62fb64c6'
$archive=[IO.Compression.ZipFile]::OpenRead($zipPath)
try {
    foreach ($name in 'IntelMSR.bin','COPYING'){
        [IO.Compression.ZipFileExtensions]::ExtractToFile($archive.GetEntry($name),"$work\$name",$true)
    }
} finally { $archive.Dispose() }
