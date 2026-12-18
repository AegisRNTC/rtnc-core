# RTNC exact block-reward policy

Approved by Aegis on December 18, 2026.

## Required behaviour

- Each block must account for the exact consensus-calculated subsidy
  and applicable transaction fees.
- Every mandatory reward allocation must receive its prescribed amount.
- Underpayment and overpayment both invalidate the block.
- Allocation rounding must use a specified deterministic integer rule.
  Every remaining atomic unit must be assigned explicitly.
- An invalid underpaying block must not advance issuance counters.
- Transaction fees transfer existing coins and must not be counted
  as newly issued coins.
- Chain reorganizations must reverse the disconnected blocks'
  issuance and accounting changes before applying the replacement chain.
- Burns must not reset cumulative primary-issuance milestones.

## Implementation requirements

- Calculate rewards from the parent block's consensus state.
- Check aggregate supply limits independently of amount-range checks.
- Apply any final supply-boundary clipping before checking exact payment.
- Define any genesis or other exceptions explicitly; no implicit bypasses.
- Independently test correct payment, one-unit underpayment and
  overpayment, incorrect allocations, rounding boundaries, and reorgs.
- Test mining templates against the same rules enforced by validation.

## Outstanding specification

The deterministic issuance curve, allocation remainder rule, and
treatment of any future fee burns or internal pool credits must be
specified before consensus integration. Exploratory curve coefficients
are not approved production constants.

This document records policy. It does not activate consensus changes.
