# Build NVIDIA's x64 static solver once for both renderer projects.
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path "$PSScriptRoot\..\..\External_Lib").Path
$source = Join-Path $root 'src\NvCloth'
$build = Join-Path $root 'build\NvCloth'
$revision = '6e86b1838ae185c527744d475d34777ff69c1b8a'
if (!(Test-Path -LiteralPath $source)) {
    git clone --filter=blob:none --no-checkout https://github.com/NVIDIAGameWorks/NvCloth.git $source
    if ($LASTEXITCODE) { throw 'Could not fetch NvCloth.' }
    git -C $source sparse-checkout set NvCloth/include NvCloth/src PxShared/include PxShared/src
    if ($LASTEXITCODE) { throw 'Could not select NvCloth solver sources.' }
    git -C $source checkout --detach $revision
    if ($LASTEXITCODE) { throw 'Could not check out NvCloth 1.1.6.' }
}
if ((git -C $source rev-parse HEAD) -ne $revision) {
    throw "Existing NvCloth source differs from $revision. No checkout was changed."
}
cmake -S "$PSScriptRoot\nvcloth" -B $build -G 'Visual Studio 17 2022' -A x64 "-DNVCLOTH_SOURCE=$source"
if ($LASTEXITCODE) { throw 'Could not configure NvCloth.' }
cmake --build $build --config Release --target NvCloth_x64
if ($LASTEXITCODE) { throw 'Could not compile NvCloth.' }
cmake --install $build --config Release --prefix $root
if ($LASTEXITCODE) { throw 'Could not install NvCloth.' }
