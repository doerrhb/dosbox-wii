using System;
using System.Collections.Generic;
using System.Linq;
using System.Windows.Forms;

namespace TouchDeckDesigner
{
    // Edits one page. Buttons are organised in rows: every button in a row shares
    // the row's Y and height, and the buttons split the row width equally.
    // Works on a copy; the caller applies Tab, Buttons and StartHere on OK.
    public class PageEditorForm : Form
    {
        readonly TextBox tabBox = new TextBox();
        readonly CheckBox startBox = new CheckBox();
        readonly ListBox rowList = new ListBox();
        readonly NumericUpDown countBox = new NumericUpDown();
        readonly NumericUpDown heightBox = new NumericUpDown();
        readonly DataGridView grid = new DataGridView();
        readonly List<PadButton> buttons;
        List<List<PadButton>> rows = new List<List<PadButton>>();
        List<PadButton> shown = new List<PadButton>();
        bool busy;

        public string Tab { get { return tabBox.Text.Trim(); } }
        public bool StartHere { get { return startBox.Checked; } }
        public List<Decor> Decor { get { return decor; } }
        readonly List<Decor> decor;

        public List<PadButton> Buttons
        {
            get { SyncGrid(); return buttons; }
        }

        public PageEditorForm(Page page, bool startHere)
        {
            buttons = page.Buttons.ConvertAll(b => b.Clone());
            decor = page.Decor.ConvertAll(d => d.Clone());
            Text = "Edit page";
            FormBorderStyle = FormBorderStyle.FixedDialog;
            MaximizeBox = false;
            MinimizeBox = false;
            StartPosition = FormStartPosition.CenterParent;
            ClientSize = new System.Drawing.Size(810, 470);

            var tabLabel = new Label { Text = "Tab name:", Location = new System.Drawing.Point(12, 14), AutoSize = true };
            tabBox.Location = new System.Drawing.Point(90, 11);
            tabBox.Size = new System.Drawing.Size(200, 23);
            tabBox.Text = page.Tab;
            startBox.Text = "Start on this page";
            startBox.Location = new System.Drawing.Point(310, 11);
            startBox.AutoSize = true;
            startBox.Checked = startHere;

            var rowsLabel = new Label { Text = "Rows", Location = new System.Drawing.Point(12, 44), AutoSize = true };
            rowList.Location = new System.Drawing.Point(12, 64);
            rowList.Size = new System.Drawing.Size(200, 250);
            rowList.SelectedIndexChanged += (s, e) => { if (!busy) { SyncGrid(); ShowRow(rowList.SelectedIndex); } };

            var countLabel = new Label { Text = "Buttons:", Location = new System.Drawing.Point(12, 328), AutoSize = true };
            countBox.Minimum = 1;
            countBox.Maximum = Rules.MaxButtons;
            countBox.Value = 2;
            countBox.Location = new System.Drawing.Point(75, 325);
            countBox.Size = new System.Drawing.Size(55, 23);
            var addRow = new Button { Text = "Add row", Location = new System.Drawing.Point(140, 324), Size = new System.Drawing.Size(72, 26) };
            addRow.Click += (s, e) => AddRow();

            var heightLabel = new Label { Text = "Height %:", Location = new System.Drawing.Point(12, 362), AutoSize = true };
            heightBox.Minimum = 5;
            heightBox.Maximum = 80;
            heightBox.Value = 25;
            heightBox.Location = new System.Drawing.Point(75, 359);
            heightBox.Size = new System.Drawing.Size(55, 23);
            var setHeight = new Button { Text = "Set height", Location = new System.Drawing.Point(140, 358), Size = new System.Drawing.Size(72, 26) };
            setHeight.Click += (s, e) => SetRowHeight();

            var delRow = new Button { Text = "Delete row", Location = new System.Drawing.Point(12, 396), Size = new System.Drawing.Size(200, 26) };
            delRow.Click += (s, e) => DeleteRow();

            var decorBtn = new Button { Text = "Decor...", Location = new System.Drawing.Point(230, 430), Size = new System.Drawing.Size(120, 28) };
            decorBtn.Click += (s, e) => EditDecor();

            var gridLabel = new Label
            {
                Text = "Buttons in the selected row, left to right",
                Location = new System.Drawing.Point(230, 44),
                AutoSize = true
            };
            SetupGrid();
            grid.Location = new System.Drawing.Point(230, 64);
            grid.Size = new System.Drawing.Size(568, 300);

            var hint = new Label
            {
                Text = "Add row places new buttons below the existing rows and splits the width equally. " +
                       "Height is a percentage of the screen height. Repeat delay 0-5000 ms, interval 20-5000 ms.",
                Location = new System.Drawing.Point(230, 372),
                Size = new System.Drawing.Size(568, 44)
            };

            var ok = new Button { Text = "OK", Location = new System.Drawing.Point(630, 430), Size = new System.Drawing.Size(80, 28) };
            var cancel = new Button { Text = "Cancel", Location = new System.Drawing.Point(718, 430), Size = new System.Drawing.Size(80, 28) };
            ok.Click += (s, e) => OnOk();
            cancel.Click += (s, e) => { DialogResult = DialogResult.Cancel; };
            AcceptButton = ok;
            CancelButton = cancel;

            Controls.AddRange(new Control[]
            {
                tabLabel, tabBox, startBox, rowsLabel, rowList, countLabel, countBox, addRow,
                heightLabel, heightBox, setHeight, delRow, gridLabel, grid, hint, decorBtn, ok, cancel
            });

            RebuildRows(0);
        }

