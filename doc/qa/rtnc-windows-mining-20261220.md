# Windows test-mining candidate 0.2

- Compiled with the Windows Framework C# compiler.
- Separate candidate node synchronized to height 122 with one peer.
- Start Test Mining returned one block; operator stopped test mining.
- Windows and Ubuntu coordinator agreed at height 123:
  tip 336be1f95621d03dd3ccd5c1ad57a3fcb917a72161393045e8d1ccff5f4ba4b9
  UTXO hash 9bc9724d1cc9c7dc599b4c596203f28cf18bb3db0081977c65fc409e13d45c37
  supply 128674.28706404 RTNC; 125 UTXOs.
- Mining wallet reported immature reward 1046.13185691 RTNC.
- Both nodes returned true from verifychain 4 0.
- Subsequent height check after Stop Test Mining remained 123.

Result: PASS for these observed initial test-mining scenarios.
Pacing, pause/resume, repeated clicks, restart, wallet-backup restoration,
and error handling still require qualification.
This is regtest generation, not the final RTNC mining algorithm.

## Peer-network pause and automatic resume

- Candidate 0.2 peer networking disabled using setnetworkactive false.
- Start Test Mining displayed paused because the node reported no peers.
- Height remained 123 with zero peers.
- Networking restored using setnetworkactive true.
- Mining resumed without another Start Test Mining click.
- Operator stopped mining with session counter 2 and mining off.
- Windows and Ubuntu matched at height 124:
  tip 26bb1d2299ece2d099a5cf2a264e1d27e66544b9c1d0f0a31b3937915631c7b0
  UTXO hash f6e70552afa44cc8f705b0ca73c260b8421fb3044c4171ecb15f8d541f2d9026
  supply 129720.41891180 RTNC; 126 UTXOs.
- Both nodes returned true from verifychain 4 0.

Result: PASS for observed pause on zero peers and automatic mining resume.
This used local P2P disable/enable, not a physical internet outage.

## Restart persistence and automatic backup restoration

- Candidate 0.2 restarted and reconnected at height 124 with one peer.
- Test mining remained off after restart.
- Mining wallet was not automatically loaded; explicit loadwallet succeeded.
- Original wallet retained 2092.26370467 RTNC in immature rewards.
- Original payout address remained wallet-owned.
- Automatic backup restored under rtnc-mining-restore-check.
- Restored wallet recognized the original payout address as owned.
- Restored wallet recovered 2092.26370467 RTNC in immature rewards
  at height 124, matching the original wallet.
- Restored duplicate wallet unloaded successfully afterward.

Result: PASS for observed restart persistence, mining-off default,
and recovery of later mining rewards from the automatic backup.
Spending from the restored wallet remains untested.

## Controlled three-block pacing check

- Operator reported three blocks found, then stopped test mining.
- Candidate log recorded:
  height 125 at 2026-12-20T20:50:15Z
  height 126 at 2026-12-20T20:50:46Z
  height 127 at 2026-12-20T20:51:17Z
- Both observed acceptance intervals were 31 seconds.
- Ubuntu coordinator reached height 127 with matching tip:
  27ce294e5bf7321dcebd70b60849d8e67cd6a93649fa912dd847d8d622d0ac63
- Coordinator verifychain 4 0 returned true.

Result: PASS for observed pacing in this run and coordinator acceptance.
These are local acceptance timestamps, not direct request-dispatch timings.
Launcher pacing does not establish the consensus block interval.

## Repeated Start Test Mining clicks

- Added a guard that ignores Start Test Mining while already requested.
- Recompiled candidate successfully on Windows.
- Operator clicked Start Test Mining again twice after the first block.
- Observed acceptance timestamps:
  height 128 at 2026-12-20T20:56:14Z
  height 129 at 2026-12-20T20:56:45Z
  height 130 at 2026-12-20T20:57:16Z
- Both gaps were 31 seconds.
- Operator confirmed three blocks found and test mining off afterward.

Result: PASS for observed repeated-start pacing regression.

## Installed mining candidate 0.2

- Installer built with NSIS warnings treated as errors; checksum passed.
- Running launcher path verified under LocalAppData/Programs/
  RTNC-PrivateTest-Candidate02.
- Installed launcher connected at height 130 with one peer.
- Operator started test mining and reported one block found at height 131.
- Mining wallet reported 9415.18638277 RTNC in immature rewards.
- Windows and Ubuntu coordinator matched at height 131:
  tip 2a3b9a3865a52f4759c35864c12b55bab06f50a1282c436a15634a3ee2387500
  UTXO hash 572a89a40533b98b614f63535ae324b5c393a1624d17ba74480410dba13a8a23
  supply 137043.34158990 RTNC; 133 UTXOs.
- Both nodes returned true from verifychain 4 0.

