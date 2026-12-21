# Run this script from a trusted source checkout, even when verifying an extracted ZIP.
param(
    [ValidateSet('Init', 'Sign', 'Verify')]
    [string] $Action = 'Verify',
    [string] $BinDir = "$PSScriptRoot\..\build\current\bin"
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Security

# Keep signing material out of the checkout, including synced working folders.
$privateDir = Join-Path ([Environment]::GetFolderPath('LocalApplicationData')) 'Render-Engine\Signing'
$privatePath = Join-Path $privateDir 'release-key.dpapi'
# Packaged tools can report an app-specific LocalAppData. For signing only,
# allow the existing owner key in the same Windows profile. Never copy it.
if ($Action -eq 'Sign' -and ![IO.File]::Exists($privatePath)) {
    $profileKey = Join-Path ([Environment]::GetFolderPath('UserProfile')) 'AppData\Local\Render-Engine\Signing\release-key.dpapi'
    if ([IO.File]::Exists($profileKey)) { $privatePath = $profileKey }
}
$publicPath = Join-Path $PSScriptRoot 'ReleasePublicKey.xml'
$scope = [Security.Cryptography.DataProtectionScope]::CurrentUser
$sha256 = [Security.Cryptography.HashAlgorithmName]::SHA256
$padding = [Security.Cryptography.RSASignaturePadding]::Pkcs1

function New-ReleaseRsa {
    # PROV_RSA_AES supports SHA-256. Never persist a second copy in a CSP container.
    $options = [Security.Cryptography.CspParameters]::new(24)
    $options.Flags = [Security.Cryptography.CspProviderFlags]::CreateEphemeralKey
    return [Security.Cryptography.RSACryptoServiceProvider]::new(3072, $options)
}

function Initialize-ReleaseKey {
    if ((Test-Path -LiteralPath $privatePath) -or (Test-Path -LiteralPath $publicPath)) {
        throw 'A release key already exists. Initialization never replaces either key file.'
    }
    $folder = [IO.Directory]::CreateDirectory($privateDir)
    if ($folder.Attributes -band [IO.FileAttributes]::ReparsePoint) {
        throw 'The private key directory cannot be a reparse point.'
    }
    $rsa = New-ReleaseRsa
    try {
        $secret = $rsa.ExportCspBlob($true)
        try {
            $encrypted = [Security.Cryptography.ProtectedData]::Protect($secret, $null, $scope)
        } finally {
            [Array]::Clear($secret, 0, $secret.Length)
        }
        $xml = [Text.Encoding]::UTF8.GetBytes($rsa.ToXmlString($false))
        # Reserve both paths exclusively before writing either key.
        $private = [IO.File]::Open($privatePath, [IO.FileMode]::CreateNew)
        try {
            $public = [IO.File]::Open($publicPath, [IO.FileMode]::CreateNew)
            try {
                $private.Write($encrypted, 0, $encrypted.Length)
                $public.Write($xml, 0, $xml.Length)
            } finally {
                $public.Dispose()
            }
        } finally {
            $private.Dispose()
        }
    } finally {
        $rsa.Dispose()
    }
    Write-Output 'Initialized the current Windows user signing key. Commit only tools/ReleasePublicKey.xml.'
}

function Write-ReleaseSignature([byte[]] $manifest, [string] $path, [string] $expectedPublicKey) {
    if (![IO.File]::Exists($privatePath)) {
        throw 'Signing requires the release owner key in %LOCALAPPDATA%\Render-Engine\Signing\release-key.dpapi.'
    }
    $rsa = New-ReleaseRsa
    try {
        $secret = [Security.Cryptography.ProtectedData]::Unprotect([IO.File]::ReadAllBytes($privatePath), $null, $scope)
        try {
            $rsa.ImportCspBlob($secret)
        } finally {
            [Array]::Clear($secret, 0, $secret.Length)
        }
        if ($rsa.PublicOnly -or $rsa.ToXmlString($false) -cne $expectedPublicKey) {
            throw 'The private key does not match tools/ReleasePublicKey.xml.'
        }
        $signature = $rsa.SignData($manifest, $sha256, $padding)
        if ([IO.File]::Exists($path) -and ([IO.File]::GetAttributes($path) -band [IO.FileAttributes]::ReparsePoint)) {
            throw 'The signature cannot be a reparse point.'
        }
        [IO.File]::WriteAllBytes($path, $signature)
    } finally {
        $rsa.Dispose()
    }
}

if ($Action -eq 'Init') {
    Initialize-ReleaseKey
    return
}

if (![IO.File]::Exists($publicPath)) {
    throw 'Missing tools/ReleasePublicKey.xml in the trusted source checkout.'
}
$bin = (Resolve-Path -LiteralPath $BinDir).ProviderPath
$signaturePath = Join-Path $bin 'Render-Engine.release.sig'
# Both actions reconstruct the same UTF-8, LF-terminated manifest. No filenames
# or expected hashes are taken from the signature or an untrusted package.
$lines = @('Render-Engine Windows x64 release v1')
foreach ($launcher in 'Render-Engine.exe', 'Render-Engine-DX12.exe') {
    $hash = (Get-FileHash -Algorithm SHA256 -LiteralPath (Join-Path $bin $launcher)).Hash
    $lines += "$hash *$launcher"
}
$manifest = [Text.Encoding]::UTF8.GetBytes(($lines -join "`n") + "`n")
$verifier = New-ReleaseRsa
try {
    $verifier.FromXmlString([IO.File]::ReadAllText($publicPath))
    if (!$verifier.PublicOnly -or $verifier.KeySize -ne 3072) {
        throw 'Expected a 3072-bit RSA public key in tools/ReleasePublicKey.xml.'
    }
    if ($Action -eq 'Sign') {
        Write-ReleaseSignature $manifest $signaturePath ($verifier.ToXmlString($false))
    }
    if (![IO.File]::Exists($signaturePath) -or ([IO.FileInfo]::new($signaturePath)).Length -ne 384) {
        throw 'Missing or invalid Render-Engine.release.sig.'
    }
    if (!$verifier.VerifyData($manifest, [IO.File]::ReadAllBytes($signaturePath), $sha256, $padding)) {
        throw 'Release verification failed. The launcher pair does not match the signature.'
    }
    Write-Output "Verified the OpenGL and DX12 launchers in $bin."
} finally {
    $verifier.Dispose()
}
