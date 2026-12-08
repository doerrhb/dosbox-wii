using System;
using System.IO;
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
            try
            {
                Application.Run(new MainForm(args.Length > 0 ? args[0] : null));
            }
            catch (Exception ex)
            {
                File.WriteAllText(Path.Combine(Path.GetTempPath(), "tdd_error.log"), ex.ToString());
            }
        }
    }
}
