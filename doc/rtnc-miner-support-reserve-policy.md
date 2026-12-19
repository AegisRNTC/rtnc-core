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
- Selected modelling thresholds: residual issuance starts ramping at
  60% reserve funding; ordinary reserve withdrawals stop at 30%.
- The combined candidate uses a linear issuance-share ramp between
  those levels. Its exact production arithmetic remains to be specified.
- A separate reduced-support exception may draw below 30%, stopping
  at a final protected floor of 10%.
- At the hard cap, residual issuance stops.
- After support is unavailable, miner payouts depend on fees.
- Do not confiscate already accepted miner rewards.

## Recovery and reactivation

Recovery rebuilds reserve funding and unissued headroom together.
This replaces the earlier percentage staircase.

- Available fees fund the 0.75-RTNC base payout first.
- Split surplus fees 50% to reserve funding and 50% to recovery burns.
- Clip each allocation at its respective active target.
- In the candidate model, clipped allocations return to miners;
  the other recovery allocation retains its half of surplus.
- Once both targets are restored, all fees go to miners.
- If fees do not cover the base and ordinary support is unavailable,
  miners receive available fees only; no unfunded payout is promised.
- A fee unit can fund a miner payment, reserve credit, or burn only once.
- Atomic-unit remainder rules require explicit specification;
  the candidate model assigns an odd surplus unit to burning.

After cap-triggered shutdown, residual issuance remains disabled until:
- Reserve balance reaches at least 75% of its active target; and
- Unissued headroom reaches at least 75% of its active target.

At initial targets, these levels are 592,500 RTNC in reserve and
750,000 RTNC of headroom.
Meeting both levels re-arms support; it does not automatically mint.
Separate shortfall and reserve conditions must still be satisfied.

## Reduced support during cap lockout

- Start a fresh observation window only when residual issuance stops
  at the outstanding-supply cap.
- Earlier fee history cannot shorten this waiting period.
- Intended observation duration: 12 hours.
- The candidate model uses 1,440 subsequent blocks at the planned
  30-second interval; this does not guarantee 12 elapsed hours.
- Candidate trigger: fees across the completed observation window
  average less than 0.375 RTNC per block.
- Literal zero fees was tested but is not the preferred candidate:
  even negligible nonzero fees prevent its activation.
- While residual issuance remains locked out and the window qualifies,
  reserve payments top up current fees toward 0.375 RTNC per block.
- Do not add 0.375 on top of current fees.
- Stop reserve withdrawals at 10% of the active target.
- At the initial target, the ordinary cutoff is 237,000 RTNC and the
  final floor is 79,000 RTNC.
- If reserve capacity is insufficient, pay only available support.
- Residual issuance remains subject to the separate 75% reactivation gate.

This is an exception to the ordinary 30% withdrawal cutoff.
The exact trigger, window timing, and exit behaviour require final
specification and testing before consensus integration.

## Supply accounting and emergency protection

- Reserve coins and immature miner rewards count as outstanding.
- Count new rewards when their blocks are accepted.
- Reward maturity changes spendability, not outstanding supply.
- Reserve transfers and fee payments do not create supply headroom.
- Verified burns reduce outstanding supply.
- Burns do not reverse cumulative primary-issuance milestones.
- Validate supply changes atomically; never accept an overshoot
  on the promise of a later burn.
- Reserve holdings must not be burned to offset new issuance.
- Recovery burns use only the prescribed surplus transaction fees.
- Limit new issuance to available headroom before block acceptance.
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
