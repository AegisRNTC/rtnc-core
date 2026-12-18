# RTNC primary-issuance persistence design

## State meaning

Each fully validated block has a cumulative primary-issuance total
derived from its verified parent and its permitted new subsidy.
Transaction fees do not increase this total.
Genesis contributes zero: its skipped coinbase is not issued supply.
Unknown/unverified issuance state must be distinct from verified zero.

## Persistence

- Associate records with block hashes and check their parent linkage.
- Use an explicitly versioned database representation.
- Prefer separate issuance records written in the same database batch
  as their block-index records; do not silently append unversioned
  fields to the inherited disk format.
- Publish issuance metadata only after successful full validation.
- Trial validation must not persist or mutate issuance metadata.
- Reject totals outside the permitted primary-issuance range.

## Reorganizations and restart

- Each competing branch derives totals from its own parent.
- Disconnecting a block selects the verified parent's total.
- Reconnecting a known block checks its recorded total for consistency.
- Startup must validate schema, block associations and state availability.
- Missing records must trigger explicit recovery or refusal to proceed;
  never treat them as zero.
- Corrupt, incompatible or inconsistent records must not be silently used.
- Recovery must reconstruct counters from validated history.
- Pruned data cannot be assumed sufficient for reconstruction.
- Old development chains need an explicit compatibility policy;
  use fresh isolated chains for consensus-changing qualification.
- Snapshot loading must not bypass issuance-state verification.

## Required tests

- Genesis zero and unknown-state distinction.
- Correct state after valid blocks; unchanged state after invalid blocks.
- Trial validation leaves state unchanged.
- Competing branches and reorganizations across issuance boundaries.
- Stop/start persistence and reindex reconstruction.
- Missing, corrupt and incompatible records.
- Failure during database writes and recovery after interruption.

## Scope

This is an implementation design, not an activated consensus change.
Primary issuance is distinct from outstanding supply, burns,
reserve balances and any future recycled issuance.
The independent aggregate supply cap still requires implementation.
