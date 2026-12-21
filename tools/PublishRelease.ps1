# Run after both Release projects have finished deploying to build\staged\bin.
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$build = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\build'))
$stage = Join-Path $build 'staged\bin'
$live = Join-Path $build 'current\bin'
$backup = Join-Path $build 'staged\previous-bin'
$signer = Join-Path $PSScriptRoot 'ReleaseSignature.ps1'
$launchers = 'Render-Engine.exe', 'Render-Engine-DX12.exe'

function Assert-ReleaseTree([string] $path) {
    $resolved = (Resolve-Path -LiteralPath $path).ProviderPath
    if ($resolved -ne $path -or !$resolved.StartsWith("$build\", [StringComparison]::OrdinalIgnoreCase)) {
        throw "Unexpected release path $resolved"
    }
    $dir = Get-Item -LiteralPath $resolved -Force
    foreach ($entry in $dir, $dir.Parent, $dir.Parent.Parent) {
        if ($entry.Attributes -band [IO.FileAttributes]::ReparsePoint) {
            throw "Linked release directory $entry"
        }
    }
    if (Get-ChildItem -LiteralPath $resolved -Force -Recurse -Attributes ReparsePoint | Select-Object -First 1) {
        throw "Linked files or directories in $resolved"
    }
}

Assert-ReleaseTree $stage
if (Test-Path -LiteralPath $backup) { throw "Previous publication left a backup at $backup. Check it before continuing." }
$hadLive = Test-Path -LiteralPath $live
if ($hadLive) {
    Assert-ReleaseTree $live
    foreach ($name in $launchers) {
        $path = Join-Path $live $name
        if (Test-Path -LiteralPath $path) {
            # A running launcher must remain in place.
            [IO.File]::Open($path, 'Open', 'ReadWrite', 'None').Dispose()
        }
    }
} elseif (Test-Path -LiteralPath "$build\current") {
    if ((Get-Item -LiteralPath "$build\current" -Force).Attributes -band [IO.FileAttributes]::ReparsePoint) {
        throw 'The current build directory cannot be a link.'
    }
}

$versions = foreach ($name in $launchers) {
    $version = (Get-Item -LiteralPath (Join-Path $stage $name)).VersionInfo.ProductVersion
    if (!$version) { throw "Missing release version on $name" }
    $version
}
if ($versions[0] -ne $versions[1]) { throw 'The staged launchers have different versions.' }

# Sign and verify before touching the installed pair.
& $signer -Action Sign -BinDir $stage
if ($hadLive) {
    # Retain additional redistributables, credits and local files from the installation.
    foreach ($file in Get-ChildItem -LiteralPath $live -Recurse -Force -File) {
        $dest = Join-Path $stage $file.FullName.Substring($live.Length + 1)
        if (![IO.File]::Exists($dest)) {
            [IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($dest)) | Out-Null
            [IO.File]::Copy($file.FullName, $dest)
        }
    }
    [IO.Directory]::Move($live, $backup)
} else {
    [IO.Directory]::CreateDirectory("$build\current") | Out-Null
}

$installed = $false
try {
    [IO.Directory]::Move($stage, $live)
    $installed = $true
    & $signer -Action Verify -BinDir $live
    foreach ($name in $launchers) {
        $reported = & (Join-Path $live $name) --version
        if ($LASTEXITCODE -ne 0 -or $reported -ne "Render-Engine $($versions[0])") {
            throw "Launcher check failed for $name"
        }
    }
} catch {
    if ($installed) { [IO.Directory]::Move($live, $stage) }
    if ($hadLive) { [IO.Directory]::Move($backup, $live) }
    throw
}

if ($hadLive) {
    Assert-ReleaseTree $backup
    Remove-Item -LiteralPath $backup -Recurse -Force
}
Write-Output "Published signed Render-Engine $($versions[0]) to $live."
