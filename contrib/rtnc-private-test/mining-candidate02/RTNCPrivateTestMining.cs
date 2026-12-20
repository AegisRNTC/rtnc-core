// RTNC private-test launcher candidate 0.2. MIT; see COPYING in the RTNC repository.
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
            using (var mutex = new Mutex(true, "Local\\RTNCPrivateTestLauncherCandidate02", out first))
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
        private const int RpcPort = 19483;
        private const string Peer = "100.74.235.28:19444";
        private const string Genesis = "4ded3e7c7bba73c836de56d27a3518174be9561b02574d6b11beaa76c1e42ff8";
        private const string MarkerText = "RTNC private monetary test; launcher candidate 0.2\n";
        private readonly string root = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "RTNC", "PrivateTestCandidate02");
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
        private readonly Button mine = new Button();
        private readonly Button stopMining = new Button();
        private readonly Label miningStatus = new Label();
        private volatile bool miningRequested;
        private readonly Stopwatch clock = Stopwatch.StartNew();
        private long nextMiningAt;
        private long nextStatusAt;
        private int blocksFound;
        private bool walletPrepared;
        private string payoutAddress = "";
        private string miningMessage = "Test mining is off.";
        private const string MiningWallet = "rtnc-private-test-mining";
        private const int MaxTries = 10000;
        private const int AttemptIntervalMs = 30000;

        public Launcher()
        {
            Text = "RTNC Private Test - Candidate 0.2";
            ClientSize = new Size(680, 505);
            MinimumSize = MaximumSize = Size;
            MaximizeBox = false;
            StartPosition = FormStartPosition.CenterScreen;
            Font = new Font("Segoe UI", 10);
            var heading = new Label { Text = "RTNC private network test", Location = new Point(20, 15), Size = new Size(620, 30), Font = new Font("Segoe UI", 16, FontStyle.Bold) };
            var note = new Label { Text = "Private regtest only. Optional paced test mining; this is not the final RTNC mining algorithm.", Location = new Point(20, 53), Size = new Size(640, 42) };
            state.Text = "Checking node..."; state.Location = new Point(20, 100); state.Size = new Size(640, 30);
            state.Font = new Font("Segoe UI", 12, FontStyle.Bold);
            Button[] buttons = { start, stop, check, export };
            string[] labels = { "Start", "Stop", "Check status", "Export diagnostics" };
            for (int i = 0; i < buttons.Length; i++)
            { buttons[i].Text = labels[i]; buttons[i].Location = new Point(20 + 160 * i, 140); buttons[i].Size = new Size(150, 38); Controls.Add(buttons[i]); }
            mine.Text = "Start Test Mining"; mine.Location = new Point(20, 192); mine.Size = new Size(195, 38);
            stopMining.Text = "Stop Test Mining"; stopMining.Location = new Point(230, 192); stopMining.Size = new Size(195, 38);
            miningStatus.Location = new Point(20, 240); miningStatus.Size = new Size(640, 48);
            miningStatus.Text = miningMessage;
            Controls.AddRange(new Control[] { mine, stopMining, miningStatus });
            detail.Location = new Point(20, 300); detail.Size = new Size(640, 135); detail.Multiline = true; detail.ReadOnly = true; detail.ScrollBars = ScrollBars.Vertical;
            var help = new LinkLabel { Text = "Install or sign in to Tailscale", Location = new Point(20, 457), Size = new Size(300, 25) };
            help.LinkClicked += delegate { try { Process.Start("https://tailscale.com/download/windows"); } catch (Exception e) { MessageBox.Show(e.Message); } };
            Controls.AddRange(new Control[] { heading, note, state, detail, help });
            start.Click += async delegate { await RunAction(StartNode); };
            stop.Click += async delegate { miningRequested = false; await RunAction(StopNode); };
            mine.Click += async delegate
            {
                if (busy || miningRequested) return;
                miningRequested = true; walletPrepared = false; nextMiningAt = 0;
                await RunAction(MiningCycle);
            };
            stopMining.Click += delegate
            {
                miningRequested = false;
                miningMessage = busy ? "Stopping test mining after the current operation; no further requests will start." : "Test mining stopped.";
                miningStatus.Text = miningMessage;
            };
            check.Click += async delegate { await RunAction(ReadStatus); };
            export.Click += delegate { ExportDiagnostics(); };
            timer.Interval = 1000;
            timer.Tick += async delegate
            {
                if (busy) return;
                if (miningRequested && clock.ElapsedMilliseconds >= nextMiningAt)
                    await RunAction(MiningCycle);
                else if (clock.ElapsedMilliseconds >= nextStatusAt)
                    await RunAction(ReadStatus);
            };
            Shown += async delegate { await RunAction(ReadStatus); timer.Start(); };
            FormClosing += async delegate(object sender, FormClosingEventArgs e)
            {
                if (allowClose) return;
                e.Cancel = true;
                miningRequested = false;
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
            start.Enabled = stop.Enabled = check.Enabled = export.Enabled = mine.Enabled = false;
            // Stop Test Mining stays responsive even while an RPC is running.
            miningStatus.Text = miningRequested ? "Test mining: checking readiness or completing a bounded request..." : miningMessage;
            try
            {
                string[] result = await Task.Run(action);
                state.Text = result[0]; detail.Text = result[1];
                nextStatusAt = clock.ElapsedMilliseconds + 10000;
                miningStatus.Text = miningRequested ? miningMessage : "Test mining is off. " + blocksFound + " block(s) found this session; reorganization is possible.";
                return true;
            }
            catch (Exception e)
            {
                miningRequested = false;
                miningMessage = "Test mining stopped after an error. Check the result before requesting more work.";
                miningStatus.Text = miningMessage;
                state.Text = "Needs attention";
                detail.Text = e.Message;
                return false;
            }
            finally { busy = false; start.Enabled = stop.Enabled = check.Enabled = export.Enabled = mine.Enabled = true; }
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

        private string Rpc(string command, bool miningWallet = false)
        {
            CheckDirectory();
            var info = new ProcessStartInfo(Path.Combine(bin, "rtnc-cli.exe"), RpcArgs + (miningWallet ? "-rpcwallet=" + MiningWallet + " " : "") + command);
            info.UseShellExecute = false; info.CreateNoWindow = true;
            info.RedirectStandardOutput = true; info.RedirectStandardError = true;
            using (Process p = Process.Start(info))
            {
                Task<string> stdout = p.StandardOutput.ReadToEndAsync();
                Task<string> stderr = p.StandardError.ReadToEndAsync();
                if (!p.WaitForExit(15000))
                {
                    // Only this CLI child is terminated. Its RPC may still complete in the daemon.
                    p.Kill(); p.WaitForExit();
                    throw new InvalidOperationException("The RPC result is unknown after 15 seconds. Test mining is stopped. Check the chain and wallet before retrying a mutating action.");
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
            string text = "Block height: " + height + "\r\nConnected peers: " + peers + "\r\n" + (peers == 0 ? "Check that Tailscale is signed in. The coordinator's node must also be online." : "Private-test node is responding. This status does not certify network-wide agreement.");
            if (payoutAddress.Length > 0) text += "\r\nTest payout: " + payoutAddress;
            text += "\r\nBlocks found this session: " + blocksFound + " (may reorganize).";
            return new[] { label, text };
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
                " -regtest -rtncmonetarytest=1 -server=1 -disablewallet=0 -persistmempool=0 -listen=0 -listenonion=0" +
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
            miningRequested = false; walletPrepared = false;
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

        public sealed class WalletEntry
        {
            public string name { get; set; }
        }
        public sealed class WalletDirectory
        {
            public WalletEntry[] wallets { get; set; }
        }

        private void PrepareMiningWallet()
        {
            if (walletPrepared) return;
            var json = new JavaScriptSerializer();
            string[] loaded = json.Deserialize<string[]>(Rpc("listwallets"));
            if (Array.IndexOf(loaded, MiningWallet) < 0)
            {
                var listed = json.Deserialize<WalletDirectory>(Rpc("listwalletdir"));
                if (listed == null || listed.wallets == null)
                    throw new InvalidOperationException("Could not determine the test wallet directory. No wallet was created.");
                bool exists = false;
                foreach (var wallet in listed.wallets) if (wallet.name == MiningWallet) exists = true;
                Rpc((exists ? "loadwallet " : "createwallet ") + Quote(MiningWallet));
            }
            string addressFile = Path.Combine(root, "test-mining-address.txt");
            bool newAddress = !File.Exists(addressFile);
            string address = newAddress ? Rpc("getnewaddress " + Quote("test-mining") + " bech32", true).Trim('"') : File.ReadAllText(addressFile).Trim();
            if (!System.Text.RegularExpressions.Regex.IsMatch(address, "^rtncr1[0-9a-z]{20,90}$"))
                throw new InvalidOperationException("Unexpected test payout address. No mining request was sent.");
            var owned = Json(Rpc("getaddressinfo " + Quote(address), true));
            if (!owned.ContainsKey("ismine") || !Convert.ToBoolean(owned["ismine"]))
                throw new InvalidOperationException("The payout address does not belong to this test wallet. No mining request was sent.");
            if (newAddress)
            {
                string backups = Path.Combine(root, "wallet-backups");
                Directory.CreateDirectory(backups);
                string backup = Path.Combine(backups, "test-wallet-" + Guid.NewGuid().ToString("N") + ".dat");
                Rpc("backupwallet " + Quote(backup), true);
                File.WriteAllText(addressFile, address + "\n");
            }
            payoutAddress = address;
            walletPrepared = true;
        }

        private string[] MiningCycle()
        {
            // RunAction serializes mining, status, and node operations. Never overlap requests.
            var chain = CheckedChain();
            int peers = Convert.ToInt32(Rpc("getconnectioncount"));
            bool synced = !Convert.ToBoolean(chain["initialblockdownload"]) &&
                Convert.ToInt64(chain["headers"]) == Convert.ToInt64(chain["blocks"]);
            if (peers == 0 || !synced)
            {
                miningMessage = "Test mining paused: " + (peers == 0 ? "node reports no peers." : "node is synchronizing.");
                nextMiningAt = clock.ElapsedMilliseconds + 5000;
                return ReadStatus();
            }
            if (!miningRequested) return ReadStatus();
            PrepareMiningWallet();
            if (!miningRequested) return ReadStatus();

            // Recheck reported readiness after wallet preparation.
            chain = CheckedChain();
            if (Convert.ToInt32(Rpc("getconnectioncount")) == 0 ||
                Convert.ToBoolean(chain["initialblockdownload"]) ||
                Convert.ToInt64(chain["headers"]) != Convert.ToInt64(chain["blocks"]))
            {
                miningMessage = "Test mining paused: peer or synchronization state changed.";
                nextMiningAt = clock.ElapsedMilliseconds + 5000;
                return ReadStatus();
            }
            if (!miningRequested) return ReadStatus();

            string response = Rpc("generatetoaddress 1 " + Quote(payoutAddress) + " " + MaxTries);
            var hashes = new JavaScriptSerializer().Deserialize<string[]>(response);
            if (hashes == null || hashes.Length > 1)
                throw new InvalidOperationException("Unexpected generation response. Inspect the chain before trying again.");
            foreach (string hash in hashes)
                if (!System.Text.RegularExpressions.Regex.IsMatch(hash, "^[0-9a-f]{64}$"))
                    throw new InvalidOperationException("Invalid block identifier in generation response.");
            blocksFound += hashes.Length;
            nextMiningAt = clock.ElapsedMilliseconds + AttemptIntervalMs;
            miningMessage = hashes.Length == 0 ? "No block found within this request's attempt budget. Next request in at least 30 seconds." : "Test block found. Next request in at least 30 seconds.";
            string[] result = ReadStatus();
            return result;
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
                    File.WriteAllText(dialog.FileName, "RTNC private-test launcher candidate 0.2\r\nUTC: " + DateTime.UtcNow.ToString("o") + "\r\nStatus: " + state.Text + "\r\n" + detail.Text + "\r\nTest mining: " + miningStatus.Text + "\r\n\r\nThis is the last displayed status. No wallet, RPC cookie, or raw node log is included.\r\n", Encoding.UTF8);
                    MessageBox.Show("Status report saved. You can send it to the test coordinator.");
                }
                catch (Exception e) { MessageBox.Show(e.Message, "Could not save report"); }
            }
        }
    }
}
