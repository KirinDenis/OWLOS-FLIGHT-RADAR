// IconBake: the desktop's drawn pictures (pictures cut from a drawing) as light for core/desk_icons.c.
// each picture is cut square, made N x N with a good filter, and kept as light only: its dark ground taken off,
// a byte a pixel, the low 7 bits how bright, the top bit set where the drawing's light is warm (amber) rather
// than cool. the board tints it with its theme when it draws it, and adds it, as light adds.
//
//   IconBake <out.c> <size> NAME=picture.png [NAME=picture.png ...]
using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.Globalization;
using System.IO;
using System.Text;

internal static class Program
{
    private const int Floor = 30;          // the drawing's dark ground and its faint grid, below this: nothing

    private static int Main(string[] args)
    {
        if (args.Length < 3)
        {
            Console.Error.WriteLine("IconBake <out.c> <size> NAME=picture.png [NAME=picture.png ...]");
            return 1;
        }
        string outPath = args[0];
        int size = int.Parse(args[1], CultureInfo.InvariantCulture);
        StringBuilder c = new StringBuilder();
        c.Append("/* the desktop's pictures cut from the drawing, as light: made by tools/IconBake, do not edit.\r\n");
        c.Append(" * a byte a pixel, row by row: the low 7 bits how bright (0..127), the top bit warm (amber) light */\r\n");
        c.Append("#include \"desk_icons.h\"\r\n\r\n");
        for (int i = 2; i < args.Length; i++)
        {
            int eq = args[i].IndexOf('=');
            if (eq <= 0)
            {
                Console.Error.WriteLine("not NAME=picture.png: " + args[i]);
                return 1;
            }
            string name = args[i].Substring(0, eq);
            string path = args[i].Substring(eq + 1);
            byte[] light = Bake(path, size, out int lit, out int warm);
            Console.WriteLine(name + ": " + lit + " lit pixels, " + warm + " of them warm");
            c.Append("const uint8_t DESK_ICON_" + name + "[DESK_ICON_N * DESK_ICON_N] = {\r\n");
            for (int y = 0; y < size; y++)
            {
                c.Append("   ");
                for (int x = 0; x < size; x++)
                {
                    c.Append(' ');
                    c.Append(light[y * size + x].ToString(CultureInfo.InvariantCulture));
                    c.Append(',');
                }
                c.Append("\r\n");
            }
            c.Append("};\r\n\r\n");
        }
        File.WriteAllText(outPath, c.ToString(), new UTF8Encoding(false));
        Console.WriteLine("wrote " + outPath);
        return 0;
    }

    private static byte[] Bake(string path, int size, out int lit, out int warm)
    {
        byte[] light = new byte[size * size];
        lit = 0;
        warm = 0;
        using (Bitmap src = new Bitmap(path))
        using (Bitmap small = new Bitmap(size, size, PixelFormat.Format32bppArgb))
        {
            using (Graphics g = Graphics.FromImage(small))
            {
                g.InterpolationMode = InterpolationMode.HighQualityBicubic;
                g.PixelOffsetMode = PixelOffsetMode.HighQuality;
                g.CompositingQuality = CompositingQuality.HighQuality;
                using (ImageAttributes at = new ImageAttributes())
                {
                    at.SetWrapMode(WrapMode.TileFlipXY);   // no dark seam from beyond the picture's edge
                    g.DrawImage(src, new Rectangle(0, 0, size, size), 0, 0, src.Width, src.Height, GraphicsUnit.Pixel, at);
                }
            }
            for (int y = 0; y < size; y++)
            {
                for (int x = 0; x < size; x++)
                {
                    Color p = small.GetPixel(x, y);
                    int top = Math.Max(p.R, Math.Max(p.G, p.B));
                    double l = Math.Max(0, top - Floor) / (double)(255 - Floor);
                    int v = (int)Math.Round(l * 127.0);
                    if (v > 127)
                    {
                        v = 127;
                    }
                    bool isWarm = p.R > p.B + 30;
                    if (v > 12)
                    {
                        lit++;
                        if (isWarm)
                        {
                            warm++;
                        }
                    }
                    light[y * size + x] = (byte)(v | (isWarm && v > 0 ? 128 : 0));
                }
            }
        }
        return light;
    }
}
