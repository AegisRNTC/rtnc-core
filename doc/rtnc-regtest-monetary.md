# Opt-in monetary regtest qualification

`-regtest -rtncmonetarytest=1` enables the selected primary reward schedule,
actual-claim accounting and cap-clipped block templates in a fresh isolated test
datadir. This option is rejected by normal node startup on other networks.
All public-network constructors and ordinary regtest default to the old rules.
This is not a production launch or a complete monetary/support-system release.

The option leaves proof-of-work selection and target block timing unchanged.
The 30-second production target, CPU/GPU/ASIC transitions, reserve fee allocation,
reserve support, residual issuance and explicit recovery burns remain separate
work. The primary component ends at height 42,076,800 and does not establish an
unconditional post-primary payment.

## Validation and publication

Genesis contributes verified zero for both counters; its skipped transaction is
not issued supply. Non-genesis blocks require the verified state of their actual
parent and a matching coins view. The coinbase must fit the clipped allowance.
Fees-first underclaim attribution is as documented in primary accounting.

The next state is calculated without publishing. It is published only after all
validation, script checks and undo writing succeed. `fJustCheck` never publishes
or recovers state. Existing stored/verified totals must match the new derivation;
a mismatch is a local state error, not a reason to overwrite an accepted record.
Both counters are persisted by the existing version-2 batch writer.

## Startup, branches and replay

Each block has its own monetary state. Reorganizations select the new branch's
parent state rather than adjusting a global counter. Historical branch records
remain associated with their original blocks, including after invalidation.

Loaded records remain unverified. In this experimental mode recovery walks back
to a verified ancestor or genesis, reads the historical blocks and checked undo
data, re-derives block fees and actual claimed subsidies, and compares both
counters with every persisted record. Only a fully consistent requested ancestry
is published. Missing or inconsistent records cause refusal, not zero inference
or silent repair. Explicit reindexing with matching monetary flags can rebuild
metadata through full block validation.

Startup loads the verified state before using the coins tip. Interrupted-flush
replay checks monetary history before rolling back or forward; roll-forward
also requires recovered state. In monetary mode a block/undo-file flush failure
stops before index or coins persistence. Physical power-loss/crash qualification
still requires separate functional testing; normal restart tests do not prove it.

Recovery requires unpruned block and undo history and can be linear in chain
length at startup. This is a qualification implementation, not a production
startup performance design. Pruning and UTXO snapshots are explicitly refused
in this mode. Mainnet/default regtest behavior is not activated by stored records.

The block database records a monetary-mode marker. A normal reopen with different
flags is refused. A previously issued legacy regtest history cannot be silently
enabled; initially use a fresh datadir. Keep matching flags on explicit reindex
and all subsequent starts. Never use these qualification commands on a live
datadir. No automatic chain reset is included.

## Tests

`rtnc_monetary_validation_tests` uses isolated disk-backed regtest fixtures and
real block processing. It covers opt-in defaults, genesis zero, trial checks,
invalid overclaims, missing verified parents, mismatched coins views, zero
claims, branch reorganizations and invalidation, normal restart and subsequent
mining, malformed/missing monetary history, mode-marker mismatch, mature-input
fees and omitted fees, and fee-history re-derivation on restart.

Run after building `test_bitcoin`:

```bash
build-recovery-verify/bin/test_bitcoin --run_test=rtnc_monetary_validation_tests --log_level=message
```
