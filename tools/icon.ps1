Add-Type -AssemblyName System.Drawing
$ico = [IO.BinaryWriter]::new([IO.File]::Create("$PSScriptRoot\..\src\taskmeter.ico"))
$sizes = 16,20,24,32,40,48,64,128,256
$ico.Write([int16]0);$ico.Write([int16]1);$ico.Write([int16]$sizes.Count)
$offset = 6 + 16*$sizes.Count
$images = @()
foreach ($n in $sizes) {
    $b=[Drawing.Bitmap]::new($n,$n)
    $g=[Drawing.Graphics]::FromImage($b)
    $g.SmoothingMode='AntiAlias'
    $g.ScaleTransform($n/64,$n/64)
    for($j=0;$j -lt 3;$j++){
        $x=3+$j*21; $y=36-$j*16
        $p=[Drawing.Drawing2D.GraphicsPath]::new()
        $p.AddArc($x,$y,8,8,180,90)
        $p.AddArc($x+8,$y,8,8,270,90)
        $p.AddArc($x+8,52,8,8,0,90)
        $p.AddArc($x,52,8,8,90,90)
        $p.CloseFigure()
        $brush=[Drawing.Drawing2D.LinearGradientBrush]::new([Drawing.Rectangle]::new($x,$y,16,(61-$y)),[Drawing.Color]::FromArgb(55,249,221),[Drawing.Color]::FromArgb(10,(190-30*$j),252),70.0)
        $g.FillPath($brush,$p)
        $brush.Dispose();$p.Dispose()
    }
    $ms=[IO.MemoryStream]::new(); $b.Save($ms,[Drawing.Imaging.ImageFormat]::Png)
    $g.Dispose(); $b.Dispose()
    $images+=,$ms.ToArray()
    $ico.Write([byte]($n%256));$ico.Write([byte]($n%256));$ico.Write([int16]0)
    $ico.Write([int16]1);$ico.Write([int16]32);$ico.Write([int]$ms.Length);$ico.Write([int]$offset)
    $offset+=$ms.Length
    $ms.Dispose()
}
foreach($image in $images){$ico.Write([byte[]]$image)}
$ico.Close()
