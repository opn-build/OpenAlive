# Measures v1.3.0 and the prototypes one after the other, in turns.
param([Parameter(Mandatory)][string]$Go, [Parameter(Mandatory)][string]$Bin, [int]$Rounds = 3,
  [string[]]$Only = @('v1.3.0', 'A', 'B', 'B software'))
$m = Join-Path $PSScriptRoot 'measure.ps1'
$light = '--theme light'
for ($i = 1; $i -le $Rounds; $i++) { foreach ($name in $Only) {
  "=== $name round $i"
  switch ($name) {
    'v1.3.0'     { & $m -Exe $Go -Sha256 '9691c540ab3401d15fdf85f8a3eeb05f06dc96fed01654150e15094004a8f409' }
    'A'          { & $m -Exe "$Bin\prototype_native.exe" -ExitArgs "--close-exits $light" -TrayArgs $light }
    'B'          { & $m -Exe "$Bin\prototype_d2d.exe" -ExitArgs "--close-exits $light" -TrayArgs $light }
    'B software' { & $m -Exe "$Bin\prototype_d2d.exe" -ExitArgs "--close-exits --software $light" -TrayArgs "--software $light" }
  }
} }
