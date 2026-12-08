using System;
using System.Collections.Generic;
using System.Windows.Forms;

namespace TouchDeckDesigner
{
    // Sets what one physical GamePad control sends while this deck is active.
    // Result == null with DialogResult.OK means "Keep original" (override removed).
    public class OverrideDialog : Form
    {
        static readonly string[] TypeNames =
        {
            "Keep original", "Keyboard key", "Joystick button", "Mouse button", "Nothing (blocked)"
        };

        static readonly Dictionary<string, string> Names = new Dictionary<string, string>
        {
            { "a", "A" }, { "b", "B" }, { "x", "X" }, { "y", "Y" },
            { "zl", "ZL" }, { "zr", "ZR" }, { "plus", "+" }, { "minus", "-" },
            { "thumb_l", "Left stick" }, { "thumb_r", "Right stick" },
            { "up", "D-pad Up" }, { "down", "D-pad Down" }, { "left", "D-pad Left" }, { "right", "D-pad Right" }
        };

        readonly string control;
        readonly ComboBox type = new ComboBox();
        readonly ComboBox key = new ComboBox();
        readonly NumericUpDown joy = new NumericUpDown();
        readonly ComboBox mouse = new ComboBox();
        readonly Label valueLabel = new Label();

        public PadOverride Result;

        public static string DisplayName(string control)
        {
            string name;
            return Names.TryGetValue(control, out name) ? name : control;
        }

        public OverrideDialog(string control, PadOverride current)
        {
            this.control = control;
            Text = "GamePad: " + DisplayName(control);
            FormBorderStyle = FormBorderStyle.FixedDialog;
            MaximizeBox = false;
            MinimizeBox = false;
            StartPosition = FormStartPosition.CenterParent;
            ClientSize = new System.Drawing.Size(390, 230);

            var info = new Label();
            info.Text = "Choose what the " + DisplayName(control) + " control sends while this deck is loaded. " +
                        "Keep original leaves the control as it is.";
            info.Location = new System.Drawing.Point(12, 12);
            info.Size = new System.Drawing.Size(366, 36);

            var sends = new Label { Text = "Sends:", Location = new System.Drawing.Point(12, 60), AutoSize = true };

            type.DropDownStyle = ComboBoxStyle.DropDownList;
            type.Items.AddRange(TypeNames);
            type.Location = new System.Drawing.Point(110, 56);
            type.Size = new System.Drawing.Size(260, 23);
            type.SelectedIndexChanged += (s, e) => UpdateVisible();

            valueLabel.Location = new System.Drawing.Point(12, 98);
            valueLabel.AutoSize = true;

            key.DropDownStyle = ComboBoxStyle.DropDownList;
            key.Items.AddRange(Rules.Keys);
            key.Location = new System.Drawing.Point(110, 94);
            key.Size = new System.Drawing.Size(180, 23);

            joy.Minimum = 1;
            joy.Maximum = 4;
            joy.Location = new System.Drawing.Point(110, 94);
            joy.Size = new System.Drawing.Size(80, 23);

            mouse.DropDownStyle = ComboBoxStyle.DropDownList;
            mouse.Items.AddRange(Rules.MouseButtons);
            mouse.Location = new System.Drawing.Point(110, 94);
            mouse.Size = new System.Drawing.Size(120, 23);

            var ok = new Button { Text = "OK", Location = new System.Drawing.Point(200, 186), Size = new System.Drawing.Size(80, 28) };
            var cancel = new Button { Text = "Cancel", Location = new System.Drawing.Point(290, 186), Size = new System.Drawing.Size(80, 28) };
            ok.Click += (s, e) => { Result = Build(); DialogResult = DialogResult.OK; };
            cancel.Click += (s, e) => { DialogResult = DialogResult.Cancel; };
            AcceptButton = ok;
            CancelButton = cancel;

            Controls.AddRange(new Control[] { info, sends, type, valueLabel, key, joy, mouse, ok, cancel });

            // Fill in the current override.
            key.SelectedIndex = 0;
            mouse.SelectedIndex = 0;
            joy.Value = 1;
            type.SelectedIndex = 0;
            if (current != null)
            {
                if (current.Type == "key")
                {
                    type.SelectedIndex = 1;
                    if (key.Items.Contains(current.Key)) key.SelectedItem = current.Key;
                }
                else if (current.Type == "joy_button")
                {
                    type.SelectedIndex = 2;
                    joy.Value = Math.Max(1, Math.Min(4, current.JoyButton));
                }
                else if (current.Type == "mouse")
                {
                    type.SelectedIndex = 3;
                    if (mouse.Items.Contains(current.Mouse)) mouse.SelectedItem = current.Mouse;
                }
                else if (current.Type == "none")
                {
                    type.SelectedIndex = 4;
                }
            }
            UpdateVisible();
        }

        void UpdateVisible()
        {
            int i = type.SelectedIndex;
            key.Visible = i == 1;
            joy.Visible = i == 2;
            mouse.Visible = i == 3;
            valueLabel.Visible = i == 1 || i == 2 || i == 3;
            valueLabel.Text = i == 1 ? "Key:" : i == 2 ? "Joystick button (1-4):" : "Mouse button:";
        }

        PadOverride Build()
        {
            switch (type.SelectedIndex)
            {
                case 1:
                    return new PadOverride { Control = control, Type = "key", Key = (string)key.SelectedItem };
                case 2:
                    return new PadOverride { Control = control, Type = "joy_button", JoyButton = (int)joy.Value };
                case 3:
                    return new PadOverride { Control = control, Type = "mouse", Mouse = (string)mouse.SelectedItem };
                case 4:
                    return new PadOverride { Control = control, Type = "none" };
                default:
                    return null;
            }
        }
    }
}
