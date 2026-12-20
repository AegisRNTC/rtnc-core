# Dual-counter monetary storage preparation

`IssuanceRecord` schema version 2 stores cumulative primary issuance and
outstanding supply together, with explicit block and parent hashes. Primary is
bounded by 9.999B; outstanding is bounded by 10B. The values are range checks,
not proof that a particular history or monetary transition is valid.

Version 1 did not contain outstanding supply. It is rejected rather than
guessing a value or substituting zero. Truncated records and unknown versions
are rejected as well. Existing experimental version-1 metadata requires explicit
reconstruction from validated history before use; no automatic migration or
chain reset is performed by this preparation.

`m_stored_money_state` contains unverified disk metadata. Missing is unknown.
`m_verified_money_state` is reserved for state published by block validation in
the current process. Loading an index resets verified state; neither loading nor
flushing can promote stored values to verified values. Genesis metadata must
contain zero for both counters. Two numeric zeros in an invalid/default record
do not establish verified genesis state.

The normal index flush now includes monetary records for dirty entries that
have verified state. Both counters and the associated index/file records use one
synchronous database batch. Existing per-block records are immutable in both
counters. Dirty queues and stored-cache values change only after a successful
batch. A failed batch leaves the queues intact for an explicit retry.

Monetary metadata may be retained for historically validated blocks subsequently
marked invalid, including manual invalidation. Full historical validation bits
are required for such records; failure flags and active-chain eligibility are
not cleared. Loaded historical metadata remains unverified.

Tests cover both-counter codec and reopen persistence, unknown versus zero,
changed counters, malformed versions and fields, invalid genesis totals, stale
cache clearing, invalidated-block metadata, and rejection/retry through the
normal block-manager flush path. The retry fixture checks a rejected batch, not
power-loss or physical storage failure. Raw stored state alone must not publish
a monetary record through the normal flush path.

This is storage preparation. Block validation, mining, recovery/reindex,
snapshot handling and production activation still require integration and
qualification. No production producer of verified monetary state is added here.
