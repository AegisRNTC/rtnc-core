#!/usr/bin/env python3
"""Earlier fees-first reserve scenarios; not the revised support policy.

Excludes residual issuance, protected floors, recovery burns, and reactivation.
Retained as an isolated accounting example, not a full-system qualification.
"""

from rtnc_reserve_reference import COIN, settle

TARGET = 790_000 * COIN
DAILY_BASE = 2880 * 75_000_000  # 0.75 RTNC per planned 30-second block


def simulate(start, phases):
    reserve = start
    total_fees = total_paid = total_bonus = total_shortfall = 0
    first_shortfall = None
    day = 0

    for days, daily_fees in phases:
        for _ in range(days):
            day += 1
            paid, bonus, end, shortfall = settle(
                reserve, daily_fees, DAILY_BASE, TARGET
            )
            assert reserve + daily_fees == end + paid + bonus
            assert paid + shortfall == DAILY_BASE
            assert min(paid, bonus, end, shortfall) >= 0

            if shortfall and first_shortfall is None:
                first_shortfall = day

            reserve = end
            total_fees += daily_fees
            total_paid += paid
            total_bonus += bonus
            total_shortfall += shortfall

    assert start + total_fees == reserve + total_paid + total_bonus
    assert total_paid + total_shortfall == day * DAILY_BASE
    return reserve, total_bonus, total_shortfall, first_shortfall


def report(label, result):
    reserve, bonus, shortfall, first = result
    print(label)
    print(f"  Ending reserve: {reserve / COIN:,.2f} RTNC")
    print(f"  Miner bonuses: {bonus / COIN:,.2f} RTNC")
    print(f"  Unfunded base payout: {shortfall / COIN:,.2f} RTNC")
    print(f"  First shortfall day: {first if first else 'none'}")


if __name__ == "__main__":
    zero = simulate(TARGET, [(730, 0)])
    assert zero == (0, 0, 786_800 * COIN, 366)
    report("Two years with zero fees", zero)

    half = simulate(TARGET, [(732, DAILY_BASE // 2)])
    assert half == (0, 0, 560 * COIN, 732)
    report("Fees cover half the base payout for 732 days", half)

    covered = simulate(TARGET, [(730, DAILY_BASE)])
    assert covered == (TARGET, 0, 0, None)
    report("Two years with fees exactly covering the base payout", covered)

    recovery = simulate(TARGET, [
        (180, 0),
        (180, DAILY_BASE * 2),
        (30, DAILY_BASE * 2),
    ])
    assert recovery == (TARGET, 64_800 * COIN, 0, None)
    report("180-day downturn, 180-day refill, then 30-day surplus", recovery)

    print("All scenario and conservation checks passed.")
    print("Daily accounting model; no new issuance or burns.")
