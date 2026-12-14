# Restore the native SDK only. The WebView2 Evergreen Runtime is supplied by Windows.
param([string] $Package)
$ErrorActionPreference = 'Stop'
$version = '1.0.2903.40'
$root = (Resolve-Path "$PSScriptRoot\..\..\External_Lib").Path
if (!$Package) {
    $cache = New-Item -ItemType Directory -Force -Path "$root\build\WebView2"
    $Package = Join-Path $cache.FullName "Microsoft.Web.WebView2.$version.nupkg"
    if (!(Test-Path -LiteralPath $Package)) {
        Invoke-WebRequest -UseBasicParsing -Uri "https://api.nuget.org/v3-flatcontainer/microsoft.web.webview2/$version/microsoft.web.webview2.$version.nupkg" -OutFile $Package
    }
}
if ((Get-FileHash -LiteralPath $Package -Algorithm SHA256).Hash -ne 'EF128016DD1E51C59178C827ED5B8AA3322C57AFA8675D930F8109505542AD74') {
    throw "WebView2 SDK package does not match the pinned release."
}
Add-Type -AssemblyName System.IO.Compression.FileSystem
$archive = [IO.Compression.ZipFile]::OpenRead((Resolve-Path -LiteralPath $Package).Path)
try {
    $entries = @{
        'build/native/include/WebView2.h' = 'include\WebView2.h'
        'build/native/x64/WebView2LoaderStatic.lib' = 'lib\WebView2LoaderStatic.lib'
        'LICENSE.txt' = 'lib\WebView2-LICENSE.txt'
        'NOTICE.txt' = 'lib\WebView2-NOTICE.txt'
    }
    foreach ($entry in $entries.GetEnumerator()) {
        [IO.Compression.ZipFileExtensions]::ExtractToFile($archive.GetEntry($entry.Key), (Join-Path $root $entry.Value), $true)
    }
} finally {
    $archive.Dispose()
}
