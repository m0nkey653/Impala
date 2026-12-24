# Splits sprites from a Sparrow/Starling atlas into irregular wedge-shaped debris pieces
# and packs them into a new atlas (png + xml).
#
# Each piece is written with the standard Sparrow trim attributes:
#   frameX/frameY        = -(piece position inside the original sprite), in pixels, y down
#   frameWidth/Height    = size of the original sprite
# So the piece's top-left inside the original is (-frameX, -frameY), and its center offset from
# the original sprite's center is (-frameX + width/2 - frameWidth/2, -frameY + height/2 - frameHeight/2).
#
# Usage (from repo root):
#   powershell -ExecutionPolicy Bypass -File tools/debris-sheet/make_debris.ps1
param(
    [string]$AtlasDir = "games/dzone/assets/sprites/kenney-space-shooter",
    [string]$SourceXml = "sheet.xml",
    [string]$OutName = "debris",
    [int]$Seed = 1337,
    [string]$PreviewPath = ""
)

$ErrorActionPreference = "Stop"

# name regex -> number of pieces. First match wins; sprites matching nothing are skipped.
$rules = [ordered]@{
    '^meteor(Brown|Grey)_big\d\.png$'          = 4
    '^meteor(Brown|Grey)_med\d\.png$'          = 2
    '^enemy(Black|Blue|Green|Red)\d\.png$'     = 3
    '^playerShip\d_(blue|green|orange|red)\.png$' = 3
}

Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Imaging;
using System.Linq;

public class DebrisPiece {
    public string Name;
    public int[] Pixels;       // ARGB, W*H
    public int W, H;
    public int OffX, OffY;     // top-left within the original sprite
    public int SrcW, SrcH;
    public int X, Y;           // packed position
}

