using System;
using System.IO;
using System.Text;

internal static class SmokeCooldown {
    static int Main(string[] args) {
        string marker = Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "smoke-account-changed");
        if (args.Length != 1) return 2;
        if (args[0] == "options") {
            File.WriteAllText(marker, "synthetic account changed");
            return 1; // Same status as the real helper after successful login or clear.
        }
        if (args[0] != "refresh") return 2;
        byte[] data = Encoding.UTF8.GetBytes(File.Exists(marker)
            ? "300\t0\t0\nnew account\nfixture"
            : "3600\t0\t3600\nrate limited\nfixture");
        using (var stdout = Console.OpenStandardOutput()) stdout.Write(data, 0, data.Length);
        return 0;
    }
}
