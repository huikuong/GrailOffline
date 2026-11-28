using System;
using System.Diagnostics;
using System.IO;
using System.Windows.Forms;

internal static class Launcher
{
    [STAThread]
    private static void Main()
    {
        var folder = AppDomain.CurrentDomain.BaseDirectory;
        var script = Path.Combine(folder, "simulator", "server.mjs");
        if (!File.Exists(script))
        {
            MessageBox.Show("找不到 simulator\\server.mjs。请保留程序目录结构。", "星杯单机对战");
            return;
        }

        var locations = new[] { Path.Combine(folder, "runtime", "node.exe"), @"D:\nodejs\node.exe", "node.exe" };
        foreach (var location in locations)
        {
            if (Path.IsPathRooted(location) && !File.Exists(location)) continue;
            var start = new ProcessStartInfo
            {
                FileName = location,
                Arguments = "\"" + script + "\"",
                WorkingDirectory = folder,
                UseShellExecute = false,
                CreateNoWindow = true,
            };
            try
            {
                using (Process.Start(start)) { }
                return;
            }
            catch (System.ComponentModel.Win32Exception) { }
        }
        MessageBox.Show("找不到 Node.js。请检查 D:\\nodejs\\node.exe 或系统 PATH。", "星杯单机对战");
    }
}
