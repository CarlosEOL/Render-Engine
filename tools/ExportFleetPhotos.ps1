using namespace System.IO
using namespace System.Windows
using namespace System.Windows.Media
using namespace System.Windows.Media.Imaging

# From the repository root, in CMD, with a staged DX12 build:
# if not exist build\staged\checks\catalogue-dxr mkdir build\staged\checks\catalogue-dxr
# build\staged\bin\Render-Engine-DX12.exe --catalogue-check build\staged\checks\catalogue-dxr > build\staged\checks\catalogue-dxr\verify.log 2>&1
# powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools\ExportFleetPhotos.ps1
# Use -Check to validate the capture set without writing any images.
param([switch]$Check)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName PresentationCore
Add-Type -AssemblyName WindowsBase

$root = Split-Path -Parent $PSScriptRoot
$captures = Join-Path $root 'build\staged\checks\catalogue-dxr'
$assets = Join-Path $root 'assets\fleet\catalogue'
$photos = Import-Csv -LiteralPath (Join-Path $PSScriptRoot 'FleetPhotos.csv')
$log = Get-Content -LiteralPath (Join-Path $captures 'verify.log')
if (!($log -match '^Catalogue DXR checks PASSED\b') -or
    !($log -match '^DX12 scene validation errors=0$') -or
    ($log -match '^DX12 scene validation errors=[1-9]|^Catalogue DXR checks FAILED')) {
    throw 'Require a successful --catalogue-check run with zero DX12 validation errors.'
}

# Use the renderer's binary PPM format. The framing coordinates in FleetPhotos.csv
# are authored at 1980 x 1080. Crop at twice that resolution without resampling.
$header = "P6`n3960 2160`n255`n"
$bytes = 3960 * 2160 * 3
$frames = @{}
foreach ($row in $photos) {
    $name = $row.capture
    $label = $row.photo
    if ($name -cnotmatch '^[a-z0-9-]+$' -or $label -cnotmatch '^[a-z0-9-]+-(exterior|interior(-([2-9]|1[0-6]))?)$' -or
        $frames.ContainsKey($label)) { throw "Invalid capture or duplicate photo $name -> $label" }
    if (@($log -cmatch "^DXR photo $name solid draw ranges=[1-9][0-9]*$").Count -ne 1) {
        throw "Missing or ambiguous ray tracing evidence for $name"
    }
    $stream = [File]::OpenRead((Join-Path $captures "$name.ppm"))
    try {
        $prefix = [byte[]]::new($header.Length)
        if ($stream.Length -ne ($header.Length + $bytes) -or
            $stream.Read($prefix,0,$prefix.Length) -ne $prefix.Length -or
            [Text.Encoding]::ASCII.GetString($prefix) -cne $header) {
            throw "Expected a complete 3960 x 2160 RGB capture for $name"
        }
    } finally { $stream.Dispose() }

    $x, $y, $w, $h = [int]$row.left, [int]$row.top, [int]$row.width, [int]$row.height
    if (!$x -and !$y -and !$w -and !$h) { $x, $y, $w, $h = 30, 0, 1920, 1080 }
    if ($x -lt 0 -or $y -lt 0 -or $w -lt 960 -or $w*9 -ne $h*16 -or
        $x+$w -gt 1980 -or $y+$h -gt 1080) { throw "Invalid 16:9 framing for $name" }
    $frames[$label] = [Int32Rect]::new(2*$x, 2*$y, 2*$w, 2*$h)
}
$pages = Import-Csv -LiteralPath (Join-Path $assets 'pages.tsv') -Delimiter "`t" -Encoding UTF8
if (!$pages) { throw 'The ship catalogue has no pages.' }
foreach ($page in $pages) {
    foreach ($file in $page.exterior, $page.interior) {
        if (!$frames.ContainsKey([Path]::GetFileNameWithoutExtension($file))) { throw "Missing framing for $file" }
    }
    # The reader also discovers numbered interior views on disk. Do not leave
    # one of these at an older render quality if its framing row was dropped.
    foreach ($extra in (Get-ChildItem -LiteralPath $assets -Filter "$($page.id)-interior-*.jpg")) {
        if (!$frames.ContainsKey($extra.BaseName)) { throw "Missing framing for $($extra.Name)" }
    }
}
Write-Output "Verified $($frames.Count) full-resolution DXR catalogue captures."
if ($Check) { return }

function Write-CataloguePhoto([string]$source, [Int32Rect]$crop, [string]$target) {
    $reader = [BinaryReader]::new([File]::OpenRead($source))
    try {
        $reader.BaseStream.Position = $header.Length
        $pixels = $reader.ReadBytes($bytes)
    } finally { $reader.Dispose() }
    $image = [BitmapSource]::Create(3960,2160,96,96,[PixelFormats]::Rgb24,$null,$pixels,3960*3)
    $encoder = [JpegBitmapEncoder]::new()
    $encoder.QualityLevel = 100
    $encoder.Frames.Add([BitmapFrame]::Create([CroppedBitmap]::new($image,$crop)))
    $output = [File]::Create($target)
    try { $encoder.Save($output) } finally { $output.Dispose() }
}

# Encode the complete set before replacing any book assets.
$encoded = [Directory]::CreateDirectory((Join-Path $captures 'jpeg')).FullName
foreach ($row in $photos) {
    $inputFile = Join-Path $captures "$($row.capture).ppm"
    Write-CataloguePhoto $inputFile $frames[$row.photo] (Join-Path $encoded "$($row.photo).jpg")
}
foreach ($row in $photos) {
    $file = "$($row.photo).jpg"
    $fresh = Join-Path $encoded $file
    $existing = Join-Path $assets $file
    if (!(Test-Path -LiteralPath $existing) -or
        (Get-FileHash -LiteralPath $fresh).Hash -ne (Get-FileHash -LiteralPath $existing).Hash) {
        Copy-Item -LiteralPath $fresh -Destination $existing
    }
}
Write-Output "Exported $($frames.Count) catalogue photos at native crop resolution."
