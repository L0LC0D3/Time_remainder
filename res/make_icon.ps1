# Draws res/app.ico (a clock face) at several sizes. Run again only when the picture should change.
Add-Type -AssemblyName System.Drawing

$images = foreach ($size in 16, 20, 24, 32, 40, 48, 64, 128, 256) {
    $bitmap = [System.Drawing.Bitmap]::new($size, $size)
    $g = [System.Drawing.Graphics]::FromImage($bitmap)
    $g.SmoothingMode = 'AntiAlias'
    $g.ScaleTransform($size / 64.0, $size / 64.0)
    $g.FillEllipse([System.Drawing.SolidBrush]::new([System.Drawing.Color]::FromArgb(255, 0, 122, 204)), 2, 2, 60, 60)
    $g.FillEllipse([System.Drawing.Brushes]::White, 10, 10, 44, 44)
    $hand = [System.Drawing.Pen]::new([System.Drawing.Color]::FromArgb(255, 37, 37, 38), 5)
    $hand.StartCap = 'Round'; $hand.EndCap = 'Round'
    $g.DrawLine($hand, 32, 32, 32, 18)
    $accent = [System.Drawing.Pen]::new([System.Drawing.Color]::FromArgb(255, 217, 131, 36), 5)
    $accent.StartCap = 'Round'; $accent.EndCap = 'Round'
    $g.DrawLine($accent, 32, 32, 44, 38)
    $g.Dispose()
    $stream = [System.IO.MemoryStream]::new()
    $bitmap.Save($stream, [System.Drawing.Imaging.ImageFormat]::Png)
    $bitmap.Dispose()
    [pscustomobject]@{ Size = $size; Bytes = $stream.ToArray() }
}

$out = [System.IO.MemoryStream]::new()
$w = [System.IO.BinaryWriter]::new($out)
$w.Write([uint16]0); $w.Write([uint16]1); $w.Write([uint16]$images.Count)
$offset = 6 + 16 * $images.Count
foreach ($i in $images) {
    $side = [byte]($i.Size % 256)
    $w.Write($side); $w.Write($side); $w.Write([byte]0); $w.Write([byte]0)
    $w.Write([uint16]1); $w.Write([uint16]32)
    $w.Write([uint32]$i.Bytes.Length); $w.Write([uint32]$offset)
    $offset += $i.Bytes.Length
}
foreach ($i in $images) { $w.Write([byte[]]$i.Bytes) }
$w.Flush()
[System.IO.File]::WriteAllBytes((Join-Path $PSScriptRoot 'app.ico'), $out.ToArray())