Result: PASS for observed installed-candidate mining and coordinator acceptance.
Candidate 0.2 uninstall preservation and second-computer mining remain untested.

## Candidate 0.2 uninstall and reinstall preservation

- Candidate node stopped before uninstall.
- All 26 data-file paths and SHA256 hashes matched before and after uninstall.
- Installed launcher was removed; dedicated data folder remained.
- Reinstalled launcher connected at height 131 with one peer.
- Mining remained off after reinstall.
- Original mining wallet loaded and retained 9415.18638277 RTNC
  in immature rewards at height 131.

Result: PASS for observed uninstall data preservation and reinstall recovery.
Second-computer mining and outside-account access remain unqualified.

## Installed mining candidate on laptop Windows

- Candidate 0.2 installed on the second physical computer.
- Laptop synchronized to height 131 with one peer, mining initially off.
- Operator started test mining and reported one block found at height 132.
- Laptop wallet reported immature reward 1046.13177455 RTNC.
- Laptop and Ubuntu coordinator matched at height 132:
  tip 63a301d2847583aa5e324a9561de9b4adc502263bd9c507f9f9c44c66336fc57
  UTXO hash 2247963103e16b0756b9567265757a079b9c7fc73961a54d86551ea73e1476cd
  supply 138089.47336445 RTNC; 134 UTXOs.
- Both returned true from verifychain 4 0.

Result: PASS for observed second-computer installed mining,
wallet reward recognition, and coordinator acceptance.
Outside-account access and sustained multi-miner operation remain unqualified.

## Short simultaneous-miner check

- Desktop and laptop test miners ran concurrently from height 132.
- Operator reported three new blocks from each miner.
- Laptop session counter also included one block from the previous test.
- Chain advanced six blocks to height 138.
- Laptop and Ubuntu coordinator reported only the active chain tip
  and both returned true from verifychain 4 0.
- Matching state:
  tip 0146b36513a6ddd721a65c7613835542a9555611797af99cde8794518d5871cd
  UTXO hash e19eb4c599b700005eede897e2cb8c6966e024598408589f46267447f18e491a
  supply 144366.26381958 RTNC; 140 UTXOs.

Result: PASS for this short concurrent-mining run and observed agreement.
No competing branch was demonstrated; sustained operation remains unqualified.

## First difficulty boundary: capped-target case

- App mining stopped at height 143.
- Genesis timestamp: 1707320000; block-143 timestamp: 1797802458.
- Both headers used bits 207fffff.
- Elapsed time exceeded the retarget upper bound; expected target
  was capped at the regtest proof-of-work limit.
- Coordinator generated block 144 with bits 207fffff, as expected.
- Laptop reported the matching block-144 hash:
  035b26d65918fb4a81e5736f84089164e2e2d205131e97a7d6dcc12eea23f393
- Laptop verifychain 4 0 returned true.

Result: PASS for this capped-target boundary and laptop acceptance.
This does not demonstrate increasing difficulty or qualify production timing.

## Longer concurrent-mining run and reward maturity

- Desktop and laptop miners ran from chain height 144 to 240.
- Operator stopped both miners.
- Session counters reported desktop 56, laptop 52; these include earlier runs.
- Both Windows miners and Ubuntu coordinator matched at height 240:
  tip 614fd4fd4d7c36df52ad037b51ed778eee17a4defe55b7321aa17e9b324bc634
  UTXO hash feba8c36cdbe2866b212e4e694affd8dce2c586b06a4ccac7d74d21801844e4f
  supply 251071.65115038 RTNC; 242 UTXOs.
- All three returned true from verifychain 4 0.
- Coordinator reported only the active chain tip.
- Desktop wallet: trusted 14645.84503589; immature 53352.69387131 RTNC.
- Laptop wallet: trusted 4184.52698839; immature 50214.29838293 RTNC.

Result: PASS for observed agreement after this 96-block concurrent run
and recognition of matured mining rewards in both wallets.
Elapsed run duration was not measured. This is not multi-day qualification.

## Spending matured rewards from the installed mining wallet

- Desktop Windows mining wallet sent 10 RTNC to a new laptop wallet address.
- Send used explicit fee_rate=10 atomic units/vB.
- Laptop observed the transaction in its mempool and wallet with
  amount 10 RTNC and zero confirmations.
- Coordinator generated the confirmation block.
- Laptop reported one confirmation at height 241.
- Transaction:
  f25f89f3e898a4311d1a7bc71fe24f74a5f01340484844fa1150a181d2573490
- Confirmation block:
  36d6af342a0a8a2ce008aa80ea3866908195f03364e881b5fbad02292d678da9

Result: PASS for observed spending, relay and confirmation of matured
mining-wallet funds between the two installed Windows nodes.
