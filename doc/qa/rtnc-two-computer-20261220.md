# Two-computer monetary regtest — December 20, 2026

Result: PASS for the manually observed scenarios below.
Source checkpoint: 94212992f2.

Desktop: rtnc-dev, Ubuntu 22.04.5, VirtualBox, home Starlink.
Laptop: rtnc-laptop, Ubuntu 22.04.5, VirtualBox, Starlink Mini.
Connection: Tailscale; initial connectivity used DERP relay.
RTNC peer connection negotiated P2P v2.
Both nodes used fresh datadirs with rtncmonetarytest=1.

Observed:
- Desktop mined three blocks; laptop received them.
- Laptop mined three blocks; desktop received them.
- Both agreed at height 6 and returned true from verifychain 4 0.
- Laptop stopped; desktop reported zero peers and mined four blocks.
- Laptop restarted with its existing datadir and caught up to height 10.
- Both returned true from verifychain 4 0 at height 10.

Matching final state:
- Height: 10
- Tip: 4ea699a644cd055d70d2ead9d15d9baae01759504003bc39042c4107550ff833
- UTXO hash: f8d464a4c363c3e2c1a7f88702a7f944da764c2eaf1f54a6fbc0ac197ea8326d
- Outstanding supply: 10461.32932213 RTNC
- UTXO count: 10

Evidence basis: operator-pasted RPC outputs from both computers.
Scope: short remote synchronization and orderly restart/catch-up test.
Does not qualify sustained operation, physical power loss, public peer
discovery, final mining rules, or production readiness.

## Reverse outage and recovery

- Desktop stopped at height 10.
- Laptop reported zero peers and mined four blocks to height 14.
- Desktop restarted using its existing test datadir and caught up.
- Both nodes returned true from verifychain 4 0 at height 14.
- Both reported 14 UTXOs and 14645.86079475 RTNC.
- Matching tip: 4f1cc7e5e589a1e01c3f3062cfd7be0acc950a7d2111f372b6d08d07f10e8db8
- Matching UTXO hash: daa28b64d148813cb648f8d6b2afb64c0c59f29c70b3264dd35e06e62795599e

Result: PASS for orderly outage and catch-up in both directions.

## Temporary network interruption without daemon restart

- Laptop Tailscale connection was stopped at height 14.
- Laptop RTNC daemon remained running as PID 8432.
- Desktop mined two blocks to height 16 while laptop remained at 14.
- After Tailscale was restored, laptop caught up without daemon restart.
- Both nodes returned true from verifychain 4 0 at height 16.
- Both reported 16 UTXOs and 16738.12647614 RTNC.
- Matching tip: 0fbd0b3018021a96d3a7fea20b75cddcb8fc20e41e96b20202a96ea77c6c3450
- Matching UTXO hash: 265a4999d28a4f62b1f0bcb6c70c4caefb5768d1c1eee05ed2640832289a84ce

Result: PASS for temporary network interruption and subsequent catch-up.
Peer count initially remained 1 during interruption; disconnect detection
and reconnection timings were not measured.

## Wallet transfers across two computers

- Both nodes restarted with wallets enabled, retaining their test chain.
- Separate descriptor wallets created on desktop and laptop.
- Desktop mined 101 blocks to its wallet, reaching height 117.
- Desktop wallet reported a mature, spendable reward.
- Desktop sent 10 RTNC to laptop; laptop observed it in its mempool
  and pending balance, then confirmed it at height 118.
- Transaction: 55cf23804a821b0e9a9f2a114e9f577c5eb49b7adcc38f7d165f61121e7cb764
- Laptop sent 5 RTNC back; desktop observed it unconfirmed, then
  confirmed it in a laptop-mined block at height 119.
- Transaction: 6581d6500d98695a65441852ea7b39f6311c2edcac6d546e38b5540852bb44a0
- Both sends used explicit fee_rate=10 atomic units/vB.
- Both nodes returned true from verifychain 4 0 at height 119.

Matching final state:
- Tip: 26295df4327ab8a0a5df41cbca6b39d7f0b000ba4b94c98252be89f9f088d530
- UTXO hash: b9fc65e46f334ec7dbf714dac33ea6b455f72e6745091fa0bad8c785500464e3
- Outstanding supply: 124489.75958147 RTNC
- UTXO count: 121

Result: PASS for wallet transaction relay and confirmation both ways,
and matching post-transaction chain state.

## Supply reference and wallet backup restoration

- Height-119 observed supply, 124489.75958147 RTNC, matched the
  frozen issuance reference exactly.
- Laptop test wallet backed up using backupwallet.
- Backup restored under a separate test wallet name.
- Original and restored wallets matched at height 119:
  trusted 4.99998590 RTNC; pending zero; immature 1046.13190762 RTNC.
- Restored history recognized the 10 RTNC receipt at height 118
  with two confirmations and the 5 RTNC payment at height 119
  with one confirmation and a 0.00001410 RTNC fee.

Result: PASS for local backup restoration of balances and recorded
transaction history. Spending from the restored wallet was not tested.
No wallet backup or private keys are included in this report.
