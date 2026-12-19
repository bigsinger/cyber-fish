# Pack the three supplied PNG resources into TFT-native RGB565 flash data.
param([Parameter(Mandatory=$true)][string]$Source)
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
$dst=Join-Path $PSScriptRoot '..\src\scenes.h'
$stream=[IO.StreamWriter]::new($dst,$false,[Text.Encoding]::ASCII)
try {
    $stream.WriteLine('#pragma once')
    $stream.WriteLine('// FuBoTV 2.7 supplied real-scene-0/1/2.png, packed for this display.')
    $stream.WriteLine('alignas(4) static const uint16_t scenery[3][57600] = {')
    foreach ($i in 0..2) {
        $p=Join-Path $Source "real-scene-$i.png"
        $img=[Drawing.Bitmap]::new($p)
        try {
            if($img.Width -ne 240 -or $img.Height -ne 240){throw 'Expected a 240x240 background'}
            $stream.WriteLine('{')
            for($y=0;$y -lt 240;$y++) {
                for($x=0;$x -lt 240;$x++) {
                    $c=$img.GetPixel($x,$y)
                    $n=(([int]$c.R -shr 3) -shl 11) -bor (([int]$c.G -shr 2) -shl 5) -bor ([int]$c.B -shr 3)
                    $stream.Write($n.ToString()+',')
                    if(($x%24) -eq 23){$stream.WriteLine()}
                }
            }
            $stream.WriteLine('},')
        } finally { $img.Dispose() }
    }
    $stream.WriteLine('};')
} finally { $stream.Dispose() }
