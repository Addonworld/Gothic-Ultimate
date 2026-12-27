// Baner launchera: noc nad Gornicza Dolina i Bariera. Rysowany kodem, zeby nie brac grafik z gry
using System.Drawing.Drawing2D; using System.Drawing.Text;

class Baner : Panel {
    public static readonly Color Tlo = Color.FromArgb(24, 22, 21), Zloto = Color.FromArgb(214, 178, 106);
    Bitmap obraz;
    public Baner() { Dock = DockStyle.Top; Height = 124; DoubleBuffered = true; ResizeRedraw = true; AccessibleName = "Gothic Ultimate"; }
    protected override void OnPaint(PaintEventArgs e) { if (Width < 1 || Height < 1) return; if (obraz?.Size != Size) { obraz?.Dispose(); obraz = Rysuj(Width, Height); } e.Graphics.DrawImageUnscaled(obraz, 0, 0); }
    protected override void Dispose(bool d) { if (d) obraz?.Dispose(); base.Dispose(d); }
    static Bitmap Rysuj(int w, int h) {
        var b = new Bitmap(w, h); using var g = Graphics.FromImage(b); g.SmoothingMode = SmoothingMode.AntiAlias; g.TextRenderingHint = TextRenderingHint.AntiAliasGridFit; float s = h / 124f; var los = new Random(7);
        using (var n = new LinearGradientBrush(new Rectangle(0, 0, w, h), Color.FromArgb(10, 13, 24), Color.FromArgb(44, 58, 84), 90f)) g.FillRectangle(n, 0, 0, w, h);
        for (int i = 0; i < w / 9; i++) { using var p = new SolidBrush(Color.FromArgb(los.Next(40, 170), 220, 228, 255)); float r = (float)(0.6 + los.NextDouble()) * s; g.FillEllipse(p, los.Next(w), los.Next(h * 2 / 3), r, r); }
        // Bariera: kopula z poswiata i wyladowaniami
        var k = new RectangleF(w * .50f, h * .14f, w * .46f, h * 1.9f); using (var d = new GraphicsPath()) { d.AddEllipse(k); using var f = new PathGradientBrush(d) { CenterColor = Color.FromArgb(10, 90, 150, 255), SurroundColors = [Color.FromArgb(95, 110, 175, 255)] }; g.FillPath(f, d); }
        for (int i = 5; i > 0; i--) { using var p = new Pen(Color.FromArgb(18 + (5 - i) * 26, 150, 200, 255), i * 2.2f * s); g.DrawArc(p, k, 180, 180); }
        for (int i = 0; i < 9; i++) {
            double a = Math.PI * (1.1 + .8 * (i + los.NextDouble() * .7) / 9), r = 1; var l = new List<PointF>(); for (int j = 0; j < 9; j++) { l.Add(new((float)(k.X + k.Width / 2 + Math.Cos(a) * r * k.Width / 2), (float)(k.Y + k.Height / 2 + Math.Sin(a) * r * k.Height / 2))); a += (los.NextDouble() - .5) * .16; r -= los.NextDouble() * .05; }
            using var gr = new Pen(Color.FromArgb(50, 120, 180, 255), 4 * s) { LineJoin = LineJoin.Round }; using var ci = new Pen(Color.FromArgb(190, 215, 235, 255), 1.1f * s); g.DrawLines(gr, l.ToArray()); g.DrawLines(ci, l.ToArray());
        }
        Gory(g, w, h, los, .60f, .26f, 34 * s, Color.FromArgb(38, 46, 64)); Zamek(g, w * .73f, h * .86f, s, Color.FromArgb(26, 29, 38)); Gory(g, w, h, los, .84f, .14f, 22 * s, Tlo);
        using (var c = new LinearGradientBrush(new Rectangle(0, 0, w / 2 + 1, h), Color.FromArgb(190, 8, 9, 14), Color.FromArgb(0, 8, 9, 14), 0f)) g.FillRectangle(c, 0, 0, w / 2, h);
        using var tyt = new Font("Palatino Linotype", 44 * s, FontStyle.Bold, GraphicsUnit.Pixel); using var pod = new Font("Palatino Linotype", 17 * s, FontStyle.Italic, GraphicsUnit.Pixel); using var cien = new SolidBrush(Color.FromArgb(200, 0, 0, 0)); using var zl = new LinearGradientBrush(new RectangleF(0, 20 * s, w, 56 * s), Color.FromArgb(246, 222, 160), Color.FromArgb(176, 128, 58), 90f); using var jasny = new SolidBrush(Color.FromArgb(205, 205, 210));
        g.DrawString("Gothic Ultimate", tyt, cien, 16 * s, 20 * s); g.DrawString("Gothic Ultimate", tyt, zl, 14 * s, 18 * s); g.DrawString("Jeden skazaniec. Od placu wymian, przez Jarkendar, aż po Dwór Irdorath.", pod, jasny, 18 * s, 74 * s); return b;
    }
    static void Gory(Graphics g, int w, int h, Random los, float y, float wys, float krok, Color c) {
        var l = new List<PointF> { new(0, h) }; bool szczyt = false; for (float x = 0; x < w + krok * 2; x += krok * (float)(.6 + los.NextDouble() * .8)) { l.Add(new(x, h * (y + (szczyt ? -wys : 0) * (float)(.35 + los.NextDouble() * .65)))); szczyt = !szczyt; } l.Add(new(w, h)); using var p = new SolidBrush(c); g.FillPolygon(p, l.ToArray());
    }
    static void Zamek(Graphics g, float x, float y, float s, Color c) {
        using var p = new SolidBrush(c); void W(float dx, float sz, float wy) { g.FillRectangle(p, x + dx * s, y - wy * s, sz * s, wy * s); for (float i = 0; i < sz - 1; i += 4) g.FillRectangle(p, x + (dx + i) * s, y - (wy + 3) * s, 2.4f * s, 4 * s); }
        W(-44, 88, 20); W(-50, 13, 32); W(38, 13, 30); W(-12, 22, 48); using var o = new SolidBrush(Color.FromArgb(240, 190, 90)); foreach (var (dx, wy) in new[] { (-3f, 38f), (3f, 28f), (-45f, 22f), (43f, 20f) }) g.FillRectangle(o, x + dx * s, y - wy * s, 2 * s, 3.4f * s);
    }
}
