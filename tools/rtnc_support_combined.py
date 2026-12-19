#!/usr/bin/env python3
"""Combined candidate model; not activated consensus rules."""

from collections import deque
from rtnc_support_cycle import State, TARGET, HEADROOM
from rtnc_reserve_reference import COIN, CAP

PER_DAY = 2880
WINDOW = 1440
BASE = 75_000_000
PARTIAL = 37_500_000
UPPER = TARGET * 60 // 100
ORDINARY_FLOOR = TARGET * 30 // 100
FINAL_FLOOR = TARGET * 10 // 100


class Model:
    def __init__(self, state=None):
        self.state = state if state is not None else State()
        self.history = deque()
        self.fee_sum = 0

    def tick(self, fees):
        s = self.state
        old_reserve, old_supply = s.reserve, s.supply
        was_armed = s.armed
        cap_stopped = False
        mint = burn = draw = credit = emergency_draw = 0

        low_window = (
            len(self.history) == WINDOW
            and self.fee_sum < PARTIAL * WINDOW
        )

        if was_armed and fees < BASE:
            gap = BASE - fees
            progress = max(0, min(
                UPPER - ORDINARY_FLOOR, UPPER - s.reserve
            ))
            desired = gap * progress // (UPPER - ORDINARY_FLOOR)
            mint = min(desired, CAP - s.supply)
            draw = min(
                gap - mint, max(0, s.reserve - ORDINARY_FLOOR)
            )
            mint += min(
                gap - mint - draw, CAP - s.supply - mint
            )
            s.reserve -= draw
            s.supply += mint
            miners = fees + draw + mint
            if s.supply == CAP:
                s.armed = False
                cap_stopped = True
        else:
            # Recovery: base from fees first, then split surplus.
            surplus = max(0, fees - BASE)
            planned_credit = surplus // 2
            planned_burn = surplus - planned_credit
            credit = min(planned_credit, TARGET - s.reserve)
            burn = min(
                planned_burn,
                max(0, s.supply - (CAP - HEADROOM)),
            )
            s.reserve += credit
            s.supply -= burn
            miners = fees - credit - burn

            # Reduced support is an exception during issuance lockout.
            if not was_armed and low_window and fees < PARTIAL:
                emergency_draw = min(
                    PARTIAL - fees,
                    max(0, s.reserve - FINAL_FLOOR),
                )
                draw = emergency_draw
                s.reserve -= draw
                miners += draw

            if (
                not s.armed
                and s.reserve * 100 >= TARGET * 75
                and (CAP - s.supply) * 100 >= HEADROOM * 75
            ):
                s.armed = True

        assert FINAL_FLOOR <= s.reserve <= TARGET
        assert s.reserve <= s.supply <= CAP
        assert s.supply == old_supply + mint - burn
        assert s.reserve == old_reserve - draw + credit
        assert miners + credit + burn == fees + draw + mint
        assert not (mint and burn)
        assert was_armed or mint == 0
        assert emergency_draw <= max(0, PARTIAL - fees)

        if cap_stopped:
            # Observe only blocks following cap-triggered shutdown.
            self.history.clear()
            self.fee_sum = 0
        else:
            self.history.append(fees)
            self.fee_sum += fees
            if len(self.history) > WINDOW:
                self.fee_sum -= self.history.popleft()

        return (
            miners, mint, burn, emergency_draw,
            not was_armed and s.armed,
            was_armed and not s.armed,
        )


def checks():
    model = Model(State(ORDINARY_FLOOR, CAP, False))
    for _ in range(WINDOW):
        assert model.tick(0)[3] == 0
    result = model.tick(0)
    assert result[0] == result[3] == PARTIAL
    assert result[1] == 0

    # Fees already meeting the reduced target require no supplement.
    model = Model(State(ORDINARY_FLOOR, CAP, False))
    for _ in range(WINDOW + 1):
        result = model.tick(PARTIAL)
        assert result[0] == PARTIAL and result[3] == 0

    # Final floor cannot fund additional support.
    model = Model(State(FINAL_FLOOR, CAP, False))
    for _ in range(WINDOW + 1):
        assert model.tick(0)[0] == 0

    # One atomic unit of issuance capacity: no cap overshoot.
    model = Model(State(ORDINARY_FLOOR, CAP - 1, True))
    result = model.tick(0)
    assert result[1] == 1
    assert model.state.supply == CAP
    assert not model.state.armed

    # Pre-shutdown low-fee history must not shorten the new wait.
    model = Model(State(ORDINARY_FLOOR, CAP - 1, True))
    model.history = deque([0] * WINDOW)
    model.fee_sum = 0
    model.tick(0)
    assert not model.state.armed
    assert len(model.history) == 0 and model.fee_sum == 0
    for _ in range(WINDOW):
        result = model.tick(0)
        assert result[0] == result[3] == 0
    result = model.tick(0)
    assert result[0] == result[3] == PARTIAL

    # Both gate conditions are required, including exact boundaries.
    for reserve, room, expected in (
        (TARGET * 75 // 100 - 1, HEADROOM * 75 // 100, False),
        (TARGET * 75 // 100, HEADROOM * 75 // 100 - 1, False),
        (TARGET * 75 // 100, HEADROOM * 75 // 100, True),
    ):
        model = Model(State(reserve, CAP - room, False))
        model.tick(0)
        assert model.state.armed == expected

    print("Combined boundary and conservation checks passed.")


def run(label, recovery_multiple, recovery_days):
    # Begin at cap shutdown, with ordinary support already stopped.
    model = Model(State(ORDINARY_FLOOR, CAP, False))
    total_mint = total_burn = 0
    print(f"\n{label}")

    phases = (
        ("60-day fee drought", 60, lambda b: 0),
        ("recovery", recovery_days, lambda b: BASE * recovery_multiple),
        ("120 days of uneven fees", 120,
         lambda b: 0 if b % PER_DAY < WINDOW else BASE * 4),
        ("900-day second drought", 900, lambda b: 0),
    )

    for name, days, fee_function in phases:
        unpaid = emergency = gates = stops = 0
        first_emergency = None
        for block in range(days * PER_DAY):
            miners, mint, burn, draw, gate, stop = model.tick(
                fee_function(block)
            )
            total_mint += mint
            total_burn += burn
            unpaid += max(0, BASE - miners)
            emergency += draw
            gates += gate
            stops += stop
            if draw and first_emergency is None:
                first_emergency = block + 1

        s = model.state
        print(
            f"  {name}: reserve={s.reserve / COIN:,.2f}; "
            f"headroom={(CAP-s.supply) / COIN:,.2f}; "
            f"armed={s.armed}"
        )
        print(
            f"    emergency paid={emergency / COIN:,.2f}; "
            f"unfunded full base={unpaid / COIN:,.2f}; "
            f"gate crossings={gates}; cap stops={stops}; "
            f"first emergency block in phase={first_emergency}"
        )

        if name == "recovery" and recovery_multiple == 4:
            assert s.reserve == TARGET
            assert CAP - s.supply == HEADROOM
            assert s.armed

    assert model.state.supply == CAP + total_mint - total_burn
    print(
        f"  Cumulative minted={total_mint / COIN:,.2f}; "
        f"burned={total_burn / COIN:,.2f} RTNC"
    )


if __name__ == "__main__":
    checks()
    run("Strong recovery: fees at 4x base", 4, 320)
    run("Slower recovery: fees at 2x base", 2, 800)
    print("\nCombined candidate runs completed.")
    print("Window uses prior blocks; no price trigger or emergency reserve burn.")
