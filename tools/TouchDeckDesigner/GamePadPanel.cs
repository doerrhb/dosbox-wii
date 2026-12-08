using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Windows.Forms;

namespace TouchDeckDesigner
{
    // The GamePad picture with clickable hotspots. Hotspots are stored in image pixels (1920 x 1558).
    public class GamePadPanel : Control
    {
        class Spot
        {
            public string Control;      // runtime control name, or null when locked
            public string Caption;
            public GraphicsPath Path = new GraphicsPath();
            public RectangleF Bounds;
        }

        const float IW = 1920f, IH = 1558f;
        readonly Image image;
        readonly List<Spot> spots = new List<Spot>();

        public Func<string, string> Describe = c => null;   // text for an overridden control, or null
        public event Action<string> ControlClicked;
        public event Action<string> LockedClicked;

        float scale = 1f;
        PointF origin = PointF.Empty;

        public GamePadPanel()
        {
            DoubleBuffered = true;
            BackColor = Color.White;
            string path = System.IO.Path.Combine(AppContext.BaseDirectory, "gamepad.jpg");
            if (System.IO.File.Exists(path)) image = Image.FromFile(path);

            AddCircle("thumb_l", "L stick", 207, 283, 72);
            AddCircle("thumb_r", "R stick", 1708, 288, 72);
            AddRect("up", "D-pad up", 255, 398, 62, 94);
            AddRect("down", "D-pad down", 255, 488, 62, 94);
            AddRect("left", "D-pad left", 194, 455, 80, 74);
            AddRect("right", "D-pad right", 292, 455, 80, 74);
            AddCircle("x", "X", 1638, 423, 36);
            AddCircle("y", "Y", 1558, 495, 36);
            AddCircle("a", "A", 1716, 495, 36);
            AddCircle("b", "B", 1638, 568, 36);
            AddCircle("plus", "START (+)", 1558, 680, 30);
            AddCircle("minus", "SELECT (-)", 1558, 770, 30);
            AddRect("zl", "ZL", 1660, 1300, 130, 135);
            AddRect("zr", "ZR", 138, 1300, 135, 135);

            // Locked: the console owns these, so the designer shows them but does not allow changes.
            AddCircle(null, "HOME (locked)", 955, 925, 42);
            AddCircle(null, "TV (locked)", 1338, 925, 28);
            AddRect(null, "L shoulder (locked)", 1650, 1100, 150, 130);
            AddRect(null, "R shoulder (locked)", 80, 1100, 150, 130);
        }

        void AddCircle(string control, string caption, float cx, float cy, float r)
        {
            var s = new Spot { Control = control, Caption = caption, Bounds = new RectangleF(cx - r, cy - r, 2 * r, 2 * r) };
            s.Path.AddEllipse(cx - r, cy - r, 2 * r, 2 * r);
            spots.Add(s);
        }

        void AddRect(string control, string caption, float x, float y, float w, float h)
        {
            var s = new Spot { Control = control, Caption = caption, Bounds = new RectangleF(x, y, w, h) };
            s.Path.AddRectangle(new RectangleF(x, y, w, h));
            spots.Add(s);
        }

        // Preferred size keeps the image proportions.
        public Size ImageSize { get { return new Size((int)IW / 2, (int)IH / 2); } }

        void LayoutSpots()
        {
            scale = Math.Min(ClientSize.Width / IW, ClientSize.Height / IH);
            origin = new PointF((ClientSize.Width - IW * scale) / 2f, (ClientSize.Height - IH * scale) / 2f);
        }

        protected override void OnResize(EventArgs e)
        {
            base.OnResize(e);
            Invalidate();
        }

        protected override void OnPaint(PaintEventArgs e)
        {
            LayoutSpots();
            Graphics g = e.Graphics;
            g.Clear(BackColor);
            g.InterpolationMode = InterpolationMode.HighQualityBicubic;
            if (image != null)
                g.DrawImage(image, origin.X, origin.Y, IW * scale, IH * scale);

            using (var outline = new Pen(Color.FromArgb(200, 40, 140, 220), 2f))
            using (var locked = new Pen(Color.FromArgb(120, 120, 120), 1.5f) { DashStyle = DashStyle.Dash })
            using (var fill = new SolidBrush(Color.FromArgb(70, 40, 140, 220)))
            using (var font = new Font("Segoe UI", 8f, FontStyle.Bold))
            using (var textBrush = new SolidBrush(Color.FromArgb(20, 60, 120)))
            using (var labelBack = new SolidBrush(Color.FromArgb(220, 255, 255, 255)))
            {
                foreach (Spot s in spots)
                {
                    RectangleF r = ToScreen(s.Bounds);
                    if (s.Control == null)
                    {
                        g.DrawRectangle(locked, r.X, r.Y, r.Width, r.Height);
                        continue;
                    }
                    string text = Describe(s.Control);
                    if (text != null)
                    {
                        g.FillRectangle(fill, r.X, r.Y, r.Width, r.Height);
                        SizeF size = g.MeasureString(text, font);
                        var lab = new RectangleF(r.X + r.Width / 2 - size.Width / 2, r.Bottom + 2, size.Width + 6, size.Height + 2);
                        g.FillRectangle(labelBack, lab);
                        g.DrawString(text, font, textBrush, lab.X + 3, lab.Y + 1);
                    }
                    g.DrawRectangle(outline, r.X, r.Y, r.Width, r.Height);
                }
            }
        }

        RectangleF ToScreen(RectangleF r)
        {
            return new RectangleF(origin.X + r.X * scale, origin.Y + r.Y * scale, r.Width * scale, r.Height * scale);
        }

        protected override void OnMouseDown(MouseEventArgs e)
        {
            base.OnMouseDown(e);
            LayoutSpots();
            if (scale <= 0 || e.Button != MouseButtons.Left) return;
            float ix = (e.X - origin.X) / scale;
            float iy = (e.Y - origin.Y) / scale;
            foreach (Spot s in spots)
            {
                if (!s.Path.IsVisible(ix, iy)) continue;
                if (s.Control == null)
                {
                    if (LockedClicked != null) LockedClicked(s.Caption);
                }
                else if (ControlClicked != null)
                {
                    ControlClicked(s.Control);
                }
                return;
            }
        }

        protected override void Dispose(bool disposing)
        {
            if (disposing)
            {
                if (image != null) image.Dispose();
                foreach (Spot s in spots) s.Path.Dispose();
            }
            base.Dispose(disposing);
        }
    }
}
