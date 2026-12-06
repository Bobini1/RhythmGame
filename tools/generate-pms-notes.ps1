# Run on Windows with pwsh -File tools/generate-pms-notes.ps1.
using namespace System.Drawing

param([string]$LightPopParts)

$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
$images = Resolve-Path "$PSScriptRoot/../share/RhythmGame/themes/Default/scripts/gameplay/images"
$output = [IO.Directory]::CreateDirectory("$images/notes9").FullName

# Read the original sprite cuts so changes to the 7K sheets carry over.
$cuts = @{}
foreach ($line in Get-Content "$images/notes/folder.ini") {
    if ($line -match '^(\w+)=@Rect\((\d+) (\d+) (\d+) (\d+)\)$') {
        $cuts[$Matches[1]] = [Rectangle]::new($Matches[2], $Matches[3], $Matches[4], $Matches[5])
    }
}
$parts = 'note', 'ln_end', 'ln_start', 'ln_body_inactive', 'ln_body_active', 'ln_body_flash'
$width = $cuts.note_white.Width
# The right four lanes reuse the left four sprites in reverse order.
$laneSprites = 0, 1, 2, 3, 4, 3, 2, 1, 0
$height = 0
$layout = @('[General]')
foreach ($part in $parts) {
    $h = $cuts["${part}_white"].Height
    for ($i = 0; $i -lt $laneSprites.Count; $i++) {
        $left = $laneSprites[$i] * $width
        $layout += "${part}_$($i + 1)=@Rect($left $height $width $h)"
    }
    $height += $h
}

foreach ($style in 'default', 'simple', 'simple-5color') {
    $fiveColors = $style -eq 'simple-5color'
    $sourceName = if ($fiveColors) { 'simple' } else { $style }
    $source = [Bitmap]::new("$images/notes/$sourceName.png")
    $sheet = [Bitmap]::new(5 * $width, $height)
    try {
        $top = 0
        foreach ($part in $parts) {
            $h = $cuts["${part}_white"].Height
            for ($lane = 0; $lane -lt 5; $lane++) {
                $left = $lane * $width
                $key = if ($fiveColors) {
                    @('white', 'black', 'black', 'black', 'red')[$lane]
                } elseif ($lane % 2) { 'black' } else { 'white' }
                $src = $cuts["${part}_$key"]
                for ($x = 0; $x -lt $width; $x++) {
                    $sx = $src.X + [Math]::Floor($x * $src.Width / $width)
                    for ($y = 0; $y -lt $h; $y++) {
                        $pixel = $source.GetPixel($sx, $src.Y + $y)
                        # Recolor Simple's blue, preserving its shading in every LN state.
                        if ($fiveColors -and $lane -eq 1) {
                            $yellow = $pixel.B - ($pixel.G - $pixel.R)
                            $pixel = [Color]::FromArgb($pixel.A, $pixel.B, $yellow, $pixel.R)
                        } elseif ($fiveColors -and $lane -eq 2) {
                            $pixel = [Color]::FromArgb($pixel.A, $pixel.R, $pixel.B, $pixel.G)
                        }
                        $sheet.SetPixel($left + $x, $top + $y, $pixel)
                    }
                }
            }
            $top += $h
        }
        $sheet.Save("$output/$style.png", [Imaging.ImageFormat]::Png)
    } finally {
        $source.Dispose()
        $sheet.Dispose()
    }
}
$layout | Set-Content "$output/folder.ini" -Encoding ascii

# KOZiRO's Light Pop 3.00. Pass -LightPopParts <OA_LP/parts.png> to
# rebuild the sheet from the original play01.csv cuts at native resolution.
if (!$LightPopParts) { return }
$source = [Bitmap]::new((Resolve-Path $LightPopParts).Path)
$sheet = [Bitmap]::new(164, 144)
$layout = @('[General]')
try {
    $left = 0
    for ($lane = 0; $lane -lt 5; $lane++) {
        $width = @(36, 28, 36, 28, 36)[$lane]
        $noteX = @(221, 259, 289, 327, 357)[$lane]
        $capX = @(394, 432, 394, 432, 394)[$lane]
        $capY = @(27, 27, 67, 67, 107)[$lane]
        for ($y = 0; $y -lt 144; $y++) {
            if ($y -lt 108) {
                $sx = $noteX
                $sy = 27 + $y
            } else {
                $sx = $capX
                $sy = $capY + $y - 108 + $(if ($y -ge 126) { 2 } else { 0 })
            }
            for ($x = 0; $x -lt $width; $x++) {
                $sheet.SetPixel($left + $x, $y, $source.GetPixel($sx + $x, $sy))
            }
        }
        for ($i = 0; $i -lt $laneSprites.Count; $i++) {
            if ($laneSprites[$i] -ne $lane) { continue }
            $key = $i + 1
            $layout += "note_$key=@Rect($left 0 $width 18)"
            for ($frame = 1; $frame -lt 6; $frame++) {
                $layout += "note_frame${frame}_$key=@Rect($left $($frame * 18) $width 18)"
            }
            $layout += "ln_end_$key=@Rect($left 108 $width 18)"
            $layout += "ln_start_$key=@Rect($left 126 $width 18)"
            # Light Pop uses the same six middle rows for every hold state.
            foreach ($state in 'inactive', 'active', 'flash') {
                $layout += "ln_body_${state}_$key=@Rect($left 6 $width 6)"
            }
        }
        $left += $width
    }
    $sheet.Save("$output/lightpop.png", [Imaging.ImageFormat]::Png)
    $layout += '', '[Animation]', 'frames=6', 'cycle=1500'
    $layout | Set-Content "$output/lightpop.png.ini" -Encoding ascii
} finally {
    $source.Dispose()
    $sheet.Dispose()
}
