using System;
using System.IO;
using System.Text;
using System.Threading;

internal static class SmokeRefresh {
    static int Main(string[] args) {
        if (args.Length != 1 || args[0] != "refresh") return 2;
        var root = Environment.GetEnvironmentVariable("KRILL_SMOKE_REFRESH_DIR");
        var mode = Environment.GetEnvironmentVariable("KRILL_SMOKE_REFRESH_MODE");
        if (!Directory.Exists(root) || (mode != "auto" && mode != "manual")) return 3;
        var seeded = Path.Combine(root, "seeded");
        bool first = !File.Exists(seeded);
        if (first) {
            File.WriteAllText(seeded, "");
        } else {
            File.WriteAllText(Path.Combine(root, "pending"), "");
            var release = Path.Combine(root, "release");
            for (int i = 0; i < 400 && !File.Exists(release); ++i) Thread.Sleep(25);
            if (!File.Exists(release)) return 4;
        }
        string reply = first
            ? (mode == "auto" ? "1" : "300") + " 0 0\n$23 / $60\tReset on January 31\nold tooltip"
            : "300 0 0\n$24 / $60\tReset on February 1\nnew tooltip";
        var bytes = Encoding.UTF8.GetBytes(reply);
        using (var stdout = Console.OpenStandardOutput()) stdout.Write(bytes, 0, bytes.Length);
        return 0;
    }
}
