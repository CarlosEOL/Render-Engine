param(
    [Parameter(Mandatory=$true)][string]$OutputFile,
    [string]$Repository
)

$ErrorActionPreference = 'Stop'
if (!$Repository) { $Repository = Join-Path $PSScriptRoot '..' }
$baseline = 'f1633013250d33b9d73ceee269020ff4df8ed2e8'
$pushRef = 'refs/remotes/origin/main'
$tagPrefix = 'refs/tags/render-engine-beta/push-'
$git = Get-Command git -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
$minor = 0
$patch = 0

function Read-Git([string[]]$GitArguments) {
    $lines = & $git.Source -C $Repository @GitArguments 2>$null
    if ($LASTEXITCODE -eq 0) { $lines }
}

function Test-Ancestor([string]$Ancestor, [string]$Tip) {
    & $git.Source -C $Repository merge-base --is-ancestor $Ancestor $Tip 2>$null
    return $LASTEXITCODE -eq 0
}

if ($git -and (Read-Git @('rev-parse','--verify','HEAD')) -and (Test-Ancestor $baseline HEAD)) {
    # Follow the beta line through the consolidation merge. The previous
    # main branch also contains older, pre-beta commits with build output.
    $patch = [int](Read-Git @('rev-list','--first-parent','--count',"$baseline..HEAD"))
    $anchor = $baseline
    $tags = Read-Git @('for-each-ref','--merged=HEAD','--sort=-version:refname',
        '--format=%(refname)%09%(objectname)',"$tagPrefix*")
    foreach ($tag in $tags) {
        $name,$object = $tag -split "`t",2
        if ($name -match '/push-([0-9]+)$') {
            $minor = [int]$Matches[1]
            $anchor = $object
            break
        }
    }

    if ((Read-Git @('symbolic-ref','--short','-q','HEAD')) -eq 'main') {
        # Git records an "update by push" only after the remote accepts the
        # branch update. Pending local pushes bridge the time until the
        # matching GitHub tag has been fetched.
        $pending = [Collections.Generic.List[string]]::new()
        $foundAnchor = $false
        foreach ($line in (Read-Git @('reflog','show','--format=%H%x09%gs',$pushRef))) {
            $object,$reason = $line -split "`t",2
            if ($object -eq $anchor) {
                $foundAnchor = $true
                break
            }
            if ($reason -eq 'update by push') { $pending.Add($object) }
        }
        if ($foundAnchor) {
            $minor += $pending.Count
        } else {
            # A clone can have the tag without its older local reflog entry.
            foreach ($object in $pending) {
                if ((Test-Ancestor $anchor $object) -and (Test-Ancestor $object HEAD)) { ++$minor }
            }
        }
    }
}

$version = "1.$minor.$patch"
$content = @"
#pragma once
#define RENDER_ENGINE_VERSION "$version Beta"
#define RENDER_ENGINE_VERSION_NUMBERS 1,$minor,$patch,0
#define RENDER_ENGINE_FILE_VERSION "$version.0"
"@ + [Environment]::NewLine
$OutputFile = [IO.Path]::GetFullPath($OutputFile)
[IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($OutputFile)) | Out-Null
if (!(Test-Path -LiteralPath $OutputFile) -or [IO.File]::ReadAllText($OutputFile) -ne $content) {
    [IO.File]::WriteAllText($OutputFile,$content)
}
