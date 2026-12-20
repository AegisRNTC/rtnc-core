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
