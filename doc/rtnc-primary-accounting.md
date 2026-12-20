# Candidate primary reward accounting

This pure helper is prepared for integration; no validation, mining, database or
network-activation call sites are changed. It takes verified parent state and
checks monetary arithmetic. Range-valid state alone is not verified ancestry.
An absent optional parent is unknown and is rejected; explicit verified zero is
valid for the first block after genesis. Genesis initialization is separate.

Scheduled subsidy is clipped to both the unissued portion of the 9.999B primary
budget and the remaining headroom under the 10B outstanding-supply cap. Fees are
existing coins, so they do not advance cumulative primary issuance. All holdings
count toward outstanding, including reserve balances and immature rewards.

Existing permission to underclaim a coinbase is preserved. Attribution uses a
deterministic fees-first convention: claimed fees are min(fees, coinbase total),
claimed primary subsidy is the remaining coinbase amount, and omitted fees are
removed from outstanding. Unclaimed primary subsidy was never issued and is not
added to the primary counter. The fixed-height schedule does not extend to pay
unclaimed subsidy later. Exact schedule totals therefore describe full claims.

Every accepted transition satisfies, exactly in atomic units:

- next outstanding - parent outstanding = coinbase total - block fees;
- next primary - parent primary = actual claimed primary subsidy;
- actual claimed subsidy <= clipped scheduled allowance;
- primary <= 9.999B and outstanding <= 10B.

The helper counts all coinbase output values regardless of destination or
maturity. It does not scan the UTXO set or define a policy for recognizing burns
to unspendable scripts. Explicit recovery burns, reserve operations, fee splits
and residual issuance remain separate rules. No reserve-funded burns are added.

Block integration must derive fees from validated inputs; pass the verified
state belonging to the actual parent; check before accepting coinbase outputs;
publish state only after complete validation; leave trial checks unchanged; and
persist both counters with a versioned schema. Reorg, restart, replay, reindex,
missing/corrupt records and snapshot paths require qualification before activation.
