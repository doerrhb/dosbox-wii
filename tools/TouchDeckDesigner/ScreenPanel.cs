using System;
using System.Drawing;
using System.Windows.Forms;

namespace TouchDeckDesigner
{
    // Preview of the touch panel for the current page. The top strip holds page tabs.
    public class ScreenPanel : Control
    {
        public Deck Deck;
        public int PageIndex;
        public event Action<int> TabClicked;
        public event Action ContentClicked;

        public ScreenPanel()
        {
            DoubleBuffered = true;
            BackColor = Color.FromArgb(30, 30, 30);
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
            g.FillRectangle(Brushes.Black, p);

            float tabH = Rules.TabStrip * p.Height;
            int n = Deck.Pages.Count;
            using (var font = new Font("Segoe UI", 9f, FontStyle.Bold))
            using (var sel = new SolidBrush(Color.FromArgb(40, 110, 190)))
            using (var idle = new SolidBrush(Color.FromArgb(60, 60, 60)))
            using (var text = new SolidBrush(Color.White))
            using (var btnBrush = new SolidBrush(Color.FromArgb(70, 75, 80)))
            using (var btnPen = new Pen(Color.FromArgb(150, 160, 170)))
            using (var sf = new StringFormat { Alignment = StringAlignment.Center, LineAlignment = StringAlignment.Center })
            {
                for (int i = 0; i < n; i++)
                {
                    var tab = new RectangleF(p.X + i * p.Width / n, p.Y, p.Width / n, tabH);
                    g.FillRectangle(i == PageIndex ? sel : idle, tab);
                    g.DrawString(Deck.Pages[i].Tab, font, text, tab, sf);
                }

                if (PageIndex < 0 || PageIndex >= n) return;
                foreach (PadButton b in Deck.Pages[PageIndex].Buttons)
                {
                    var r = new RectangleF(p.X + b.X * p.Width, p.Y + b.Y * p.Height, b.W * p.Width, b.H * p.Height);
                    g.FillRectangle(btnBrush, r);
                    g.DrawRectangle(btnPen, r.X, r.Y, r.Width, r.Height);
                    string caption = string.IsNullOrEmpty(b.Label) ? b.Id : b.Label;
                    string sub = b.IsJoy ? "JOY " + b.JoyButton : b.Key;
                    using (var f = FitFont(g, caption, r.Width - 6, r.Height * 0.45f))
                    {
                        g.DrawString(caption, f, text, new RectangleF(r.X, r.Y, r.Width, r.Height * 0.6f), sf);
                    }
                    using (var small = new Font("Segoe UI", 7f))
                    {
                        g.DrawString(sub, small, text, new RectangleF(r.X, r.Y + r.Height * 0.6f, r.Width, r.Height * 0.4f), sf);
                    }
                }
            }
        }

        static Font FitFont(Graphics g, string text, float maxWidth, float maxHeight)
        {
            float size = Math.Max(6f, Math.Min(14f, maxHeight));
            while (size > 6f)
            {
                var f = new Font("Segoe UI", size, FontStyle.Bold);
                if (g.MeasureString(text, f).Width <= maxWidth) return f;
                f.Dispose();
                size -= 1f;
            }
            return new Font("Segoe UI", 6f, FontStyle.Bold);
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
