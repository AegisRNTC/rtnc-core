#!/usr/bin/env python3
"""Candidate emergency rules; standalone modelling, not consensus code."""

from collections import deque
from rtnc_support_cycle import State, step, BASE, TARGET
from rtnc_reserve_reference import COIN

BLOCKS_PER_DAY = 2880
WINDOW = 1440
PARTIAL = 37_500_000  # 0.375 RTNC per block


def emergency(start, mode, fee, limit=300 * BLOCKS_PER_DAY):
    reserve = start
    floor = TARGET // 10
    history = deque()
    fee_sum = 0
    first_support = None
    total_draw = 0

    for block in range(1, limit + 1):
        # Only previously observed blocks determine eligibility.
        eligible = len(history) == WINDOW and (
            fee_sum == 0 if mode == "zero"
            else fee_sum < PARTIAL * WINDOW
        )
        old = reserve
        draw = min(
            max(0, PARTIAL - fee),
            reserve - floor,
        ) if eligible else 0

        reserve -= draw
        paid = fee + draw
        total_draw += draw

        assert reserve >= floor
        assert old + fee == reserve + paid
        assert draw <= max(0, PARTIAL - fee)

        if draw and first_support is None:
            first_support = block

        history.append(fee)
        fee_sum += fee
        if len(history) > WINDOW:
            fee_sum -= history.popleft()

        if reserve == floor:
            return first_support, block, total_draw

    return first_support, None, total_draw


def checks():
    start = TARGET * 30 // 100

    for mode in ("zero", "low"):
        first, end, drawn = emergency(start, mode, 0)
        assert first == WINDOW + 1
        assert end is not None
        assert drawn == TARGET * 20 // 100

        first, _, drawn = emergency(start, mode, PARTIAL, WINDOW * 2)
        assert first is None and drawn == 0

    # Tiny nonzero fees prevent a literal-zero trigger.
    first, _, drawn = emergency(start, "zero", 1, WINDOW * 2)
    assert first is None and drawn == 0

    # The low-income rule still recognizes that shortfall.
    first, _, drawn = emergency(start, "low", 1, WINDOW * 2)
    assert first == WINDOW + 1 and drawn > 0

    # The final protected floor cannot fund payouts.
    first, _, drawn = emergency(TARGET // 10, "low", 0)
    assert first is None and drawn == 0
    print("Trigger-boundary, payout and conservation checks passed.")


if __name__ == "__main__":
    checks()

    for upper, ordinary_floor in ((60, 30), (50, 20)):
        state = State()
        cap_day = None
        for day in range(1, 901):
            result = step(state, 0, upper, ordinary_floor)
            if result["cap_stop"]:
                cap_day = day
                break
        assert cap_day is not None

        emergency_budget = TARGET * (ordinary_floor - 10) // 100
        print(f"\nCandidate {upper}/{ordinary_floor}/10")
        print(f"  Ordinary-support cap shutdown: day {cap_day}")
        print(
            f"  Emergency budget from ordinary floor: "
            f"{emergency_budget / COIN:,.2f} RTNC"
        )

        # Isolate emergency support starting exactly at ordinary floor.
        # No recovery deposits, burns, or residual issuance in this stage.
        start = TARGET * ordinary_floor // 100
        for label, fee in (
            ("zero fees", 0),
            ("one atomic unit per block", 1),
            ("fees cover 25% of reduced payout", PARTIAL // 4),
        ):
            for mode in ("zero", "low"):
                first, end, drawn = emergency(start, mode, fee)
                duration = (
                    f"{(end - first + 1) / BLOCKS_PER_DAY:.2f} payout days"
                    if end is not None and first is not None
                    else "not exhausted within 300 days"
                )
                print(
                    f"  {label}; trigger={mode}: "
                    f"first support block={first}; "
                    f"drawn={drawn / COIN:,.2f}; {duration}"
                )

    print("\nCandidate comparison complete; no monetary rules activated.")
