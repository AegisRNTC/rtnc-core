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
