using System;
using System.Diagnostics;
using System.IO;
using System.Security.Cryptography;
using System.Text;
using System.Threading.Tasks;
using System.Web.Script.Serialization;
using System.Windows.Forms;
using System.Drawing;
using Microsoft.Win32;

internal static class KrillClient {
    static readonly Encoding Utf8 = new UTF8Encoding(false, true);
    static readonly string TokenPath = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "KrillUsage", "TrafficMonitor", "session.dat");

    static string Worker(object request) {
        string node = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ProgramFiles), "nodejs", "node.exe");
        var start = new ProcessStartInfo(node, "worker.cjs") {
            WorkingDirectory = AppDomain.CurrentDomain.BaseDirectory, UseShellExecute = false, CreateNoWindow = true,
            RedirectStandardInput = true, RedirectStandardOutput = true, StandardOutputEncoding = Utf8
        };
        start.EnvironmentVariables.Remove("NODE_OPTIONS");
        start.EnvironmentVariables.Remove("NODE_PATH");
        start.EnvironmentVariables.Remove("NODE_TLS_REJECT_UNAUTHORIZED");
        using (var p = Process.Start(start)) {
            var output = p.StandardOutput.ReadToEndAsync();
            byte[] input = Utf8.GetBytes(new JavaScriptSerializer().Serialize(request));
            using (var pipe = p.StandardInput.BaseStream) pipe.Write(input, 0, input.Length);
            Array.Clear(input, 0, input.Length);
            if (!p.WaitForExit(20000)) { p.Kill(); throw new TimeoutException(); }
            if (p.ExitCode != 0) throw new InvalidOperationException();
            return output.GetAwaiter().GetResult();
        }
    }

    static void Save(string token) {
        if (String.IsNullOrWhiteSpace(token)) throw new InvalidDataException();
        Directory.CreateDirectory(Path.GetDirectoryName(TokenPath));
        byte[] encrypted = ProtectedData.Protect(Utf8.GetBytes(token), null, DataProtectionScope.CurrentUser);
        string temp = TokenPath + "." + Guid.NewGuid().ToString("N");
        try {
            File.WriteAllBytes(temp, encrypted);
            if (File.Exists(TokenPath)) File.Replace(temp, TokenPath, null);
            else File.Move(temp, TokenPath);
        } finally { File.Delete(temp); }
    }

    static string Refresh() {
        if (!File.Exists(TokenPath)) return "300\t0\t0\n请登录\n打开 Krill Usage 插件选项以登录账户。";
        byte[] bytes = ProtectedData.Unprotect(File.ReadAllBytes(TokenPath), null, DataProtectionScope.CurrentUser);
        try { return Worker(new { action = "refresh", jwt = Utf8.GetString(bytes) }); }
        finally { Array.Clear(bytes, 0, bytes.Length); }
    }

    static int Options() {
        Application.EnableVisualStyles();
        using (var form = new Form()) {
            form.Text = "Krill Usage · TrafficMonitor";
            form.AutoScaleMode = AutoScaleMode.Font;
            form.StartPosition = FormStartPosition.CenterScreen;
            form.FormBorderStyle = FormBorderStyle.FixedDialog;
            form.MinimizeBox = form.MaximizeBox = false;
            var panel = new FlowLayoutPanel { FlowDirection = FlowDirection.TopDown, WrapContents = false, AutoSize = true, Padding = new Padding(12) };
            const string displayKey = @"HKEY_CURRENT_USER\Software\KrillUsage\TrafficMonitor";
            var display = new ComboBox { DropDownStyle = ComboBoxStyle.DropDownList, Width = 320 };
            display.Items.AddRange(new object[] { "套餐重置日期（Reset on Dec 7）", "距套餐重置（Reset in 1d 01h）" });
            display.SelectedIndex = Object.Equals(Registry.GetValue(displayKey, "Countdown", 0), 1) ? 1 : 0;
            var apply = new Button { Text = "保存显示设置", AutoSize = true };
            var mode = new ComboBox { DropDownStyle = ComboBoxStyle.DropDownList, Width = 320 };
            mode.Items.AddRange(new object[] { "邮箱和密码登录", "输入 JWT" });
            var account = new TextBox { Width = 320, MaxLength = 320 };
            var secret = new TextBox { Width = 320, UseSystemPasswordChar = true };
            var emailLabel = new Label { Text = "Krill 邮箱", AutoSize = true };
            var secretLabel = new Label { AutoSize = true };
            var status = new Label { Text = "登录后仅保存 JWT，使用当前 Windows 账户加密。", AutoSize = true, MaximumSize = new Size(320, 0) };
            var save = new Button { Text = "登录", AutoSize = true };
            var clear = new Button { Text = "清除本地登录", AutoSize = true };
            var buttons = new FlowLayoutPanel { AutoSize = true };
            buttons.Controls.AddRange(new Control[] { save, clear });
            panel.Controls.AddRange(new Control[] {
                new Label { Text = "第二行显示", AutoSize = true }, display, apply,
                new Label { Text = "账户", AutoSize = true, Margin = new Padding(3, 12, 3, 0) }, mode, emailLabel, account, secretLabel, secret, status, buttons });
            form.Controls.Add(panel);
            form.AutoSize = true;
            form.AutoSizeMode = AutoSizeMode.GrowAndShrink;
            mode.SelectedIndexChanged += delegate {
                bool login = mode.SelectedIndex == 0;
                account.Visible = emailLabel.Visible = login;
                secretLabel.Text = login ? "密码" : "krill_jwt";
                secret.Clear();
                secret.MaxLength = login ? 4096 : 16384;
                save.Text = login ? "登录" : "保存 JWT";
            };
            mode.SelectedIndex = 0;
            bool busy = false;
            int result = 0;
            form.FormClosing += delegate(object sender, FormClosingEventArgs e) { if (busy && e.CloseReason == CloseReason.UserClosing) e.Cancel = true; };
            apply.Click += delegate {
                try {
                    Registry.SetValue(displayKey, "Countdown", display.SelectedIndex, RegistryValueKind.DWord);
                    form.Close();
                } catch { status.Text = "无法保存显示设置。"; }
            };
            save.Click += async delegate {
                bool login = mode.SelectedIndex == 0;
                if (secret.Text.Length == 0 || (login && String.IsNullOrWhiteSpace(account.Text))) { status.Text = "请填完账户信息。"; return; }
                object request = login ? (object)new { action = "login", email = account.Text.Trim(), password = secret.Text } : new { action = "save", jwt = secret.Text };
                busy = true;
                panel.Enabled = false;
                status.Text = "正在保存登录信息…";
                try { await Task.Run(delegate { Save(Worker(request)); }); result = 1; }
                catch { status.Text = "保存失败。请检查 Node.js 安装、网络和凭据；需要额外验证时可改用 JWT。"; }
                finally { busy = false; panel.Enabled = true; }
                if (result == 1) form.Close();
            };
            clear.Click += delegate {
                if (MessageBox.Show(form, "清除 TrafficMonitor 的本地登录？", form.Text, MessageBoxButtons.YesNo) != DialogResult.Yes) return;
                try { File.Delete(TokenPath); result = 1; form.Close(); }
                catch (DirectoryNotFoundException) { result = 1; form.Close(); }
                catch { status.Text = "无法清除本地登录。"; }
            };
            Application.Run(form);
            return result;
        }
    }

    [STAThread] static int Main(string[] args) {
        try {
            if (args.Length == 1 && args[0] == "options") return Options();
            if (args.Length != 1 || args[0] != "refresh") return 2;
            byte[] data = Utf8.GetBytes(Refresh());
            using (var output = Console.OpenStandardOutput()) output.Write(data, 0, data.Length);
            return 0;
        } catch { return 2; }
    }
}
