#!/usr/bin/env python3
"""Edge checks for the candidate model; not consensus qualification."""

from rtnc_support_combined import (
    Model, State, TARGET, CAP, COIN, HEADROOM,
    PER_DAY, WINDOW, BASE, PARTIAL, ORDINARY_FLOOR, FINAL_FLOOR,
)


def locked_model():
    return Model(State(ORDINARY_FLOOR, CAP, False))


def trigger_checks():
    for fee, expected_draw in (
        (PARTIAL - 1, 1),
        (PARTIAL, 0),
        (PARTIAL + 1, 0),
    ):
        model = locked_model()
        for _ in range(WINDOW):
            assert model.tick(fee)[3] == 0
        result = model.tick(fee)
        assert result[3] == expected_draw
        assert result[1] == 0

    # Alternating either side gives exactly the threshold average.
    model = locked_model()
    start = model.state.reserve
    for block in range(WINDOW * 10):
        fee = PARTIAL - 1 if block % 2 == 0 else PARTIAL + 1
        result = model.tick(fee)
        assert result[1] == result[3] == 0
    assert model.state.reserve == start
    print("Below/equal/above threshold and alternating-fee checks passed.")


def interrupted_recovery():
    for recovery_days, expected_armed in ((200, False), (232, True)):
        model = locked_model()

        for _ in range(60 * PER_DAY):
            model.tick(0)
        for _ in range(recovery_days * PER_DAY):
            model.tick(BASE * 4)

        assert model.state.armed == expected_armed
        start_reserve = model.state.reserve
        start_supply = model.state.supply
        total_mint = emergency = shortfall = 0
        first_emergency = None

        for block in range(180 * PER_DAY):
            result = model.tick(0)
            miners, mint, burn, draw, gate, stop = result
            total_mint += mint
            emergency += draw
            shortfall += max(0, BASE - miners)

            if draw and first_emergency is None:
                first_emergency = block + 1

            if not expected_armed:
                assert mint == burn == 0
                assert miners <= PARTIAL
                assert not model.state.armed
                assert model.state.supply == start_supply
            else:
                assert miners == BASE

        assert model.state.reserve >= FINAL_FLOOR
        if not expected_armed:
            assert start_reserve - model.state.reserve == emergency

        wait = (
            f"{first_emergency / 120:.2f} planned hours"
            if first_emergency is not None else "not used"
        )
        print(
            f"Recovery interrupted after {recovery_days} days: "
            f"armed={expected_armed}; "
            f"minted={total_mint / COIN:,.2f}; "
            f"emergency paid={emergency / COIN:,.2f}; "
            f"unfunded full base={shortfall / COIN:,.2f} RTNC"
        )
        print(f"  First emergency payment: {wait}")


if __name__ == "__main__":
    trigger_checks()
    interrupted_recovery()
    print("Candidate edge checks passed.")
