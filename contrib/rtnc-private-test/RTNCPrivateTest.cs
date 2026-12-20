// RTNC private-test launcher candidate 0.1. MIT; see COPYING in the RTNC repository.
// Build with the Windows .NET Framework C# compiler; C# 5 compatible.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.Net.NetworkInformation;
using System.Text;
using System.Threading;
using System.Threading.Tasks;
using System.Web.Script.Serialization;
using System.Windows.Forms;

namespace RTNCPrivateTest
{
    internal static class Program
    {
        [STAThread]
        private static void Main()
        {
            bool first;
            using (var mutex = new Mutex(true, "Local\\RTNCPrivateTestLauncherCandidate01", out first))
            {
                if (!first) { MessageBox.Show("RTNC Private Test is already open."); return; }
                Application.EnableVisualStyles();
                Application.SetCompatibleTextRenderingDefault(false);
                Application.Run(new Launcher());
            }
        }
    }

    internal sealed class Launcher : Form
    {
        private const int RpcPort = 19473;
        private const string Peer = "100.74.235.28:19444";
        private const string Genesis = "4ded3e7c7bba73c836de56d27a3518174be9561b02574d6b11beaa76c1e42ff8";
        private const string MarkerText = "RTNC private monetary test; launcher candidate 0.1\n";
        private readonly string root = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "RTNC", "PrivateTestCandidate01");
        private readonly string bin = Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "bin");
        private readonly Label state = new Label();
        private readonly TextBox detail = new TextBox();
        private readonly Button start = new Button();
        private readonly Button stop = new Button();
        private readonly Button check = new Button();
        private readonly Button export = new Button();
        private readonly System.Windows.Forms.Timer timer = new System.Windows.Forms.Timer();
        private bool busy;
        private bool allowClose;

        public Launcher()
        {
            Text = "RTNC Private Test - Candidate 0.1";
            ClientSize = new Size(680, 385);
            MinimumSize = MaximumSize = Size;
            MaximizeBox = false;
            StartPosition = FormStartPosition.CenterScreen;
            Font = new Font("Segoe UI", 10);
            var heading = new Label { Text = "RTNC private network test", Location = new Point(20, 15), Size = new Size(620, 30), Font = new Font("Segoe UI", 16, FontStyle.Bold) };
            var note = new Label { Text = "Test coins only. This candidate runs a validation node; automatic mining is not included.", Location = new Point(20, 53), Size = new Size(640, 42) };
            state.Text = "Checking node..."; state.Location = new Point(20, 100); state.Size = new Size(640, 30);
            state.Font = new Font("Segoe UI", 12, FontStyle.Bold);
            Button[] buttons = { start, stop, check, export };
            string[] labels = { "Start", "Stop", "Check status", "Export diagnostics" };
            for (int i = 0; i < buttons.Length; i++)
            { buttons[i].Text = labels[i]; buttons[i].Location = new Point(20 + 160 * i, 140); buttons[i].Size = new Size(150, 38); Controls.Add(buttons[i]); }
            detail.Location = new Point(20, 195); detail.Size = new Size(640, 125); detail.Multiline = true; detail.ReadOnly = true; detail.ScrollBars = ScrollBars.Vertical;
            var help = new LinkLabel { Text = "Install or sign in to Tailscale", Location = new Point(20, 340), Size = new Size(300, 25) };
            help.LinkClicked += delegate { try { Process.Start("https://tailscale.com/download/windows"); } catch (Exception e) { MessageBox.Show(e.Message); } };
            Controls.AddRange(new Control[] { heading, note, state, detail, help });
            start.Click += async delegate { await RunAction(StartNode); };
            stop.Click += async delegate { await RunAction(StopNode); };
            check.Click += async delegate { await RunAction(ReadStatus); };
            export.Click += delegate { ExportDiagnostics(); };
            timer.Interval = 10000;
            timer.Tick += async delegate { if (!busy) await RunAction(ReadStatus); };
            Shown += async delegate { await RunAction(ReadStatus); timer.Start(); };
            FormClosing += async delegate(object sender, FormClosingEventArgs e)
            {
                if (allowClose) return;
                e.Cancel = true;
                if (busy) { MessageBox.Show("Please wait for the current operation to finish."); return; }
                var answer = MessageBox.Show("Stop this test node and close the launcher?", "Close RTNC Private Test", MessageBoxButtons.YesNo);
                if (answer != DialogResult.Yes) return;
                timer.Stop();
                bool ok = await RunAction(StopNode);
                if (ok) { allowClose = true; Close(); } else timer.Start();
            };
        }

        private async Task<bool> RunAction(Func<string[]> action)
        {
            if (busy) return false;
            busy = true;
            start.Enabled = stop.Enabled = check.Enabled = export.Enabled = false;
            try
            {
                string[] result = await Task.Run(action);
                state.Text = result[0]; detail.Text = result[1];
                return true;
            }
            catch (Exception e)
            {
                state.Text = "Needs attention";
                detail.Text = e.Message;
                return false;
            }
            finally { busy = false; start.Enabled = stop.Enabled = check.Enabled = export.Enabled = true; }
        }

        private string ConfigPath { get { return Path.Combine(root, "launcher.conf"); } }
        private string CookiePath { get { return Path.Combine(root, "regtest", ".cookie"); } }
        private void CheckDirectory()
        {
            if (!Directory.Exists(root)) throw new InvalidOperationException("Node is not configured. Click Start.");
            string marker = Path.Combine(root, "launcher-profile.txt");
            if (!File.Exists(marker) || File.ReadAllText(marker) != MarkerText)
                throw new InvalidOperationException("The test folder has an unexpected identity. Keep its contents and ask the test coordinator for help.");
            if (!File.Exists(ConfigPath) || File.ReadAllText(ConfigPath) != "# Managed private-test configuration\n")
                throw new InvalidOperationException("The managed test configuration changed. Ask the test coordinator for help.");
        }

        private void CreateDirectory()
        {
            if (!Directory.Exists(root))
            {
                Directory.CreateDirectory(root);
                File.WriteAllText(Path.Combine(root, "launcher-profile.txt"), MarkerText);
                File.WriteAllText(ConfigPath, "# Managed private-test configuration\n");
            }
            CheckDirectory();
        }

        private static string Quote(string value)
        {
            if (value.IndexOf('"') >= 0 || value.EndsWith("\\")) throw new ArgumentException("Unsupported path characters.");
            return "\"" + value + "\"";
        }

        private string RpcArgs
        {
            get { return "-datadir=" + Quote(root) + " -conf=" + Quote(ConfigPath) + " -rpccookiefile=" + Quote(CookiePath) + " -regtest -rpcconnect=127.0.0.1 -rpcport=" + RpcPort + " "; }
        }

        private string Rpc(string command)
        {
            CheckDirectory();
            var info = new ProcessStartInfo(Path.Combine(bin, "rtnc-cli.exe"), RpcArgs + command);
            info.UseShellExecute = false; info.CreateNoWindow = true;
            info.RedirectStandardOutput = true; info.RedirectStandardError = true;
            using (Process p = Process.Start(info))
            {
                Task<string> stdout = p.StandardOutput.ReadToEndAsync();
                Task<string> stderr = p.StandardError.ReadToEndAsync();
                if (!p.WaitForExit(15000))
                {
                    // Only the launcher-owned, read-only CLI child is terminated.
                    p.Kill(); p.WaitForExit();
                    throw new InvalidOperationException("The local node did not answer within 15 seconds. Check status again shortly.");
                }
                string output = stdout.Result; string error = stderr.Result;
                if (p.ExitCode != 0) throw new InvalidOperationException(error.Trim());
                return output.Trim();
            }
        }

        private static Dictionary<string, object> Json(string text)
        { return new JavaScriptSerializer().Deserialize<Dictionary<string, object>>(text); }
        private Dictionary<string, object> CheckedChain()
        {
            var chain = Json(Rpc("getblockchaininfo"));
            if ((string)chain["chain"] != "regtest" || Rpc("getblockhash 0").Trim('"') != Genesis)
                throw new InvalidOperationException("Unexpected chain identity. Stop here and contact the test coordinator.");
            return chain;
        }

        private string[] ReadStatus()
        {
            if (!Directory.Exists(root)) return new[] { "Stopped", "Click Start to create a separate private-test node.\r\nInstall Tailscale and join the coordinator's private network first." };
            CheckDirectory();
            if (!File.Exists(CookiePath)) return new[] { "Stopped or starting", "Click Start if the node is stopped. If it is starting, wait and check again." };
            var chain = CheckedChain();
            int peers = Convert.ToInt32(Rpc("getconnectioncount"));
            long height = Convert.ToInt64(chain["blocks"]);
            bool syncing = Convert.ToBoolean(chain["initialblockdownload"]) || Convert.ToInt64(chain["headers"]) > height;
            string label = peers == 0 ? "Waiting for test peer" : syncing ? "Syncing" : "Connected";
            return new[] { label, "Block height: " + height + "\r\nConnected peers: " + peers + "\r\n" + (peers == 0 ? "Check that Tailscale is signed in. The coordinator's node must also be online." : "Private-test node is responding. This status does not certify network-wide agreement.") };
        }

        private string[] StartNode()
        {
            if (!File.Exists(Path.Combine(bin, "rtncd.exe")) || !File.Exists(Path.Combine(bin, "rtnc-cli.exe")))
                throw new InvalidOperationException("RTNC program files are missing. Restore the complete candidate package.");
            CreateDirectory();
            if (File.Exists(CookiePath))
            {
                // If existing credentials cannot be checked, stop instead of starting blindly.
                CheckedChain();
                return ReadStatus();
            }
            foreach (var endpoint in IPGlobalProperties.GetIPGlobalProperties().GetActiveTcpListeners())
                if (endpoint.Port == RpcPort) throw new InvalidOperationException("The test RPC port is already occupied. Contact the coordinator; do not stop other programs.");
            string args = "-datadir=" + Quote(root) + " -conf=" + Quote(ConfigPath) + " -rpccookiefile=" + Quote(CookiePath) +
                " -regtest -rtncmonetarytest=1 -server=1 -disablewallet=1 -persistmempool=0 -listen=0 -listenonion=0" +
                " -dnsseed=0 -fixedseeds=0 -discover=0 -connect=" + Peer + " -printtoconsole=0" +
                " -rpcbind=127.0.0.1 -rpcallowip=127.0.0.1 -rpcport=" + RpcPort;
            var info = new ProcessStartInfo(Path.Combine(bin, "rtncd.exe"), args);
            info.UseShellExecute = false; info.CreateNoWindow = true;
            using (Process child = Process.Start(info))
            {
                string last = "Waiting for local RPC.";
                for (int i = 0; i < 30; i++)
                {
                    if (child.HasExited) throw new InvalidOperationException("The test node exited during startup. Exit code: " + child.ExitCode + ". Logs are retained in the dedicated test folder.");
                    try { return ReadStatusAfterCookie(); } catch (Exception e) { last = e.Message; }
                    Thread.Sleep(1000);
                }
                throw new InvalidOperationException("Startup is taking longer than expected. The node has been left running; use Check status.\r\n" + last);
            }
        }
        private string[] ReadStatusAfterCookie()
        {
            if (!File.Exists(CookiePath)) throw new InvalidOperationException("Waiting for startup credentials.");
            return ReadStatus();
        }

        private string[] StopNode()
        {
            if (!Directory.Exists(root)) return new[] { "Stopped", "No private-test node has been configured." };
            CheckDirectory();
            if (!File.Exists(CookiePath))
            {
                foreach (var endpoint in IPGlobalProperties.GetIPGlobalProperties().GetActiveTcpListeners())
                    if (endpoint.Port == RpcPort) throw new InvalidOperationException("A process is using the test port but its credentials are unavailable. Wait for startup or contact the coordinator.");
                return new[] { "Stopped", "No active RPC credentials or listener. Test data is preserved." };
            }
            CheckedChain();
            Rpc("stop");
            for (int i = 0; i < 60; i++)
            {
                if (!File.Exists(CookiePath))
                {
                    // Require the node's completed-shutdown log, not cookie deletion alone.
                    string log = Path.Combine(root, "regtest", "debug.log");
                    string tail = ReadLogTail(log);
                    if (tail.TrimEnd().EndsWith("Shutdown done"))
                        return new[] { "Stopped", "Orderly shutdown completed. Test data is preserved." };
                }
                Thread.Sleep(1000);
            }
            throw new InvalidOperationException("Shutdown has not been confirmed. Leave the launcher open and check again. The daemon has not been force-stopped.");
        }

        private static string ReadLogTail(string path)
        {
            if (!File.Exists(path)) return "";
            using (var file = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete))
            {
                file.Seek(Math.Max(0, file.Length - 8192), SeekOrigin.Begin);
                using (var reader = new StreamReader(file)) return reader.ReadToEnd();
            }
        }

        private void ExportDiagnostics()
        {
            using (var dialog = new SaveFileDialog { Filter = "Text report|*.txt", FileName = "RTNC-private-test-status-" + DateTime.UtcNow.ToString("yyyyMMdd-HHmmss") + ".txt" })
            {
                if (dialog.ShowDialog() != DialogResult.OK) return;
                try
                {
                    File.WriteAllText(dialog.FileName, "RTNC private-test launcher candidate 0.1\r\nUTC: " + DateTime.UtcNow.ToString("o") + "\r\nStatus: " + state.Text + "\r\n" + detail.Text + "\r\n\r\nThis is the last displayed status. No wallet, RPC cookie, or raw node log is included.\r\n", Encoding.UTF8);
                    MessageBox.Show("Status report saved. You can send it to the test coordinator.");
                }
                catch (Exception e) { MessageBox.Show(e.Message, "Could not save report"); }
            }
        }
    }
}
