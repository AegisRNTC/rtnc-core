RTNC PRIVATE TEST LAUNCHER - CANDIDATE 0.1

This is an unqualified development candidate, not a production wallet.
This source package does not contain the RTNC executables or an installer EXE.

FIRST CANDIDATE SCOPE
Runs a validation node on the opt-in monetary regtest network.
Connects to the coordinator at 100.74.235.28:19444 over Tailscale.
Does not mine or create wallets. Other running test nodes are not managed.
No Windows service, automatic login task, firewall rule, or security-policy
change is installed. Closing the launcher requests an orderly node shutdown.

SOURCE-PACKAGE SETUP (coordinator only)
Extract these files beside the candidate's existing bin folder.
Keep bin/rtncd.exe and bin/rtnc-cli.exe from the tested Windows build.
Compile RTNCPrivateTest.cs using the Windows .NET Framework C# compiler:

  csc.exe /nologo /target:winexe /platform:x64 /out:RTNCPrivateTest.exe
    /reference:System.Windows.Forms.dll /reference:System.Drawing.dll
    /reference:System.Web.Extensions.dll RTNCPrivateTest.cs

Use one line when entering the command. The compiler is normally at:
%WINDIR%/Microsoft.NET/Framework64/v4.0.30319/csc.exe

INSTALLER BUILD (after launcher qualification)
Copy the repository's COPYING into this folder as COPYING.txt.
Compile private-test-setup.nsi with NSIS. Do not distribute before testing.
The installer installs only the launcher, daemon, CLI, README, and license.
The existing Bitcoin GUI and test executables are not in this installer.

PARTICIPANT STEPS (after qualification)
1. Install Tailscale; use the coordinator's invitation with your own account.
2. Install the RTNC private-test candidate and open its Start menu shortcut.
3. Click Start. Expect Syncing followed by Connected when caught up to
   the headers known by this node. The coordinator must be online.
4. Click Stop or close the launcher before switching off the computer.
5. If help is needed, click Check status, then Export diagnostics.

DATA AND LIMITATIONS
Dedicated data: %LOCALAPPDATA%/RTNC/PrivateTestCandidate01
Dedicated RPC: localhost port 19473, cookie authentication.
Uninstall removes program files and shortcuts, preserving the data folder.
Diagnostics export the displayed status only, without raw logs or wallets.
Tailscale installation and account login are still separate steps.
This candidate requires 64-bit Windows with .NET Framework 4.5 or newer.
Connected does not certify agreement with every other network node.
Unexpected profile/configuration data is refused rather than overwritten.
A stale cookie after an unclean shutdown may require coordinator assistance.

QUALIFICATION STILL REQUIRED
Compile with the actual Windows compiler; check missing dependencies.
Start on a fresh profile; verify no console window and sync to the peer.
Compare tip, UTXO state, and supply with the coordinator using RPC.
Check repeated Start, orderly Stop, Start again, close while running,
disconnected Tailscale, peer unavailable, and occupied RPC port.
Check diagnostics and installation/uninstallation with data preservation.
Verify package source, binary hashes, and license before distribution.
