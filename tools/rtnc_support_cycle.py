#!/usr/bin/env python3
"""Exploratory daily support model; assumptions, not consensus rules."""

from dataclasses import dataclass
from rtnc_reserve_reference import COIN, CAP

TARGET = 790_000 * COIN
HEADROOM = 1_000_000 * COIN
BASE = 2880 * 75_000_000


@dataclass
class State:
    reserve: int = TARGET
    supply: int = CAP - HEADROOM
    armed: bool = True


def step(state, fees, ramp_start, floor):
    assert type(fees) is int and fees >= 0
    assert 0 <= floor < ramp_start <= 100
    assert 0 <= state.reserve <= TARGET
    assert state.reserve <= state.supply <= CAP

    old_reserve, old_supply = state.reserve, state.supply
    was_armed = state.armed
    mint = burn = draw = credit = 0
    cap_stop = rearmed = False

    if state.armed and fees < BASE:
        mode = "support"
        shortfall = BASE - fees
        upper = TARGET * ramp_start // 100
        lower = TARGET * floor // 100

        # Linear issuance share: zero at upper, full at lower.
        progress = max(0, min(upper - lower, upper - state.reserve))
        desired_mint = shortfall * progress // (upper - lower)
        mint = min(desired_mint, CAP - state.supply)

        # Protected reserve cannot fund ordinary payments.
        draw = min(
            shortfall - mint,
            max(0, state.reserve - lower),
        )

        # If the protected floor limits the draw, use available
        # issuance capacity for the remaining base shortfall.
        extra = min(
            shortfall - mint - draw,
            CAP - state.supply - mint,
        )
        mint += extra
        state.reserve -= draw
        state.supply += mint
        miners = fees + draw + mint

        if state.supply == CAP:
            state.armed = False
            cap_stop = True
    else:
        mode = "recovery"

        # Available fees fund the base before recovery allocations.
        base_from_fees = min(fees, BASE)
        surplus = fees - base_from_fees

        planned_credit = surplus // 2
        planned_burn = surplus - planned_credit

        credit = min(planned_credit, TARGET - state.reserve)
        burn = min(
            planned_burn,
            max(0, state.supply - (CAP - HEADROOM)),
        )
        state.reserve += credit
        state.supply -= burn

        # Allocations clipped at a completed target return to miners.
        miners = fees - credit - burn

        if (
            not state.armed
            and state.reserve * 100 >= TARGET * 75
            and (CAP - state.supply) * 100 >= HEADROOM * 75
        ):
            state.armed = True
            rearmed = True

    assert 0 <= state.reserve <= TARGET
    assert state.reserve <= state.supply <= CAP
    assert state.supply == old_supply + mint - burn
    assert state.reserve == old_reserve - draw + credit
    assert miners + credit + burn == fees + draw + mint
    assert mint == 0 or was_armed
    assert not (mint and burn)

    return {
        "mode": mode,
        "mint": mint,
        "burn": burn,
        "paid": min(BASE, miners),
        "bonus": max(0, miners - BASE),
        "shortfall": max(0, BASE - miners),
        "cap_stop": cap_stop,
        "rearmed": rearmed,
    }


def run(ramp_start, floor):
    state = State()
    minted = burned = shortfall = bonus = 0
    day = 0
    cap_days, rearm_days = [], []

    phases = (
        ("first downturn", 900, 0),
        ("recovery", 1000, BASE * 4),
        ("second downturn", 900, 0),
    )

    print(f"\nCandidate ramp: {ramp_start}% to {floor}%")
    for name, days, fees in phases:
        phase_shortfall = 0
        for _ in range(days):
            day += 1
            result = step(state, fees, ramp_start, floor)
            minted += result["mint"]
            burned += result["burn"]
            shortfall += result["shortfall"]
            phase_shortfall += result["shortfall"]
            bonus += result["bonus"]
            if result["cap_stop"]:
                cap_days.append(day)
            if result["rearmed"]:
                rearm_days.append(day)

        print(
            f"  {name}: reserve={state.reserve / COIN:,.2f}; "
            f"headroom={(CAP-state.supply) / COIN:,.2f}; "
            f"unfunded base={phase_shortfall / COIN:,.2f} RTNC"
        )

        if name == "recovery":
            assert state.reserve == TARGET
            assert CAP - state.supply == HEADROOM
            assert state.armed

    assert len(cap_days) == 2
    assert len(rearm_days) == 1
    assert state.supply == CAP - HEADROOM + minted - burned
    print(f"  Cap shutdown days: {cap_days}")
    print(f"  Reactivation gate days: {rearm_days}")
    print(f"  Total minted: {minted / COIN:,.2f} RTNC")
    print(f"  Total burned: {burned / COIN:,.2f} RTNC")
    print(f"  Total bonuses: {bonus / COIN:,.2f} RTNC")
    print(f"  Total unfunded base: {shortfall / COIN:,.2f} RTNC")


def boundary_checks():
    # Locked out: one missing gate prevents reactivation.
    for reserve, headroom, expected in (
        (TARGET * 75 // 100 - 1, HEADROOM * 75 // 100, False),
        (TARGET * 75 // 100, HEADROOM * 75 // 100 - 1, False),
        (TARGET * 75 // 100, HEADROOM * 75 // 100, True),
    ):
        state = State(reserve, CAP - headroom, False)
        result = step(state, 0, 60, 30)
        assert state.armed == expected
        assert result["mint"] == result["burn"] == 0

    # Only one atomic unit of capacity remains: never overshoot.
    state = State(TARGET * 30 // 100, CAP - 1)
    result = step(state, 0, 60, 30)
    assert result["mint"] == 1
    assert result["paid"] == 1
    assert state.supply == CAP
    assert not state.armed

    # Both buffers full: all fees go to miners.
    state = State()
    result = step(state, BASE * 4, 60, 30)
    assert result["bonus"] == BASE * 3
    assert result["mint"] == result["burn"] == 0
    assert state.reserve == TARGET

    print("Boundary checks passed.")


if __name__ == "__main__":
    boundary_checks()
    run(40, 10)
    run(60, 30)
    print("\nDaily conservation and candidate-cycle checks passed.")
    print("No primary issuance, market-price trigger, or emergency reserve burn.")
    print("Daily aggregation omits within-day threshold crossings.")
