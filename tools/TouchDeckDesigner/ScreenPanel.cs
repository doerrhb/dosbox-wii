using System;
using System.Collections.Generic;
using System.Drawing;
using System.Windows.Forms;

namespace TouchDeckDesigner
{
    // Preview of the touch panel for the current page. Drawing mirrors
    // source/touchdeck/TouchDeckRuntime.cpp (DrawOverlay and DrawLabel) so the
    // preview matches the Wii U screen. Key names are not drawn; hover shows them.
    public class ScreenPanel : Control
    {
        // Colours and sizes from TouchDeckRuntime.cpp
        const float FontFraction = 0.065f;   // of the screen height
        const int MinPixels = 6;
        const float PadX = 18, PadY = 14;
        const float WrapFraction = 0.85f;   // labels wrap at this fraction of the inner width, as the runtime   // room kept free around wrapped text, as in the runtime
        static readonly Color Background = Color.FromArgb(16, 16, 16);
        static readonly Color TabIdle = Color.FromArgb(48, 48, 48);
        static readonly Color TabActive = Color.FromArgb(90, 90, 110);
        static readonly Color ButtonFill = Color.FromArgb(60, 64, 72);
        static readonly Color ButtonEdge = Color.FromArgb(110, 116, 128);
        static readonly Color Divider = Color.FromArgb(90, 96, 106);
        static readonly Color TextColour = Color.FromArgb(240, 240, 240);

        public Deck Deck;
        public int PageIndex;
        public event Action<int> TabClicked;
        public event Action ContentClicked;

        readonly ToolTip tip = new ToolTip();
        int hoverButton = -1;

        public ScreenPanel()
        {
            DoubleBuffered = true;
            BackColor = Color.FromArgb(30, 30, 30);
            tip.InitialDelay = 300;
            tip.ReshowDelay = 100;
        }

        RectangleF PanelRect()
        {
            // keep the 16:9 proportion of the 854 x 480 screen
            float w = ClientSize.Width - 2, h = ClientSize.Height - 2;
            float pw = w, ph = w * 480f / 854f;
            if (ph > h) { ph = h; pw = h * 854f / 480f; }
            return new RectangleF((ClientSize.Width - pw) / 2f, (ClientSize.Height - ph) / 2f, pw, ph);
        }

        protected override void OnPaint(PaintEventArgs e)
        {
            Graphics g = e.Graphics;
            g.Clear(BackColor);
            if (Deck == null || Deck.Pages.Count == 0) return;
            RectangleF p = PanelRect();
            // The runtime works in screen pixels (854 x 480); this converts them to preview pixels
            float s = p.Width / 854f;
            g.FillRectangle(new SolidBrush(Background), p);

            float tabH = Rules.TabStrip * p.Height;
            int tabSize = TabSize(g, p);
            int n = Deck.Pages.Count;
            using (var text = new SolidBrush(TextColour))
            using (var sel = new SolidBrush(TabActive))
            using (var idle = new SolidBrush(TabIdle))
            using (var btn = new SolidBrush(ButtonFill))
            using (var edge = new SolidBrush(ButtonEdge))
            using (var div = new SolidBrush(Divider))
            {
                // Tab strip: equal slots, the current page highlighted, 2 px inset
                for (int i = 0; i < n; i++)
                {
                    float x = p.X + i * p.Width / n;
                    float w = p.Width / n;
                    g.FillRectangle(i == PageIndex ? sel : idle, x + 2 * s, p.Y + 2 * s, w - 4 * s, tabH - 4 * s);
                    DrawLabel(g, Deck.Pages[i].Tab, x, p.Y, w, tabH, tabSize, text, s);
                }

                if (PageIndex < 0 || PageIndex >= n) return;
                Page page = Deck.Pages[PageIndex];
                int pageSize = PageSize(g, p, page);

                // Decor first, so buttons are drawn over it
                foreach (Decor d in page.Decor)
                {
                    float x = p.X + d.X * p.Width, y = p.Y + d.Y * p.Height;
                    float w = d.W * p.Width, h = d.H * p.Height;
                    if (d.IsLabel) DrawLabel(g, d.Text, x, y, w, h, pageSize, text, s);
                    else g.FillRectangle(div, x, y, w, h);
                }

                // Buttons: 3 px inset, no outline, key text not drawn (hover shows it)
                for (int i = 0; i < page.Buttons.Count; i++)
                {
                    PadButton b = page.Buttons[i];
                    float x = p.X + b.X * p.Width, y = p.Y + b.Y * p.Height;
                    float w = b.W * p.Width, h = b.H * p.Height;
                    g.FillRectangle(edge, x + 3 * s, y + 3 * s, w - 6 * s, h - 6 * s);
                    g.FillRectangle(btn, x + 5 * s, y + 5 * s, w - 10 * s, h - 10 * s);
                    DrawLabel(g, ButtonText(b), x, y, w, h, pageSize, text, s);
                }
            }
        }

        static string ButtonText(PadButton b)
        {
            return string.IsNullOrEmpty(b.Label) ? b.Id : b.Label;
        }

        // Tab names share one size: the smallest that fits every tab.
        int TabSize(Graphics g, RectangleF p)
        {
            float s = p.Width / 854f;
            int n = Deck.Pages.Count;
            int px = (int)(480f * FontFraction);
            foreach (Page page in Deck.Pages)
                px = FitPixels(g, page.Tab, p.Width / n / s, Rules.TabStrip * p.Height / s, px, s);
            return px;
        }

