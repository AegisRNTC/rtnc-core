# RTNC miner-support reserve policy

Revised with Aegis on December 19, 2026.
Supersedes the December 18 reserve-funding proposal.
Development specification; not activated consensus rules.

## Purpose and scope

Provide finite, predictable support against post-primary-issuance
fee-revenue shortfalls, giving miners time to adjust.
Support targets coin-denominated payouts, not profitability, loan
repayment, coin price, or price stability.
The reserve is not price backing, a peg, or an individual savings account.
Former BDRK fund allocations do not apply to this design.

## Provisional planning parameters

- Planned block interval: 30 seconds.
- Post-primary base miner payout: 0.75 RTNC per block, network-wide.
- Initial miner-support reserve target: 790,000 RTNC.
- Previously discussed alternative reserve target: 1,576,800 RTNC.
- Outstanding-supply hard cap: 10,000,000,000 RTNC.
- Normal operating supply target: 9,999,000,000 RTNC.
- Desired unissued headroom: 1,000,000 RTNC.

Parameters require modelling and defined adjustment authority.
The final primary-issuance taper should approach the selected ongoing
base payout gradually. The production curve remains unspecified.

At 0.75 RTNC per block, expected daily base payouts are 2,160 RTNC.
A full 790,000 reserve alone covers approximately 365.74 days with
zero fees if none is protected.
Combined with 1,000,000 available headroom, zero-fee coverage is
approximately 792 days with 10% of the reserve protected, or
719 days with 30% protected.
These are total funding budgets, not proof that a particular ramp
will deliver that coverage.

## Primary issuance and reserve accumulation

- Miners receive the entire scheduled subsidy; no former BDRK split.
- Before the ASIC milestone, miners receive all transaction fees.
- Planned ASIC milestone: 6 billion cumulative primary issuance.
- From that milestone, while the reserve is below target:
  50% of fees go to miners and 50% to the reserve.
- Clip reserve contributions at the active target; pay the remainder
  to miners.
- Once the reserve is full, all fees go to miners.
- Ordinary reserve support and residual issuance remain inactive
  during primary issuance.
- Specify the exact milestone-crossing block before implementation.

## Post-primary downturn support

- Activation is based on defined fee-revenue conditions, not coin price.
- Fees, reserve payouts, and residual issuance jointly fund the base
  payout; they must not each independently pay the full base amount.
- Reserve support initially supplies the defined fee shortfall.
- Residual issuance gradually replaces reserve support as the reserve
  declines, subject to available outstanding-supply headroom.
- Ordinary reserve payouts stop at a protected reserve floor.
- Discussed residual ramp thresholds are 40% to 10%, or 60% to 30%;
  the final thresholds and ramp formula remain undecided.
- At the hard cap, residual issuance stops.
- After support is unavailable, miner payouts depend on fees.
- Do not confiscate already accepted miner rewards.

## Recovery and reactivation

Recovery rebuilds reserve funding and unissued headroom together.
The proposed initial allocation of total fees is:
- Below 30% reserve funding: miners 50%, reserve 40%, burn 10%.
- At 30% to below 40%: miners 50%, reserve 35%, burn 15%.
- At 40% to below 50%: miners 50%, reserve 30%, burn 20%.

A further five-percentage-point shift from reserve to burn for each
ten-percentage-point rise in reserve funding was proposed.
Complete boundaries and target-completion redistribution rules
must be specified before implementation.

Clip reserve funding and recovery burns at their respective targets.
After both targets are restored, all fees go to miners.
A fee unit can fund a miner payment, reserve credit, or burn only once.
Recovery fee shares do not guarantee the 0.75 base payout while
ordinary support is locked out.

After cap-triggered shutdown, residual issuance remains disabled until:
- Reserve balance reaches at least 75% of its active target; and
- Unissued headroom reaches at least 75% of its active target.

At initial targets, these levels are 592,500 RTNC in reserve and
750,000 RTNC of headroom.
Meeting both levels re-arms support; it does not automatically mint.
Separate shortfall and reserve conditions must still be satisfied.

## Supply accounting and emergency protection

- Reserve coins and immature miner rewards count as outstanding.
- Count new rewards when their blocks are accepted.
- Reward maturity changes spendability, not outstanding supply.
- Reserve transfers and fee payments do not create supply headroom.
- Verified burns reduce outstanding supply.
- Burns do not reverse cumulative primary-issuance milestones.
- Validate supply changes atomically; never accept an overshoot
  on the promise of a later burn.
- Any emergency reserve-burn offset requires separate, exact rules.
- Reserve coins used for a burn cannot also fund a payout.
- Missing issuance state must never be treated as zero.
- Reorganizations must restore the corresponding branch accounting.

## Required specification and evidence

Define fee measurement windows, activation and exit conditions,
ramp arithmetic, protected floor, ordinary refill rules, recovery
allocation boundaries, target-completion redistribution, atomic-unit
rounding, parameter-change authority, and depleted-reserve behaviour.

Publish exact balances, targets, receipts, payouts, burns, issuance,
headroom, support state, and parameter changes.

Test downturn, recovery, second downturn, threshold oscillation,
partial funding, cap boundaries, immature rewards, reorganizations,
restart, and interrupted persistence.

The existing reserve reference and stress scripts demonstrate an
earlier fees-first accounting model. They do not implement this policy.
