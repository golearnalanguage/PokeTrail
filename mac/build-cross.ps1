# Windows cross-build with Zig 0.14.1 and apple-codesign 0.29.0.
param([string] $Zig="zig", [string] $Signer="rcodesign", [switch] $Local)
$defines=@()
if($Local){$defines+="-DTRAIL_LOCAL"}
$ErrorActionPreference="Stop"
Push-Location -LiteralPath (Split-Path -Parent $PSScriptRoot)
try {
python mac/imports.py
if($LASTEXITCODE){throw 'import creation failed'}
foreach($arch in 'aarch64','x86_64'){
 Write-Output $arch
 & $zig c++ -target "$arch-macos.13.0" -std=c++17 -fobjc-arc -fblocks -fno-exceptions -fno-rtti -ffast-math -O3 -DNDEBUG -DPT_CROSS @defines -Wno-unqualified-std-cast-call -Wno-c++11-narrowing -Wno-deprecated-declarations -c mac/main.mm -o "bin/$arch.o"
 if($LASTEXITCODE){throw "compile $arch"}
 & $zig c++ -target "$arch-macos.13.0" -O3 -fno-exceptions -s '-Wl,-headerpad,0x4000' "bin/$arch.o" '-Lbin/mac-imports' -lobjc -lAppKit -lFoundation -lCoreGraphics -lCoreFoundation -lServiceManagement -lSecurity -lz -o "bin/$arch.mac"
 if($LASTEXITCODE){throw "link $arch"}
 (Get-Item -LiteralPath "bin/$arch.mac").Length
}
python mac/bundle.py
if($LASTEXITCODE){throw 'app assembly'}
& $signer sign .\release\PokeTrail.app
if($LASTEXITCODE){throw 'ad hoc signing failed'}
python mac/validate.py
if($LASTEXITCODE){throw 'bundle validation'}
} finally {
 Pop-Location
}
