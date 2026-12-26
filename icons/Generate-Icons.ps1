# Rebuild the multi-resolution ScreenShift resources from vector primitives.
Add-Type -AssemblyName System.Drawing
$ErrorActionPreference = 'Stop'
function New-IconFrame([int]$Size) {
    $bmp = [Drawing.Bitmap]::new($Size,$Size)
    $g = [Drawing.Graphics]::FromImage($bmp)
    $g.SmoothingMode = 'AntiAlias'
    $g.PixelOffsetMode = 'Half'
    function Get-IconColor($hex) { [Drawing.ColorTranslator]::FromHtml($hex) }
    $dark = [Drawing.SolidBrush]::new((Get-IconColor '#10141b'))
    $ice = [Drawing.SolidBrush]::new((Get-IconColor '#95ceff'))
    $silver = [Drawing.SolidBrush]::new((Get-IconColor '#bec9d6'))
    $face = [Drawing.Drawing2D.LinearGradientBrush]::new([Drawing.Rectangle]::new(0,0,64,52),
        (Get-IconColor '#384250'),(Get-IconColor '#13171e'),[single]65)
    $rim = [Drawing.Drawing2D.LinearGradientBrush]::new([Drawing.Rectangle]::new(0,0,64,64),
        (Get-IconColor '#f3f6fa'),(Get-IconColor '#939fab'),[single]75)
    function Write-RoundedBox($brush,$x,$y,$w,$h,$d) {
        $p = [Drawing.Drawing2D.GraphicsPath]::new()
        $p.AddArc([single]$x,[single]$y,[single]$d,[single]$d,180,90)
        $p.AddArc([single]($x+$w-$d),[single]$y,[single]$d,[single]$d,270,90)
        $p.AddArc([single]($x+$w-$d),[single]($y+$h-$d),[single]$d,[single]$d,0,90)
        $p.AddArc([single]$x,[single]($y+$h-$d),[single]$d,[single]$d,90,90)
        $p.CloseFigure()
        $g.FillPath($brush,$p)
        $p.Dispose()
    }
    function Write-ShiftArrow($brush,[single]$x1,[single]$x2,[single]$y,[single]$head,[single]$weight) {
        $pen=[Drawing.Pen]::new($brush,$weight)
        $pen.StartCap='Round'
        $pen.EndCap='Round'
        $pen.LineJoin='Round'
        $g.DrawLine($pen,$x1,$y,$x2,$y)
        $g.DrawLines($pen,[Drawing.PointF[]]@(
            [Drawing.PointF]::new(($x2-$head),($y-$head)),
            [Drawing.PointF]::new($x2,$y),
            [Drawing.PointF]::new(($x2-$head),($y+$head))
        ))
        $pen.Dispose()
    }
    if ($Size -le 24) {
        $g.ScaleTransform(($Size/16.0),($Size/16.0))
        # A dedicated small glyph gives the tray full-pixel strokes at 100% DPI.
        $g.FillRectangle($dark,6.65,12.0,2.7,3.0)
        $g.FillRectangle($silver,7,12,2,3)
        Write-RoundedBox $dark 3 14 10 2 2
        Write-RoundedBox $silver 3.5 14.35 9 1.3 1.3
        Write-RoundedBox $silver 0 0 16 13 5
        Write-RoundedBox $dark 1 1 14 11 3
        Write-ShiftArrow $ice 3 12.5 4.5 2 1.55
        Write-ShiftArrow $silver 13 3.5 8.5 -2 1.55
    } else {
        $g.ScaleTransform(($Size/64.0),($Size/64.0))
        $g.FillRectangle($dark,26,46,12,13)
        Write-RoundedBox $dark 13 54 38 8 8
        $g.FillRectangle($rim,27.5,46,9,13)
        Write-RoundedBox $silver 14.5 55.5 35 5 5
        Write-RoundedBox $dark 0 2 64 49 18
        Write-RoundedBox $rim 1.5 3.5 61 46 15
        Write-RoundedBox $face 5 7 54 39 9
        Write-ShiftArrow $ice 14 49 19 6.5 4.6
        Write-ShiftArrow $silver 50 15 34 -6.5 4.6
    }
    $stream=[IO.MemoryStream]::new()
    $bmp.Save($stream,[Drawing.Imaging.ImageFormat]::Png)
    $g.Dispose(); $bmp.Dispose(); $dark.Dispose(); $rim.Dispose(); $ice.Dispose()
    $face.Dispose(); $silver.Dispose()
    $data=$stream.ToArray()
    $stream.Dispose()
    return ,$data
}
function Write-IconSet($Name,$Sizes) {
    $frames = @{}
    $offset=6+16*$Sizes.Count
    $writer=[IO.BinaryWriter]::new([IO.File]::Create((Join-Path $PSScriptRoot $Name)))
    try {
        $writer.Write([uint16]0); $writer.Write([uint16]1); $writer.Write([uint16]$Sizes.Count)
        foreach ($size in $Sizes) {
            $frames[$size]=New-IconFrame $size
            $writer.Write([byte]($size%256)); $writer.Write([byte]($size%256)); $writer.Write([uint16]0)
            $writer.Write([uint16]1); $writer.Write([uint16]32)
            $writer.Write([int]$frames[$size].Length); $writer.Write([int]$offset)
            $offset+=$frames[$size].Length
        }
        foreach ($size in $Sizes) { $writer.Write([byte[]]$frames[$size]) }
    } finally { $writer.Dispose() }
}
Write-IconSet 'ScreenShift.ico' @(16,20,24,32,34,36,40,43,48,51,64,68,96,128,256)
Write-IconSet 'ScreenShift-Tray.ico' @(16,20,24,32,40,48,64)
