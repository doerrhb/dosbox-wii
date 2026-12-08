using System;
using System.Windows.Forms;

namespace TouchDeckDesigner
{
    internal static class Program
    {
        // Usage: TouchDeckDesigner.exe [deck.touchdeck.json]
        [STAThread]
        static void Main(string[] args)
        {
            Application.SetHighDpiMode(HighDpiMode.SystemAware);
            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);
            Application.Run(new MainForm(args.Length > 0 ? args[0] : null));
        }
    }
}