        // One page's buttons and decor labels share one size: the smallest that fits all of them.
        int PageSize(Graphics g, RectangleF p, Page page)
        {
            float s = p.Width / 854f;
            int px = (int)(480f * FontFraction);
            foreach (Decor d in page.Decor)
                if (d.IsLabel) px = FitPixels(g, d.Text, d.W * p.Width / s, d.H * p.Height / s, px, s);
            foreach (PadButton b in page.Buttons)
                px = FitPixels(g, ButtonText(b), b.W * p.Width / s, b.H * p.Height / s, px, s);
            return px;
        }

        // Largest whole size (screen pixels), at most px, at which the text fits its box.
        // w and h are the box in screen pixels.
        static int FitPixels(Graphics g, string text, float w, float h, int px, float s)
        {
            if (string.IsNullOrEmpty(text)) return px;
            for (;;)
            {
                if (px <= MinPixels || FitsBox(g, text, w, h, px, s)) return px;
                px--;
            }
        }

        // Wrapped text fits: each line within the box width minus PadX, all lines within the height minus PadY.
        static bool FitsBox(Graphics g, string text, float w, float h, int px, float s)
        {
            using (Font f = new Font("Segoe UI", Math.Max(1, px) * s, FontStyle.Bold, GraphicsUnit.Pixel))
            {
                float maxW = (w - PadX) * s;
                List<string> lines = WrapText(g, text, f, maxW * WrapFraction);
                foreach (string line in lines)
                    if (TextWidth(g, line, f) > maxW) return false;   // a single word too wide for the box
                return lines.Count * f.GetHeight(g) <= (h - PadY) * s;
            }
        }

        // Splits text into lines no wider than maxW preview pixels, breaking at spaces.
        static List<string> WrapText(Graphics g, string text, Font f, float maxW)
        {
            var lines = new List<string>();
            string line = "";
            foreach (string word in text.Split(new[] { ' ' }, StringSplitOptions.RemoveEmptyEntries))
            {
                string trial = line.Length == 0 ? word : line + " " + word;
                if (line.Length == 0 || TextWidth(g, trial, f) <= maxW)
                    line = trial;
                else
                {
                    lines.Add(line);
                    line = word;
                }
            }
            if (line.Length > 0) lines.Add(line);
            return lines;
        }

        static float TextWidth(Graphics g, string text, Font f)
        {
            return g.MeasureString(text, f, new SizeF(float.MaxValue, float.MaxValue), StringFormat.GenericTypographic).Width;
        }

        // Draws the label centred in its box, one wrapped line after another.
        // px is in screen pixels; x, y, w, h are preview pixels.
        static void DrawLabel(Graphics g, string text, float x, float y, float w, float h, int px, Brush brush, float s)
        {
            if (string.IsNullOrEmpty(text)) return;
            using (Font f = new Font("Segoe UI", Math.Max(1, px) * s, FontStyle.Bold, GraphicsUnit.Pixel))
            {
                List<string> lines = WrapText(g, text, f, (w - PadX * s) * WrapFraction);
                float lineH = f.GetHeight(g);
                float top = y + h / 2 - lines.Count * lineH / 2;
                for (int i = 0; i < lines.Count; i++)
                {
                    float lw = TextWidth(g, lines[i], f);
                    g.DrawString(lines[i], f, brush, x + (w - lw) / 2, top + i * lineH, StringFormat.GenericTypographic);
                }
            }
        }

        protected override void OnMouseMove(MouseEventArgs e)
        {
            base.OnMouseMove(e);
            int hit = HitButtonAt(e.X, e.Y);
            if (hit == hoverButton) return;
            hoverButton = hit;
            tip.SetToolTip(this, hit < 0 ? "" : TipFor(Deck.Pages[PageIndex].Buttons[hit]));
        }

        protected override void OnMouseLeave(EventArgs e)
        {
            base.OnMouseLeave(e);
            hoverButton = -1;
            tip.SetToolTip(this, "");
        }

        // The index of the button under the point, or -1
        int HitButtonAt(int x, int y)
        {
            if (Deck == null || PageIndex < 0 || PageIndex >= Deck.Pages.Count) return -1;
            RectangleF p = PanelRect();
            if (!p.Contains(x, y)) return -1;
            var page = Deck.Pages[PageIndex];
            for (int i = 0; i < page.Buttons.Count; i++)
            {
                PadButton b = page.Buttons[i];
                var r = new RectangleF(p.X + b.X * p.Width, p.Y + b.Y * p.Height, b.W * p.Width, b.H * p.Height);
                if (r.Contains(x, y)) return i;
            }
            return -1;
        }

        // Names the key or joystick action a button sends
        static string TipFor(PadButton b)
        {
            string name = b.IsJoy ? "Joystick button " + b.JoyButton : "Key " + b.Key;
            if (!b.IsJoy && b.Modifiers.Count > 0) name = string.Join("+", b.Modifiers) + "+" + b.Key;
            string how = b.Activation == "hold" ? "hold" : b.Activation == "repeat" ? "repeat" : "tap";
            return name + " (" + how + ")";
        }

        protected override void OnMouseDown(MouseEventArgs e)
        {
            base.OnMouseDown(e);
            if (Deck == null || e.Button != MouseButtons.Left) return;
            RectangleF p = PanelRect();
            if (!p.Contains(e.X, e.Y)) return;
            float tabH = Rules.TabStrip * p.Height;
            if (e.Y < p.Y + tabH)
            {
                int i = (int)((e.X - p.X) * Deck.Pages.Count / p.Width);
                if (i >= 0 && i < Deck.Pages.Count && TabClicked != null) TabClicked(i);
                return;
            }
            if (ContentClicked != null) ContentClicked();
        }
    }
}
