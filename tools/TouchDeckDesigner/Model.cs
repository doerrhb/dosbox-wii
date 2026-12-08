using System;
using System.Collections.Generic;

namespace TouchDeckDesigner
{
    // Mirrors source/touchdeck/TouchDeckModel.h. Field names match the .touchdeck.json schema.
    public class PadButton
    {
        public string Id = "";
        public string Label = "";
        public float X, Y, W, H;
        public string Key = "Enter";          // DOS key name for key actions
        public List<string> Modifiers = new List<string>();
        public int JoyButton;                 // > 0 for joy_button actions (kept on round trip)
        public string Activation = "tap";     // tap | hold | repeat
        public int RepeatDelayMs = 400;
        public int RepeatIntervalMs = 120;

        public bool IsJoy { get { return JoyButton > 0; } }

        public PadButton Clone()
        {
            PadButton b = (PadButton)MemberwiseClone();
            b.Modifiers = new List<string>(Modifiers);
            return b;
        }
    }

    // Passive artwork under the buttons. Type: divider | label
    public class Decor
    {
        public string Type = "divider";
        public string Text = "";
        public float X, Y, W, H;

        public bool IsLabel { get { return Type == "label"; } }

        public Decor Clone()
        {
            return (Decor)MemberwiseClone();
        }
    }

    public class Page
    {
        public string Id = "";
        public string Tab = "";
        public List<PadButton> Buttons = new List<PadButton>();
        public List<Decor> Decor = new List<Decor>();
    }

    // One overridden GamePad control. Type: key | mouse | joy_button | none
    public class PadOverride
    {
        public string Control = "";
        public string Type = "key";
        public string Key = "";
        public string Mouse = "left";
        public int JoyButton = 1;
    }

    public class Deck
    {
        public string Id = "";
        public string Name = "";
        public bool Enabled = true;
        public string InputMode = "touchdeck";
        public string InitialPage = "";
        public List<Page> Pages = new List<Page>();
        public List<PadOverride> Gamepad = new List<PadOverride>();

        public Page FindPage(string id)
        {
            foreach (Page p in Pages) if (p.Id == id) return p;
            return null;
        }
    }

    public static class Rules
    {
        public const int SchemaVersion = 1;
        public const int MaxPages = 8;
        public const int MaxButtons = 64;
        public const int MaxDecor = 32;
        public const int MaxDecorText = 80;
        public const float TabStrip = 0.12f;
        const float Edge = 1e-4f;

        public static readonly string[] PadControls = {
            "a", "b", "x", "y", "zl", "zr", "plus", "minus",
            "thumb_l", "thumb_r", "up", "down", "left", "right" };

        public static readonly string[] Activations = { "tap", "hold", "repeat" };
        public static readonly string[] MouseButtons = { "left", "right", "middle" };

        public static readonly string[] Keys = BuildKeys();

        static string[] BuildKeys()
        {
            var list = new List<string>();
            for (char c = 'A'; c <= 'Z'; c++) list.Add(c.ToString());
            for (char c = '0'; c <= '9'; c++) list.Add(c.ToString());
            foreach (char c in "+-=[]\\;',./`") list.Add(c.ToString());
            list.AddRange(new string[] {
                "Enter", "Esc", "Space", "Tab", "Backspace", "Up", "Down", "Left", "Right",
                "Home", "End", "PageUp", "PageDown", "Insert", "Delete",
                "Shift", "Ctrl", "Alt",
                "F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10", "F11", "F12",
                "KP /", "KP *", "KP -", "KP +", "KP Enter", "KP .", "KP 0", "KP 1", "KP 2",
                "KP 3", "KP 4", "KP 5", "KP 6", "KP 7", "KP 8", "KP 9" });
            return list.ToArray();
        }

        public static bool IsKnownKey(string k)
        {
            return Array.IndexOf(Keys, k) >= 0;
        }

        public static bool ValidId(string id)
        {
            if (string.IsNullOrEmpty(id) || id.Length > 64) return false;
            foreach (char c in id)
                if (!(char.IsAsciiLetterOrDigit(c) || c == '-' || c == '_')) return false;
            return true;
        }

        static bool Overlaps(PadButton a, PadButton b)
        {
            return a.X < b.X + b.W - Edge && b.X < a.X + a.W - Edge &&
                   a.Y < b.Y + b.H - Edge && b.Y < a.Y + a.H - Edge;
        }

