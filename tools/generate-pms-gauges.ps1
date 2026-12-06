# Run on Windows with pwsh -File tools/generate-pms-gauges.ps1.
using namespace System.Drawing

param([string]$LightPopParts)

$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
function Get-BrightPixel([Color]$p) {
    # Keep the hue visible at peak opacity and leave the dark seams intact.
    $peak = [Math]::Max($p.R, [Math]::Max($p.G, $p.B)) / 255.0
    $mix = 0.18 * $peak * $peak
    return [Color]::FromArgb($p.A,
        [int]($p.R + (255 - $p.R) * $mix),
        [int]($p.G + (255 - $p.G) * $mix),
        [int]($p.B + (255 - $p.B) * $mix))
}

$images = Resolve-Path "$PSScriptRoot/../share/RhythmGame/themes/Default/scripts/gameplay/images"
$output = [IO.Directory]::CreateDirectory("$images/gauge9").FullName
$layout = Get-Content "$images/gauge/folder.ini"
$filled = [ordered]@{}
foreach ($line in $layout) {
    if ($line -match '^([a-z]+)=@Rect\((\d+) (\d+) (\d+) (\d+)\)$') {
        $filled[$Matches[1]] = [Rectangle]::new($Matches[2], $Matches[3], $Matches[4], $Matches[5])
    }
}

foreach ($style in 'dotgradation', 'separate', 'simple') {
    $source = [Bitmap]::new("$images/gauge/$style.png")
    $sheet = [Bitmap]::new($source.Width, $source.Height + $filled.red.Height)
    try {
        # Copy pixels directly so the source PNG's print resolution cannot scale the atlas.
        for ($y = 0; $y -lt $source.Height; $y++) {
            for ($x = 0; $x -lt $source.Width; $x++) {
                $sheet.SetPixel($x, $y, $source.GetPixel($x, $y))
            }
        }
        $left = 0
        foreach ($name in $filled.Keys) {
            $rect = $filled[$name]
            if ($style -eq 'dotgradation') {
                $layout += "${name}_bright=@Rect($left $($source.Height) $($rect.Width) $($rect.Height))"
            }
            for ($y = 0; $y -lt $rect.Height; $y++) {
                for ($x = 0; $x -lt $rect.Width; $x++) {
                    $p = $source.GetPixel($rect.X + $x, $rect.Y + $y)
                    $sheet.SetPixel($left + $x, $source.Height + $y, (Get-BrightPixel $p))
                }
            }
            $left += $rect.Width
        }
        $sheet.Save("$output/$style.png", [Imaging.ImageFormat]::Png)
    } finally {
        $source.Dispose()
        $sheet.Dispose()
    }
}
$layout | Set-Content "$output/folder.ini" -Encoding ascii

# KOZiRO's Light Pop 3.00, OA_LP/parts.png. Skip the eight transparent
# rows above the four gauge cells. The last two cells in the CSV are blank.
# Without -LightPopParts, reuse the lossless crops in the checked-in sheet.
$path = "$output/lightpop.png"
if ($LightPopParts) {
    $atlas = [Bitmap]::new((Resolve-Path $LightPopParts).Path)
    $left = 156
    $top = 286
} else {
    $atlas = [Bitmap]::new($path)
    $left = $top = 0
}
$sheet = [Bitmap]::new(36, 84)
$layout = @()
try {
    $column = 0
    foreach ($name in 'red', 'blue', 'green', 'purple', 'yellow', 'orange') {
        $layout += "${name}=@Rect($column 0 6 28)"
        $layout += "${name}_empty=@Rect($column 28 6 28)"
        $layout += "${name}_bright=@Rect($column 56 6 28)"
        foreach ($row in 0, 28) {
            $sx = $left + $(if ($name -eq 'blue') { 6 } else { 0 })
            $sy = $top
            if ($LightPopParts) { $sx += $row / 28 * 12 } else { $sy += $row }
            for ($y = 0; $y -lt 28; $y++) {
                for ($x = 0; $x -lt 6; $x++) {
                    $p = $atlas.GetPixel($sx + $x, $sy + $y)
                    # Rotate the red gradient into the other gauge colors.
                    $mid = [int](($p.R + $p.G) / 2)
                    $pixel = switch ($name) {
                        green  { [Color]::FromArgb($p.A, $p.G, $p.R, $p.B) }
                        purple { [Color]::FromArgb($p.A, $mid, $p.G, $p.R) }
                        yellow { [Color]::FromArgb($p.A, $p.R, $p.R, $p.B) }
                        orange { [Color]::FromArgb($p.A, $p.R, $mid, $p.B) }
                        default { $p }
                    }
                    $sheet.SetPixel($column + $x, $row + $y, $pixel)
                    if ($row -eq 0) {
                        $sheet.SetPixel($column + $x, 56 + $y, (Get-BrightPixel $pixel))
                    }
                }
            }
        }
        $column += 6
    }
} finally {
    $atlas.Dispose()
}
try {
    $sheet.Save($path, [Imaging.ImageFormat]::Png)
} finally {
    $sheet.Dispose()
}
$layout | Set-Content "$path.ini" -Encoding ascii