        void SetupGrid()
        {
            grid.AllowUserToAddRows = false;
            grid.AllowUserToDeleteRows = false;
            grid.RowHeadersVisible = false;
            grid.AllowUserToResizeRows = false;
            grid.SelectionMode = DataGridViewSelectionMode.FullRowSelect;
            grid.MultiSelect = false;
            grid.BackgroundColor = System.Drawing.SystemColors.Window;

            grid.Columns.Add(new DataGridViewTextBoxColumn { Name = "label", HeaderText = "Label", Width = 130 });

            var action = new DataGridViewComboBoxColumn { Name = "action", HeaderText = "Action", Width = 90 };
            action.Items.AddRange("Key", "Joystick");
            grid.Columns.Add(action);

            var key = new DataGridViewComboBoxColumn { Name = "key", HeaderText = "DOS key", Width = 110 };
            key.Items.AddRange(Rules.Keys);
            grid.Columns.Add(key);

            var joy = new DataGridViewComboBoxColumn { Name = "joy", HeaderText = "Joy button", Width = 80 };
            joy.Items.AddRange("1", "2", "3", "4", "5", "6", "7", "8");
            grid.Columns.Add(joy);

            var activation = new DataGridViewComboBoxColumn { Name = "activation", HeaderText = "Activation", Width = 90 };
            activation.Items.AddRange("tap", "hold", "repeat");
            grid.Columns.Add(activation);

            grid.Columns.Add(new DataGridViewTextBoxColumn { Name = "delay", HeaderText = "Repeat delay ms", Width = 60 });
            grid.Columns.Add(new DataGridViewTextBoxColumn { Name = "interval", HeaderText = "Repeat interval ms", Width = 60 });
        }

        // Groups buttons into rows by their Y position, top to bottom.
        void RebuildRows(int select)
        {
            busy = true;
            rows = buttons.GroupBy(b => Math.Round(b.Y, 4))
                          .OrderBy(g => g.Key)
                          .Select(g => g.OrderBy(b => b.X).ToList())
                          .ToList();
            rowList.Items.Clear();
            for (int i = 0; i < rows.Count; i++)
            {
                float top = rows[i][0].Y;
                float bottom = rows[i][0].Y + rows[i][0].H;
                rowList.Items.Add("Row " + (i + 1) + ": " + rows[i].Count + " button(s), " +
                                  Math.Round(top * 100) + "% to " + Math.Round(bottom * 100) + "%");
            }
            busy = false;
            if (rows.Count > 0)
            {
                rowList.SelectedIndex = Math.Max(0, Math.Min(select, rows.Count - 1));
            }
            else
            {
                ShowRow(-1);
            }
        }

        void ShowRow(int index)
        {
            shown = (index >= 0 && index < rows.Count) ? rows[index] : new List<PadButton>();
            grid.Rows.Clear();
            foreach (PadButton b in shown)
            {
                bool joy = b.IsJoy;
                grid.Rows.Add(
                    b.Label,
                    joy ? "Joystick" : "Key",
                    joy || !Rules.IsKnownKey(b.Key) ? "Enter" : b.Key,
                    joy ? b.JoyButton.ToString() : "1",
                    b.Activation,
                    b.RepeatDelayMs.ToString(),
                    b.RepeatIntervalMs.ToString());
            }
        }

