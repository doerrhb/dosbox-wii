using System;
using System.Collections.Generic;
using System.Drawing;
using System.Windows.Forms;

namespace TouchDeckDesigner
{
    // Edits the decor items (dividers and labels) of one page. Works on a copy;
    // the page editor applies it on OK. Positions are percentages of the panel.
    public class DecorEditorForm : Form
    {
        readonly List<Decor> items;
        readonly ListBox list = new ListBox();
        readonly ComboBox typeBox = new ComboBox();
        readonly TextBox textBox = new TextBox();
        readonly NumericUpDown xBox = new NumericUpDown();
        readonly NumericUpDown yBox = new NumericUpDown();
        readonly NumericUpDown wBox = new NumericUpDown();
        readonly NumericUpDown hBox = new NumericUpDown();
        bool busy;

        public List<Decor> Items { get { return items; } }

        public DecorEditorForm(List<Decor> source)
        {
            items = source.ConvertAll(d => d.Clone());
            Text = "Page decor";
            FormBorderStyle = FormBorderStyle.FixedDialog;
            MaximizeBox = false;
            MinimizeBox = false;
            StartPosition = FormStartPosition.CenterParent;
            ClientSize = new Size(560, 330);

            list.Location = new Point(12, 12);
            list.Size = new Size(230, 260);
            list.SelectedIndexChanged += (s, e) => { if (!busy) ShowSelected(); };

            typeBox.DropDownStyle = ComboBoxStyle.DropDownList;
            typeBox.Items.AddRange(new object[] { "divider", "label" });
            typeBox.Location = new Point(300, 14);
            typeBox.Size = new Size(120, 23);
            typeBox.SelectedIndexChanged += (s, e) => { textBox.Enabled = typeBox.SelectedItem as string == "label"; };

            textBox.Location = new Point(300, 50);
            textBox.Size = new Size(240, 23);
            textBox.MaxLength = Rules.MaxDecorText;

            SetupPct(xBox, 300, 90);
            SetupPct(yBox, 300, 124);
            SetupPct(wBox, 300, 158);
            SetupPct(hBox, 300, 192);

            var hint = new Label
            {
                Text = "Dividers are filled bars. Labels are centred text. Y must be below the tab strip (12 %). " +
                     "Decor sits under the buttons and never takes touches.",
                Location = new Point(300, 226),
                Size = new Size(248, 60)
            };

            var add = new Button { Text = "Add", Location = new Point(12, 282), Size = new Size(70, 28) };
            var del = new Button { Text = "Delete", Location = new Point(88, 282), Size = new Size(70, 28) };
            var apply = new Button { Text = "Apply", Location = new Point(300, 290), Size = new Size(70, 28) };
            var ok = new Button { Text = "OK", Location = new Point(378, 290), Size = new Size(80, 28) };
            var cancel = new Button { Text = "Cancel", Location = new Point(466, 290), Size = new Size(80, 28) };
            add.Click += (s, e) => AddItem();
            del.Click += (s, e) => DeleteItem();
            apply.Click += (s, e) => ApplyFields();
            ok.Click += (s, e) => { ApplyFields(); DialogResult = DialogResult.OK; };
            cancel.Click += (s, e) => { DialogResult = DialogResult.Cancel; };
            AcceptButton = ok;
            CancelButton = cancel;

            Controls.AddRange(new Control[]
            {
                list, typeBox, textBox, xBox, yBox, wBox, hBox, hint, add, del, apply, ok, cancel,
                Caption("Type:", 240, 17), Caption("Text:", 240, 53),
                Caption("X %:", 240, 93), Caption("Y %:", 240, 127), Caption("Width %:", 240, 161), Caption("Height %:", 240, 195)
            });

            RefreshList(0);
        }

        static Label Caption(string text, int x, int y)
        {
            return new Label { Text = text, Location = new Point(x, y), AutoSize = true };
        }

        static void SetupPct(NumericUpDown box, int x, int y)
        {
            box.Minimum = 0;
            box.Maximum = 100;
            box.DecimalPlaces = 1;
            box.Increment = 0.5M;
            box.Location = new Point(x, y);
            box.Size = new Size(80, 23);
        }

        void RefreshList(int select)
        {
            busy = true;
            list.Items.Clear();
            foreach (Decor d in items) list.Items.Add(Describe(d));
            if (items.Count > 0) list.SelectedIndex = Math.Max(0, Math.Min(select, items.Count - 1));
            busy = false;
            ShowSelected();
        }

        static string Describe(Decor d)
        {
            return d.IsLabel ? "Label: " + d.Text : "Divider";
        }

        void ShowSelected()
        {
            bool has = list.SelectedIndex >= 0;
            typeBox.Enabled = textBox.Enabled = xBox.Enabled = yBox.Enabled = wBox.Enabled = hBox.Enabled = has;
            if (!has) return;
            Decor d = items[list.SelectedIndex];
            typeBox.SelectedItem = d.IsLabel ? "label" : "divider";
            textBox.Text = d.Text;
            textBox.Enabled = d.IsLabel;
            xBox.Value = Clamp(d.X * 100f);
            yBox.Value = Clamp(d.Y * 100f);
            wBox.Value = Clamp(d.W * 100f);
            hBox.Value = Clamp(d.H * 100f);
        }

        static decimal Clamp(float v)
        {
            return (decimal)Math.Max(0f, Math.Min(100f, (float)Math.Round(v, 1)));
        }

        // Writes the fields back into the selected item
        void ApplyFields()
        {
            if (list.SelectedIndex < 0) return;
            Decor d = items[list.SelectedIndex];
            d.Type = typeBox.SelectedItem as string ?? "divider";
            d.Text = d.IsLabel ? textBox.Text.Trim() : "";
            d.X = (float)xBox.Value / 100f;
            d.Y = (float)yBox.Value / 100f;
            d.W = (float)wBox.Value / 100f;
            d.H = (float)hBox.Value / 100f;
            RefreshList(list.SelectedIndex);
        }

        void AddItem()
        {
            var d = new Decor { Type = "divider", X = 0.05f, Y = 0.5f, W = 0.9f, H = 0.01f };
            items.Add(d);
            RefreshList(items.Count - 1);
        }

        void DeleteItem()
        {
            if (list.SelectedIndex < 0) return;
            items.RemoveAt(list.SelectedIndex);
            RefreshList(list.SelectedIndex);
        }
    }
}
