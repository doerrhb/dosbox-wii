using System;
using System.IO;
using System.Windows.Forms;

namespace TouchDeckDesigner
{
    public class MainForm : Form
    {
        const string Filter = "TouchDeck deck (*.touchdeck.json)|*.touchdeck.json|JSON files (*.json)|*.json|All files (*.*)|*.*";

        Deck deck;
        string path;          // null until the deck has been saved or opened
        bool dirty;
        bool busy;
        int pageIndex;

        readonly GamePadPanel pad = new GamePadPanel();
        readonly ScreenPanel screen = new ScreenPanel();
        readonly ComboBox pageBox = new ComboBox();
        readonly Button prevBtn = new Button();
        readonly Button nextBtn = new Button();
        readonly Button addBtn = new Button();
        readonly Button delBtn = new Button();
        readonly Button editBtn = new Button();
        readonly ToolStripStatusLabel status = new ToolStripStatusLabel();

        public MainForm(string openPath)
        {
            Text = "TouchDeck Designer";
            StartPosition = FormStartPosition.CenterScreen;
            MinimumSize = new System.Drawing.Size(900, 600);
            ClientSize = new System.Drawing.Size(1200, 720);

            var menu = new MenuStrip();
            var fileMenu = new ToolStripMenuItem("&File");
            fileMenu.DropDownItems.Add(Item("&New", Keys.Control | Keys.N, (s, e) => NewDeck()));
            fileMenu.DropDownItems.Add(Item("&Open...", Keys.Control | Keys.O, (s, e) => OpenDialog()));
            fileMenu.DropDownItems.Add(Item("&Save", Keys.Control | Keys.S, (s, e) => Save()));
            fileMenu.DropDownItems.Add(Item("Save &As...", Keys.None, (s, e) => SaveAs()));
            fileMenu.DropDownItems.Add(new ToolStripSeparator());
            fileMenu.DropDownItems.Add(Item("E&xit", Keys.None, (s, e) => Close()));
            menu.Items.Add(fileMenu);
            MainMenuStrip = menu;

            var top = new FlowLayoutPanel
            {
                Dock = DockStyle.Top,
                Height = 44,
                Padding = new Padding(8, 8, 8, 4),
                WrapContents = false
            };
            pageBox.DropDownStyle = ComboBoxStyle.DropDownList;
            pageBox.Width = 180;
            pageBox.SelectedIndexChanged += (s, e) => { if (!busy) { pageIndex = pageBox.SelectedIndex; RefreshAll(); } };
            prevBtn.Text = "< Prev";
            prevBtn.AutoSize = true;
            prevBtn.Click += (s, e) => PrevPage();
            nextBtn.Text = "Next >";
            nextBtn.AutoSize = true;
            nextBtn.Click += (s, e) => NextPage();
            addBtn.Text = "Add page";
            addBtn.AutoSize = true;
            addBtn.Click += (s, e) => AddPage();
            delBtn.Text = "Delete page";
            delBtn.AutoSize = true;
            delBtn.Click += (s, e) => DeletePage();
            editBtn.Text = "Edit page...";
            editBtn.AutoSize = true;
            editBtn.Click += (s, e) => EditPage();
            top.Controls.AddRange(new Control[] { new Label { Text = "Page:", AutoSize = true, Padding = new Padding(0, 4, 0, 0) },
                pageBox, prevBtn, nextBtn, addBtn, delBtn, editBtn });

            var body = new TableLayoutPanel { Dock = DockStyle.Fill, ColumnCount = 2, RowCount = 1, Padding = new Padding(8) };
            body.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 50f));
            body.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 50f));
            body.RowStyles.Add(new RowStyle(SizeType.Percent, 100f));
            pad.Dock = DockStyle.Fill;
            screen.Dock = DockStyle.Fill;
            body.Controls.Add(pad, 0, 0);
            body.Controls.Add(screen, 1, 0);

            var statusStrip = new StatusStrip();
            statusStrip.Items.Add(status);

            pad.Describe = Describe;
            pad.ControlClicked += EditControl;
            pad.LockedClicked += LockedClicked;
            screen.TabClicked += i => { pageIndex = i; RefreshAll(); };
            screen.ContentClicked += EditPage;

            Controls.Add(body);
            Controls.Add(statusStrip);
            Controls.Add(top);
            Controls.Add(menu);

            FormClosing += (s, e) => { if (!ConfirmDiscard()) e.Cancel = true; };

            // Open after the window is shown, so any error dialog has a parent window
            if (openPath != null) Shown += (s2, e2) => OpenDeck(openPath);
            else NewDeck();
        }

        static ToolStripMenuItem Item(string text, Keys shortcut, EventHandler handler)
        {
            var item = new ToolStripMenuItem(text, null, handler);
            if (shortcut != Keys.None) item.ShortcutKeys = shortcut;
            return item;
        }

        void Say(string message)
        {
            status.Text = message;
        }

        void RefreshAll()
        {
            if (deck == null) return;
            if (pageIndex >= deck.Pages.Count) pageIndex = deck.Pages.Count - 1;
            if (pageIndex < 0) pageIndex = 0;

            screen.Deck = deck;
            screen.PageIndex = pageIndex;
            screen.Invalidate();
            pad.Invalidate();

            busy = true;
            pageBox.Items.Clear();
            foreach (Page p in deck.Pages) pageBox.Items.Add(p.Tab);
            pageBox.SelectedIndex = pageIndex;
            busy = false;

            prevBtn.Enabled = pageIndex > 0;
            nextBtn.Enabled = pageIndex < deck.Pages.Count - 1;
            addBtn.Enabled = deck.Pages.Count < Rules.MaxPages;
            delBtn.Enabled = deck.Pages.Count > 1;

            Text = "TouchDeck Designer - " + (path == null ? "Untitled" : Path.GetFileName(path)) + (dirty ? " *" : "");
        }

        void MarkDirty()
        {
            dirty = true;
            RefreshAll();
        }

        bool ConfirmDiscard()
        {
            if (!dirty) return true;
            return MessageBox.Show(this, "Discard unsaved changes?", "TouchDeck Designer",
                MessageBoxButtons.YesNo, MessageBoxIcon.Question) == DialogResult.Yes;
        }

        void NewDeck()
        {
            if (!ConfirmDiscard()) return;
            deck = new Deck { Id = "touchdeck", Name = "New deck" };
            deck.Pages.Add(new Page { Id = "main", Tab = "Main" });
            path = null;
            pageIndex = 0;
            dirty = false;
            RefreshAll();
            Say("New deck. Click a GamePad control to set it, or click the screen to edit the page.");
        }

        void OpenDialog()
        {
            if (!ConfirmDiscard()) return;
            using (var dlg = new OpenFileDialog { Filter = Filter, Title = "Open deck" })
            {
                if (dlg.ShowDialog(this) == DialogResult.OK) OpenDeck(dlg.FileName);
            }
        }

        void OpenDeck(string file)
        {
            try
            {
                Deck loaded = DeckFile.Load(file);
                deck = loaded;
                path = file;
                pageIndex = 0;
                dirty = false;
                RefreshAll();
                Say("Opened " + file);
            }
            catch (Exception ex)
            {
                MessageBox.Show(this, "Could not open the file:\n" + ex.Message, "TouchDeck Designer",
                    MessageBoxButtons.OK, MessageBoxIcon.Error);
            }
        }

        bool Save()
        {
            if (path == null) return SaveAs();
            return WriteTo(path);
        }

        bool SaveAs()
        {
            using (var dlg = new SaveFileDialog { Filter = Filter, Title = "Save deck",
                FileName = path != null ? Path.GetFileName(path) : "deck.touchdeck.json" })
            {
                if (dlg.ShowDialog(this) != DialogResult.OK) return false;
                return WriteTo(dlg.FileName);
            }
        }

        bool WriteTo(string file)
        {
            try
            {
                DeckFile.Save(deck, file);
                path = file;
                dirty = false;
                RefreshAll();
                Say("Saved " + file);
                return true;
            }
            catch (Exception ex)
            {
                MessageBox.Show(this, "Could not save the deck:\n" + ex.Message, "TouchDeck Designer",
                    MessageBoxButtons.OK, MessageBoxIcon.Error);
                return false;
            }
        }

        // Text shown on a GamePad control that has an override.
        string Describe(string control)
        {
            PadOverride o = deck.Gamepad.Find(x => x.Control == control);
            if (o == null) return null;
            switch (o.Type)
            {
                case "key": return "Key " + o.Key;
                case "mouse": return "Mouse " + o.Mouse;
                case "joy_button": return "Joy " + o.JoyButton;
                case "none": return "Nothing";
            }
            return null;
        }

        void EditControl(string control)
        {
            PadOverride current = deck.Gamepad.Find(o => o.Control == control);
            using (var dlg = new OverrideDialog(control, current))
            {
                if (dlg.ShowDialog(this) != DialogResult.OK) return;
                deck.Gamepad.RemoveAll(o => o.Control == control);
                if (dlg.Result != null) deck.Gamepad.Add(dlg.Result);
                MarkDirty();
                Say(OverrideDialog.DisplayName(control) + (dlg.Result == null ? " set to original." : " updated."));
            }
        }

        void LockedClicked(string caption)
        {
            if (caption.StartsWith("L shoulder")) PrevPage();
            else if (caption.StartsWith("R shoulder")) NextPage();
            else Say(caption + " is handled by the Wii U and cannot be changed.");
        }

        void PrevPage()
        {
            if (deck == null || pageIndex <= 0) return;
            pageIndex--;
            RefreshAll();
        }

        void NextPage()
        {
            if (deck == null || pageIndex >= deck.Pages.Count - 1) return;
            pageIndex++;
            RefreshAll();
        }

        void EditPage()
        {
            if (deck == null || deck.Pages.Count == 0) return;
            Page page = deck.Pages[pageIndex];
            using (var dlg = new PageEditorForm(page, deck.InitialPage == page.Id))
            {
                if (dlg.ShowDialog(this) != DialogResult.OK) return;
                page.Tab = dlg.Tab;
                page.Buttons = dlg.Buttons;
                page.Decor = dlg.Decor;
                if (dlg.StartHere) deck.InitialPage = page.Id;
                else if (deck.InitialPage == page.Id) deck.InitialPage = "";
                MarkDirty();
                Say("Page \"" + page.Tab + "\" updated.");
            }
        }

        void AddPage()
        {
            if (deck == null || deck.Pages.Count >= Rules.MaxPages) return;
            var page = new Page { Id = NewPageId(), Tab = "Page " + (deck.Pages.Count + 1) };
            deck.Pages.Add(page);
            pageIndex = deck.Pages.Count - 1;
            dirty = true;
            RefreshAll();
            EditPage();
        }

        string NewPageId()
        {
            for (int i = 1; ; i++)
            {
                string id = "page" + i;
                if (!deck.Pages.Exists(p => p.Id == id)) return id;
            }
        }

        void DeletePage()
        {
            if (deck == null || deck.Pages.Count <= 1) return;
            Page page = deck.Pages[pageIndex];
            if (MessageBox.Show(this, "Delete page \"" + page.Tab + "\" and its buttons?", "TouchDeck Designer",
                MessageBoxButtons.YesNo, MessageBoxIcon.Question) != DialogResult.Yes) return;
            deck.Pages.RemoveAt(pageIndex);
            if (deck.InitialPage == page.Id) deck.InitialPage = "";
            MarkDirty();
        }
    }
}
