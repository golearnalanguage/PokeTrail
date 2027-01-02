param([string] $Zig="zig")
$ErrorActionPreference="Stop"
Push-Location -LiteralPath (Split-Path -Parent $PSScriptRoot)
try {
New-Item -Path ./release -ItemType Directory -Force | Out-Null
python web/optional_models.py
if($LASTEXITCODE){throw "web models"}
& $zig c++ -target wasm32-wasi -std=c++17 -O3 -fno-exceptions -ffast-math -DNDEBUG -fno-rtti -Wno-unqualified-std-cast-call -Wno-c++11-narrowing -mexec-model=reactor '-Wl,-z,stack-size=2097152' -s web/scene.cpp -o release/trail.wasm
if($LASTEXITCODE){throw 'wasm build'}
node web/render.mjs
if($LASTEXITCODE){throw "render"}
$folder='./site/dist'
Copy-Item -LiteralPath ./release/trail.wasm -Destination "$folder/lib/trail.wasm" -Force
foreach($n in 0..11) {
 if($n -lt 6){Copy-Item -LiteralPath "./portable/models/$n.ptm" -Destination "$folder/models/$n.ptm" -Force}
 foreach($group in 'pose','mini'){
  $image="$group$n.png"
  Copy-Item -LiteralPath "./checks/posters/$image" -Destination "$folder/art/$image" -Force
 }
}
node web/check.mjs
if($LASTEXITCODE){throw '3D check failed'}
} finally {
 Pop-Location
}
