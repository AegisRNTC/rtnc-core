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
