"""Standalone reserve accounting reference; not consensus code."""
from itertools import product

COIN = 100_000_000
CAP = 10_000_000_000 * COIN

def settle(reserve, fees, base, target):
    # All amounts are integer atomic units.
    # No issuance, burning, or automatic release of existing excess reserves.
    for value in (reserve, fees, base, target):
        if type(value) is not int or not 0 <= value <= CAP:
            raise ValueError("Amounts must be integer atomic units within range")

    from_fees = min(fees, base)
    draw = min(reserve, base - from_fees)
    base_paid = from_fees + draw
    after_draw = reserve - draw
    fees_left = fees - from_fees
    retained = min(fees_left, max(0, target - after_draw))
    bonus = fees_left - retained
    return base_paid, bonus, after_draw + retained, base - base_paid

def self_check():
    # Results: base paid, bonus, ending reserve, unfunded base.
    cases = (
        ((0, 10, 6, 100), (6, 0, 4, 0)),
        ((100, 10, 6, 100), (6, 4, 100, 0)),
        ((100, 2, 6, 100), (6, 0, 96, 0)),
        ((2, 1, 6, 100), (3, 0, 0, 3)),
        ((120, 10, 6, 100), (6, 4, 120, 0)),
        ((99, 10, 6, 100), (6, 3, 100, 0)),
        ((100, 0, 0, 100), (0, 0, 100, 0)),
    )
    for args, expected in cases:
        assert settle(*args) == expected

    count = 0
    for reserve, fees, base, target in product(
        (0,1,99,100,101), (0,1,5,6,7,100),
        (0,1,6,100), (0,1,100,200)
    ):
        paid, bonus, end, shortfall = settle(reserve, fees, base, target)
        assert reserve + fees == end + paid + bonus
        assert paid + shortfall == base
        assert min(paid, bonus, end, shortfall) >= 0
        assert not bonus or end >= target
        assert end <= max(reserve, target)
        count += 1

    for bad in (-1, CAP+1, True, 0.5):
        for pos in range(4):
            args = [100,10,6,100]
            args[pos] = bad
            try:
                settle(*args)
            except ValueError:
                pass
            else:
                raise AssertionError("Invalid input accepted")

    print(f"Passed: {len(cases)} explicit cases and {count} conservation cases.")

if __name__ == "__main__":
    self_check()
    per_day = 2880 * 75_000_000
    print(f"Upper planning payout: {per_day // COIN:,} RTNC/day")
    for reserve in (790_000, 1_576_800):
        print(f"{reserve:,} RTNC covers {reserve * COIN / per_day:.2f} days with no income.")
    print("Standalone reference only; consensus rules unchanged.")
