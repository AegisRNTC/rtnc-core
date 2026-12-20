# Native Windows qualification — December 20, 2026

Build source: bdc46ff846b0e13833366db04971dd432cd8a73a.
Builder: Debian 12 container, MinGW GCC 12, CMake 3.25.1.
Windows cross-compilation completed with exit code 0.
Copied executable SHA256 checks passed.
Native Windows monetary unit tests: 19 cases, no errors.

Observed daemon checks:
- Fresh isolated monetary regtest startup at height zero.
- Three blocks mined; supply 3138.39889273 RTNC.
- Orderly shutdown confirmed by process absence and Shutdown done log.
- Restart preserved height, tip, UTXO hash and supply.
- Two further blocks mined after restart, reaching height 5.
- Final supply: 5230.66477546 RTNC; five UTXOs.
- Final tip: 73e82ce96bbb0df6370b2b2d9d028fbdf6b04e65f62e15786f5aaa0dd66955f0
- Final UTXO hash: 7cc3323b58765cce817c384d44e09835d5675d9f76b1e39fec65b6fc7b2c522f
- verifychain 4 0 returned true before and after restart and further mining.

Evidence:
Shared_RTNC/rtnc-windows-candidate-eyYbf1/windows-evidence-20261220-103713

Limitations:
- Initial restart sequence produced an RPC credential/startup error;
  subsequent explicit shutdown/restart and state checks passed.
- Windows networking, wallet operations, GUI and installer remain unqualified.
- GUI filename and some help links retain upstream Bitcoin branding.
- Candidate private-test build; not production-qualified.

## Windows–Linux synchronization and block exchange

- Windows host and Ubuntu VM ran on the same physical desktop.
- Connection used Tailscale; initial connectivity used DERP relay.
- A separate fresh Windows monetary-test datadir synchronized to
  Linux height 119, including the earlier wallet transactions.
- Windows mined block 120, accepted by Linux.
- Linux mined block 121, accepted by Windows.
- Linux verifychain passed at height 120.
- Windows verifychain passed at heights 119 and 121.

Matching state at height 121:
- Tip: 43ae0dff845a69a2ebc2616b53b6cf8bf5174a9176c2546a9974c99518038f6a
- UTXO hash: 2b3797cf4d386a3bea82333d0c7a8f141a6a7f266c17c23f2cf39137eeabb102
- Outstanding supply: 126582.02334106 RTNC
- UTXO count: 123

Result: PASS for initial synchronization and block exchange both ways.
This qualifies the observed Windows–Linux scenarios, not Windows
networking across separate physical computers or sustained operation.
Windows wallet, GUI and simplified installer checks remain outstanding.

## Private-test launcher and installer candidate 0.1

- Launcher compiled successfully using the Windows Framework C# compiler.
- Launcher started its dedicated node and synchronized to height 121.
- Stop and Start controls worked.
- Diagnostics export reported height 121 and one connected peer.
- Closing the launcher stopped its node: no RPC listener remained on
  port 19473, and the node log ended with Shutdown done.
- Corrected NSIS installer built with warnings treated as errors.
- Installation and Start-menu launch worked; installed executable
  location was verified under LocalAppData/Programs.
- Installed launcher connected at height 121 with one peer.
- Uninstall removed the installed launcher and preserved test data.
- All 24 data-file hashes matched before and after uninstall.
- Reinstall reused preserved data and connected at height 121.

Result: PASS for these manually observed launcher and installer scenarios.
Independent participant setup, fresh-machine prerequisites, failure paths,
and sustained operation remain unqualified. Mining is not included.

## Installed package on a second physical computer

- Candidate installer installed on the laptop's Windows system.
- Laptop Ubuntu VM was not required for this test.
- Windows Tailscale login established access to the coordinator.
- Launcher synchronized to height 121 with one peer.
- Laptop state matched the recorded desktop state:
  tip 43ae0dff845a69a2ebc2616b53b6cf8bf5174a9176c2546a9974c99518038f6a
  UTXO hash 2b3797cf4d386a3bea82333d0c7a8f141a6a7f266c17c23f2cf39137eeabb102
  supply 126582.02334106 RTNC; 123 UTXOs.
- Laptop verifychain 4 0 returned true.
- Installed launcher Stop/Start returned to height 121 and one peer.

Result: PASS for observed second-computer installation, synchronization,
state agreement, and launcher Stop/Start.
Third-party account invitations and independent participant setup remain
untested. Candidate does not include mining.

## Installed laptop launcher: temporary connection outage

- Windows Tailscale disconnected while the laptop RTNC node stayed running.
- Launcher displayed Waiting for test peer, height 121, zero peers.
- After Tailscale reconnected, operator reported height 121 and one peer.
- No launcher Stop/Start was used during recovery.

Result: PASS for observed outage indication and peer reconnection.
No new blocks were mined during this interruption.
Detection and recovery times were not measured.

## Installed laptop: block propagation after reconnection

- Desktop mined block 122.
- Windows laptop advanced to height 122 with one peer, without restart.
- Laptop best-block hash matched:
  15407c236792b9500ff96850f0875ea4e1407ed889b638c94a351a17760ddd52
- Laptop verifychain 4 0 returned true.

Result: PASS for observed block propagation and validation after reconnection.