public static class Debris {
    static int[] ReadArgb(Bitmap bmp, out int w, out int h) {
        w = bmp.Width; h = bmp.Height;
        var data = bmp.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb);
        var px = new int[w * h];
        for (int y = 0; y < h; y++)
            System.Runtime.InteropServices.Marshal.Copy(data.Scan0 + y * data.Stride, px, y * w, w);
        bmp.UnlockBits(data);
        return px;
    }

    static bool InPoly(List<PointF> poly, float x, float y) {
        bool inside = false;
        for (int i = 0, j = poly.Count - 1; i < poly.Count; j = i++) {
            var a = poly[i]; var b = poly[j];
            if (((a.Y > y) != (b.Y > y)) && (x < (b.X - a.X) * (y - a.Y) / (b.Y - a.Y) + a.X))
                inside = !inside;
        }
        return inside;
    }

    // Split one sprite into n wedge pieces around its jittered alpha centroid.
    public static List<DebrisPiece> Split(int[] sheet, int sheetW, string baseName,
                                          int sx, int sy, int w, int h, int n, Random rng) {
        var px = new int[w * h];
        for (int y = 0; y < h; y++) Array.Copy(sheet, (sy + y) * sheetW + sx, px, y * w, w);

        // alpha-weighted centroid
        double cx = 0, cy = 0, total = 0;
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
            int a = (px[y * w + x] >> 24) & 0xFF;
            cx += a * (x + 0.5); cy += a * (y + 0.5); total += a;
        }
        cx /= total; cy /= total;
        cx += (rng.NextDouble() - 0.5) * w * 0.12;
        cy += (rng.NextDouble() - 0.5) * h * 0.12;
        var c = new PointF((float)cx, (float)cy);
        float R = (float)Math.Sqrt(w * w + h * h) * 1.5f;

        // jagged cut rays
        double step = Math.PI * 2 / n, start = rng.NextDouble() * Math.PI * 2;
        var rays = new List<List<PointF>>();
        var angles = new List<double>();
        for (int i = 0; i < n; i++) {
            double ang = start + i * step + (rng.NextDouble() - 0.5) * step * 0.45;
            angles.Add(ang);
            double dx = Math.Cos(ang), dy = Math.Sin(ang), nx = -dy, ny = dx;
            float reach = Math.Max(w, h) * 0.5f;
            var ray = new List<PointF>();
            foreach (double t in new[] { 0.3, 0.6, 0.9 }) {
                double j = (rng.NextDouble() - 0.5) * reach * 0.25;
                ray.Add(new PointF((float)(c.X + dx * reach * t + nx * j), (float)(c.Y + dy * reach * t + ny * j)));
            }
            ray.Add(new PointF((float)(c.X + dx * R), (float)(c.Y + dy * R)));
            rays.Add(ray);
        }

        // wedge polygons: center -> ray i -> arc -> ray i+1 reversed
        var polys = new List<List<PointF>>();
        for (int i = 0; i < n; i++) {
            var poly = new List<PointF> { c };
            poly.AddRange(rays[i]);
            double a0 = angles[i], a1 = angles[(i + 1) % n];
            if (a1 <= a0) a1 += Math.PI * 2;
            for (int k = 1; k < 8; k++) {
                double a = a0 + (a1 - a0) * k / 8;
                poly.Add(new PointF((float)(c.X + Math.Cos(a) * R), (float)(c.Y + Math.Sin(a) * R)));
            }
            var back = new List<PointF>(rays[(i + 1) % n]); back.Reverse();
            poly.AddRange(back);
            polys.Add(poly);
        }

        // assign every pixel to exactly one piece so pieces reassemble with no gaps/overlap
        var owner = new int[w * h];
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
            int idx = y * w + x; owner[idx] = -1;
            if (((px[idx] >> 24) & 0xFF) == 0) continue;
            float fx = x + 0.5f, fy = y + 0.5f;
            for (int p = 0; p < n; p++) if (InPoly(polys[p], fx, fy)) { owner[idx] = p; break; }
            if (owner[idx] < 0) { // numeric edge case: fall back to angular wedge
                double a = Math.Atan2(fy - c.Y, fx - c.X);
                int best = 0; double bestD = double.MaxValue;
                for (int p = 0; p < n; p++) {
                    double mid = angles[p] + step / 2;
                    double d = Math.Abs(Math.Atan2(Math.Sin(a - mid), Math.Cos(a - mid)));
                    if (d < bestD) { bestD = d; best = p; }
                }
                owner[idx] = best;
            }
        }

        var pieces = new List<DebrisPiece>();
        string stem = baseName.EndsWith(".png") ? baseName.Substring(0, baseName.Length - 4) : baseName;
        int outIdx = 0;
        for (int p = 0; p < n; p++) {
            int minX = w, minY = h, maxX = -1, maxY = -1;
            for (int y = 0; y < h; y++) for (int x = 0; x < w; x++)
                if (owner[y * w + x] == p) {
                    if (x < minX) minX = x; if (y < minY) minY = y;
                    if (x > maxX) maxX = x; if (y > maxY) maxY = y;
                }
            if (maxX < 0) continue;
            var pc = new DebrisPiece {
                Name = stem + "_piece" + outIdx++ + ".png",
                W = maxX - minX + 1, H = maxY - minY + 1, OffX = minX, OffY = minY, SrcW = w, SrcH = h
            };
            pc.Pixels = new int[pc.W * pc.H];
            for (int y = 0; y < pc.H; y++) for (int x = 0; x < pc.W; x++) {
                int si = (y + minY) * w + (x + minX);
                if (owner[si] == p) pc.Pixels[y * pc.W + x] = px[si];
            }
            pieces.Add(pc);
        }
        return pieces;
    }

    // Shelf pack, tallest first. Returns sheet height (power of two).
    public static int Pack(List<DebrisPiece> pieces, int sheetW, int pad) {
        var sorted = pieces.OrderByDescending(p => p.H).ThenByDescending(p => p.W).ToList();
        int x = pad, y = pad, shelfH = 0;
        foreach (var p in sorted) {
            if (x + p.W + pad > sheetW) { x = pad; y += shelfH + pad; shelfH = 0; }
            p.X = x; p.Y = y;
            x += p.W + pad;
            shelfH = Math.Max(shelfH, p.H);
        }
        int used = y + shelfH + pad, hgt = 1;
        while (hgt < used) hgt <<= 1;
        return hgt;
    }

    static Bitmap MakeBitmap(int w, int h, int[] px) {
        var bmp = new Bitmap(w, h, PixelFormat.Format32bppArgb);
        var data = bmp.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.WriteOnly, PixelFormat.Format32bppArgb);
        for (int y = 0; y < h; y++)
            System.Runtime.InteropServices.Marshal.Copy(px, y * w, data.Scan0 + y * data.Stride, w);
        bmp.UnlockBits(data);
        return bmp;
    }

    public static void WriteSheet(List<DebrisPiece> pieces, int w, int h, string path) {
        var px = new int[w * h];
        foreach (var p in pieces)
            for (int y = 0; y < p.H; y++) Array.Copy(p.Pixels, y * p.W, px, (p.Y + y) * w + p.X, p.W);
        using (var bmp = MakeBitmap(w, h, px)) bmp.Save(path, ImageFormat.Png);
    }

    // Preview: each source sprite reassembled with its pieces pushed apart from the center.
    public static void WritePreview(List<List<DebrisPiece>> groups, string path) {
        int cell = 180, cols = 8, rows = (groups.Count + cols - 1) / cols;
        using (var bmp = new Bitmap(cols * cell, rows * cell, PixelFormat.Format32bppArgb))
        using (var g = Graphics.FromImage(bmp)) {
            g.Clear(Color.FromArgb(255, 24, 26, 34));
            for (int i = 0; i < groups.Count; i++) {
                float ox = (i % cols) * cell + cell / 2f, oy = (i / cols) * cell + cell / 2f;
                foreach (var p in groups[i]) {
                    float pcx = p.OffX + p.W / 2f - p.SrcW / 2f, pcy = p.OffY + p.H / 2f - p.SrcH / 2f;
                    float len = (float)Math.Sqrt(pcx * pcx + pcy * pcy) + 0.001f;
                    float push = 10f;
                    using (var pb = MakeBitmap(p.W, p.H, p.Pixels))
                        g.DrawImage(pb, ox + pcx + pcx / len * push - p.W / 2f, oy + pcy + pcy / len * push - p.H / 2f, p.W, p.H);
                }
            }
            bmp.Save(path, ImageFormat.Png);
        }
    }

    public static int[] LoadArgb(string path, out int w, out int h) {
        using (var src = new Bitmap(path))
        using (var bmp = new Bitmap(src.Width, src.Height, PixelFormat.Format32bppArgb)) {
            using (var g = Graphics.FromImage(bmp)) {
                g.CompositingMode = System.Drawing.Drawing2D.CompositingMode.SourceCopy;
                g.DrawImage(src, 0, 0, src.Width, src.Height);
            }
            return ReadArgb(bmp, out w, out h);
        }
    }
}
'@

