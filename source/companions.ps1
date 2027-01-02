#requires -Version 7.2
using namespace System.Security.Cryptography
# Local build only. Never writes a package into the installer or public site.
# The signing account signs model digests. It does not export its private key.
param([string]$Output, [string]$Revisions)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
if (!$Output) {$Output=Join-Path $root 'build/CompanionStore'}
if (!$Revisions) {$Revisions=Join-Path $PSScriptRoot 'companion-revisions.json'}
$versions=Get-Content -LiteralPath $Revisions -Raw | ConvertFrom-Json -AsHashtable
$null=New-Item -Path $Output -ItemType Directory -Force
$provider=[CngProvider]::MicrosoftSoftwareKeyStorageProvider
$key=[CngKey]::Open('PokeTrail.Update.Publisher.v1',$provider)
$rsa=[RSACng]::new($key)
$index=[IO.MemoryStream]::new()
try {
 $pub=[Convert]::ToHexString($rsa.ExportRSAPublicKey())
 $pin=[IO.File]::ReadAllText((Join-Path $root 'engine/publisher.hpp'))
 if ($rsa.KeySize -ne 3072 -or !$pin.Contains('publisherDER[]="'+$pub+'";')) {throw 'Wrong publisher'}
 foreach ($dex in @(393,133,385,587,495,722)){
  $rev=[int]$versions[[string]$dex]
  if ($rev -lt 1 -or $rev -gt 999999){throw "Invalid revision for $dex"}
  $src=[IO.File]::ReadAllBytes((Join-Path $root "build/optional/$dex.rig"))
  if ($src.Length -lt 36 -or $src.Length -gt 12MB -or
      [Text.Encoding]::ASCII.GetString($src,0,8) -cne 'TRAIL2M1' -or [BitConverter]::ToInt32($src,8) -ne $dex) {throw "Invalid model $dex"}
  [byte[]]$head=[Text.Encoding]::ASCII.GetBytes("PT-Pet1"+[char]10)+[BitConverter]::GetBytes([int]$dex)+[BitConverter]::GetBytes($rev)+[BitConverter]::GetBytes($src.Length)+[SHA256]::HashData($src)
  if ($head.Length -ne 52){throw 'Invalid header'}
  $path=Join-Path $Output "$dex-$rev.ptp"
  if (Test-Path -LiteralPath $path){
   $bytes=[IO.File]::ReadAllBytes($path)
   if ($bytes.Length -ne (436+$src.Length) -or [Convert]::ToHexString($bytes,0,52) -cne [Convert]::ToHexString($head)){
    throw "Pack $dex revision $rev already exists with different data. Build a fresh development directory or bump this revision."
   }
   [byte[]]$signature=$bytes[52..435]
   if (!$rsa.VerifyData($head,$signature,[HashAlgorithmName]::SHA256,[RSASignaturePadding]::Pss) -or
       [Convert]::ToHexString([SHA256]::Create().ComputeHash($bytes,436,$src.Length)) -cne [Convert]::ToHexString([SHA256]::HashData($src))) {throw 'Invalid existing pack'}
  } else {
   $signature=$rsa.SignData($head,[HashAlgorithmName]::SHA256,[RSASignaturePadding]::Pss)
   $out=[IO.File]::Open($path,[IO.FileMode]::CreateNew)
   try {$out.Write($head);$out.Write($signature);$out.Write($src);$out.Flush($true)}finally{$out.Dispose()}
  }
  $index.Write($head);$index.Write($signature)
  Write-Host "$dex r$rev $($src.Length) bytes"
 }
 if ($index.Length -ne 2616){throw 'Catalog size mismatch'}
 [IO.File]::WriteAllBytes((Join-Path $Output 'catalog-1.bin'),$index.ToArray())
} finally {
 $rsa.Dispose();$key.Dispose();$index.Dispose()
}