        // Returns the first problem found, or null when the deck will load in the runtime.
        public static string Validate(Deck d)
        {
            if (!ValidId(d.Id)) return "Deck id must be 1-64 letters, digits, '-' or '_'.";
            if (d.Pages.Count < 1 || d.Pages.Count > MaxPages) return "A deck needs 1 to 8 pages.";

            var pageIds = new HashSet<string>();
            foreach (Page p in d.Pages)
            {
                if (!ValidId(p.Id)) return "Page id \"" + p.Id + "\" must be 1-64 letters, digits, '-' or '_'.";
                if (!pageIds.Add(p.Id)) return "Duplicate page id \"" + p.Id + "\".";
                if (string.IsNullOrWhiteSpace(p.Tab)) return "Page \"" + p.Id + "\" needs a tab name.";
                if (p.Buttons.Count > MaxButtons) return "Page \"" + p.Tab + "\" has more than 64 buttons.";
                if (p.Decor.Count > MaxDecor) return "Page \"" + p.Tab + "\" has more than 32 decor items.";
                foreach (Decor dc in p.Decor)
                {
                    string dwhere = "Page \"" + p.Tab + "\", decor: ";
                    if (dc.Type != "divider" && dc.Type != "label") return dwhere + "type must be divider or label.";
                    if (dc.Text != null && dc.Text.Length > MaxDecorText) return dwhere + "text is longer than 80 characters.";
                    if (dc.IsLabel && string.IsNullOrEmpty(dc.Text)) return dwhere + "a label needs text.";
                    if (dc.W <= 0 || dc.H <= 0) return dwhere + "width and height must be above 0.";
                    if (dc.X < -Edge || dc.Y < TabStrip - Edge) return dwhere + "must start at x >= 0 and below the tab strip.";
                    if (dc.X + dc.W > 1 + Edge || dc.Y + dc.H > 1 + Edge) return dwhere + "must stay within the panel.";
                }

                var btnIds = new HashSet<string>();
                for (int i = 0; i < p.Buttons.Count; i++)
                {
                    PadButton b = p.Buttons[i];
                    string where = "Page \"" + p.Tab + "\", button \"" + b.Id + "\": ";
                    if (!ValidId(b.Id)) return where + "id must be 1-64 letters, digits, '-' or '_'.";
                    if (!btnIds.Add(b.Id)) return where + "duplicate button id.";
                    if (b.W <= 0 || b.H <= 0) return where + "width and height must be above 0.";
                    if (b.X < -Edge || b.Y < TabStrip - Edge) return where + "must start at x >= 0 and below the tab strip.";
                    if (b.X + b.W > 1 + Edge || b.Y + b.H > 1 + Edge) return where + "must stay within the panel.";
                    for (int j = 0; j < i; j++)
                        if (Overlaps(p.Buttons[j], b)) return where + "overlaps another button.";
                    if (b.IsJoy)
                    {
                        if (b.JoyButton < 1 || b.JoyButton > 8) return where + "joystick button must be 1 to 8.";
                    }
                    else if (!IsKnownKey(b.Key)) return where + "unknown key \"" + b.Key + "\".";
                    if (Array.IndexOf(Activations, b.Activation) < 0) return where + "bad activation.";
                    if (b.RepeatDelayMs < 0 || b.RepeatDelayMs > 5000) return where + "repeat delay must be 0-5000 ms.";
                    if (b.RepeatIntervalMs < 20 || b.RepeatIntervalMs > 5000) return where + "repeat interval must be 20-5000 ms.";
                }
            }

            if (d.InitialPage != "" && d.FindPage(d.InitialPage) == null)
                return "Initial page \"" + d.InitialPage + "\" is not a page.";

            var seen = new HashSet<string>();
            foreach (PadOverride o in d.Gamepad)
            {
                if (Array.IndexOf(PadControls, o.Control) < 0) return "GamePad control \"" + o.Control + "\" cannot be changed.";
                if (!seen.Add(o.Control)) return "GamePad control \"" + o.Control + "\" appears twice.";
                if (o.Type == "key" && !IsKnownKey(o.Key)) return "GamePad " + o.Control + ": unknown key \"" + o.Key + "\".";
                if (o.Type == "mouse" && Array.IndexOf(MouseButtons, o.Mouse) < 0) return "GamePad " + o.Control + ": bad mouse button.";
                if (o.Type == "joy_button" && (o.JoyButton < 1 || o.JoyButton > 4)) return "GamePad " + o.Control + ": joystick button must be 1 to 4.";
                if (o.Type != "key" && o.Type != "mouse" && o.Type != "joy_button" && o.Type != "none")
                    return "GamePad " + o.Control + ": bad target type.";
            }
            return null;
        }
    }
}