$atlasDirFull = (Resolve-Path $AtlasDir).Path
[xml]$doc = Get-Content -Raw (Join-Path $atlasDirFull $SourceXml)
$sheetPath = Join-Path $atlasDirFull $doc.TextureAtlas.imagePath
$sw = 0; $sh = 0
$sheet = [Debris]::LoadArgb($sheetPath, [ref]$sw, [ref]$sh)

$rng = New-Object System.Random $Seed
$all = New-Object 'System.Collections.Generic.List[DebrisPiece]'
$groups = New-Object 'System.Collections.Generic.List[System.Collections.Generic.List[DebrisPiece]]'

foreach ($st in $doc.TextureAtlas.SubTexture) {
    $n = 0
    foreach ($k in $rules.Keys) { if ($st.name -match $k) { $n = $rules[$k]; break } }
    if ($n -eq 0) { continue }
    $pieces = [Debris]::Split($sheet, $sw, $st.name, [int]$st.x, [int]$st.y, [int]$st.width, [int]$st.height, $n, $rng)
    $groups.Add($pieces)
    $all.AddRange($pieces)
}

$outW = 1024
$outH = [Debris]::Pack($all, $outW, 2)
$pngPath = Join-Path $atlasDirFull "$OutName.png"
[Debris]::WriteSheet($all, $outW, $outH, $pngPath)

$sb = New-Object System.Text.StringBuilder
[void]$sb.AppendLine("<TextureAtlas imagePath=`"$OutName.png`">")
[void]$sb.AppendLine("`t<!-- Generated by tools/debris-sheet/make_debris.ps1 from $SourceXml (seed $Seed). -->")
[void]$sb.AppendLine("`t<!-- frameX/frameY = -(piece top-left inside the original sprite); frameWidth/frameHeight = original size. -->")
foreach ($p in ($all | Sort-Object Name)) {
    [void]$sb.AppendLine("`t<SubTexture name=`"$($p.Name)`" x=`"$($p.X)`" y=`"$($p.Y)`" width=`"$($p.W)`" height=`"$($p.H)`" frameX=`"$(-$p.OffX)`" frameY=`"$(-$p.OffY)`" frameWidth=`"$($p.SrcW)`" frameHeight=`"$($p.SrcH)`"/>")
}
[void]$sb.AppendLine("</TextureAtlas>")
$xmlPath = Join-Path $atlasDirFull "$OutName.xml"
[System.IO.File]::WriteAllText($xmlPath, $sb.ToString().Replace("`r`n", "`n"))

if ($PreviewPath) { [Debris]::WritePreview($groups, $PreviewPath) }

Write-Host "Split $($groups.Count) sprites into $($all.Count) pieces -> $pngPath (${outW}x$outH), $xmlPath"