        // Copies grid values back into the buttons of the shown row.
        void SyncGrid()
        {
            grid.EndEdit();
            for (int i = 0; i < shown.Count && i < grid.Rows.Count; i++)
            {
                DataGridViewRow r = grid.Rows[i];
                PadButton b = shown[i];
                b.Label = Cell(r, 0);
                if (Cell(r, 1) == "Joystick")
                {
                    b.JoyButton = ParseInt(Cell(r, 3), 1, 1, 8);
                }
                else
                {
                    b.JoyButton = 0;
                    b.Key = Cell(r, 2);
                }
                string act = Cell(r, 4);
                b.Activation = (act == "hold" || act == "repeat") ? act : "tap";
                b.RepeatDelayMs = ParseInt(Cell(r, 5), 400, 0, 5000);
                b.RepeatIntervalMs = ParseInt(Cell(r, 6), 120, 20, 5000);
            }
        }

        static string Cell(DataGridViewRow r, int index)
        {
            object v = r.Cells[index].Value;
            return v == null ? "" : v.ToString().Trim();
        }

        static int ParseInt(string text, int fallback, int min, int max)
        {
            int v;
            if (!int.TryParse(text, out v)) v = fallback;
            return Math.Max(min, Math.Min(max, v));
        }

        string NextButtonId()
        {
            for (int i = buttons.Count + 1; ; i++)
            {
                string id = "b" + i;
                if (!buttons.Exists(b => b.Id == id)) return id;
            }
        }

        void AddRow()
        {
            SyncGrid();
            int n = (int)countBox.Value;
            float h = (float)heightBox.Value / 100f;
            float y = Rules.TabStrip;
            foreach (PadButton b in buttons) y = Math.Max(y, b.Y + b.H);
            if (y + h > 1.0001f)
            {
                MessageBox.Show(this, "There is no room for a row this tall. Lower the height or delete a row.",
                    "Add row", MessageBoxButtons.OK, MessageBoxIcon.Warning);
                return;
            }
            if (buttons.Count + n > Rules.MaxButtons)
            {
                MessageBox.Show(this, "A page can have at most " + Rules.MaxButtons + " buttons.",
                    "Add row", MessageBoxButtons.OK, MessageBoxIcon.Warning);
                return;
            }
            for (int i = 0; i < n; i++)
            {
                var b = new PadButton
                {
                    Id = NextButtonId(),
                    Key = "Enter",
                    Label = "Enter",
                    Activation = "tap",
                    RepeatDelayMs = 400,
                    RepeatIntervalMs = 120,
                    X = i / (float)n,
                    Y = y,
                    W = 1f / n,
                    H = h
                };
                buttons.Add(b);
            }
            RebuildRows(rows.Count);
        }

        void SetRowHeight()
        {
            SyncGrid();
            int sel = rowList.SelectedIndex;
            if (sel < 0 || sel >= rows.Count) return;
            float h = (float)heightBox.Value / 100f;
            float y = rows[sel][0].Y;
            if (y + h > 1.0001f)
            {
                MessageBox.Show(this, "That height runs past the bottom of the screen.", "Set height",
                    MessageBoxButtons.OK, MessageBoxIcon.Warning);
                return;
            }
            foreach (PadButton b in rows[sel]) b.H = h;
            RebuildRows(sel);
        }

        void DeleteRow()
        {
            SyncGrid();
            int sel = rowList.SelectedIndex;
            if (sel < 0 || sel >= rows.Count) return;
            foreach (PadButton b in rows[sel]) buttons.Remove(b);
            shown = new List<PadButton>();
            RebuildRows(sel);
        }

        void EditDecor()
        {
            using (var dlg = new DecorEditorForm(decor))
            {
                if (dlg.ShowDialog(this) != DialogResult.OK) return;
                decor.Clear();
                decor.AddRange(dlg.Items);
            }
        }

        void OnOk()
        {
            SyncGrid();
            string tab = Tab;
            if (tab.Length == 0)
            {
                MessageBox.Show(this, "Enter a tab name.", "Edit page", MessageBoxButtons.OK, MessageBoxIcon.Warning);
                return;
            }
            var check = new Deck { Id = "check" };
            check.Pages.Add(new Page { Id = "check", Tab = tab, Buttons = buttons, Decor = decor });
            string problem = Rules.Validate(check);
            if (problem != null)
            {
                MessageBox.Show(this, problem, "Edit page", MessageBoxButtons.OK, MessageBoxIcon.Warning);
                return;
            }
            DialogResult = DialogResult.OK;
        }
    }
}
