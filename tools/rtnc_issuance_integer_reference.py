#!/usr/bin/env python3
"""Candidate B integer-interpolation experiment; NOT active consensus.

Offline knot generation uses the selected floating-point reference.
Evaluation and summation of those integer knots use integer arithmetic only.
Small integer corrections within milestone intervals enforce exact budgets.
Genesis pays zero. Heights 1..42,076,800 are the model's primary schedule.
The first and final rewards sample reference years 0 and 40 respectively.
Mapping h to year: 40*(h-1)/(42,076,800-1), inclusive endpoints.
Unclaimed rewards, reserve support and aggregate supply are not modelled.
"""

from bisect import bisect_right
from decimal import Decimal
from rtnc_issuance_curve_reference import reward

COIN = 100_000_000
BLOCKS_PER_YEAR = 1_051_920
END = 40 * BLOCKS_PER_YEAR
STEP = 2880  # One expected day; interpolation still changes each block.
TARGETS = (
    (2_945_376, 3_000_000_000 * COIN),
    (7_363_440, 6_000_000_000 * COIN),
    (21_038_400, 9_000_000_000 * COIN),
    (END, 9_999_000_000 * COIN),
)


def floor_sum(n, m, a, b):
    """Exact sum of floor((a*k+b)/m), k=0..n-1; signed a and b."""
    if n < 0 or m <= 0:
        raise ValueError('Invalid floor-sum domain')
    qa, a = divmod(a, m)
    qb, b = divmod(b, m)
    total = qa * n * (n - 1) // 2 + qb * n
    while True:
        if a >= m:
            total += (n - 1) * n * (a // m) // 2
            a %= m
        if b >= m:
            total += n * (b // m)
            b %= m
        y = a * n + b
        if y < m:
            return total
        n, b = divmod(y, m)
        m, a = a, m


def money(units):
    return f'{Decimal(units) / Decimal(COIN):,.8f}'


def main():
    # Check the exact-sum primitive against direct enumeration.
    for n in (0, 1, 2, 9, 31):
        for m in (1, 2, 7, 19):
            for a in (-101, -7, 0, 3, 92):
                for b in (-25, 0, 17):
                    expected = sum((a*k+b)//m for k in range(n))
                    if floor_sum(n, m, a, b) != expected:
                        raise AssertionError('Integer summation mismatch')

    xs = sorted(set(range(0, END, STEP)) | {END - 1} |
                {height for height, _ in TARGETS if height < END})
    ys = [round(reward(40*x/(END-1)) * COIN) for x in xs]
    if ys[-1] != 75_000_000:
        raise AssertionError('Final reward mismatch')
    if not all(a >= b >= 75_000_000 for a, b in zip(ys, ys[1:])):
        raise AssertionError('Knot monotonicity or floor mismatch')

    def base_at(height):
        if height <= 0 or height > END:
            return 0
        x = height - 1
        i = bisect_right(xs, x) - 1
        if i == len(xs) - 1:
            return ys[i]
        return ys[i] + (ys[i+1]-ys[i])*(x-xs[i])//(xs[i+1]-xs[i])

    def base_total(blocks):
        result = 0
        for i in range(len(xs)-1):
            width = xs[i+1] - xs[i]
            count = max(0, min(width, blocks-xs[i]))
            result += count*ys[i] + floor_sum(count, width, ys[i+1]-ys[i], 0)
        if blocks == END:
            result += ys[-1]
        return result

    corrections = []
    previous_height = previous_target = 0
    for height, target in TARGETS:
        span = height - previous_height
        lo = previous_height + span // 10
        hi = height - span // 10
        delta = target - previous_target - (base_total(height)-base_total(previous_height))
        corrections.append((lo, hi, delta))
        previous_height, previous_target = height, target

    def correction_prefix(blocks):
        return sum(delta * max(0, min(hi-lo, blocks-lo)) // (hi-lo)
                   for lo, hi, delta in corrections)

    def at(height):
        if height <= 0 or height > END:
            return 0
        return base_at(height) + correction_prefix(height)-correction_prefix(height-1)

    def total(blocks):
        return base_total(blocks) + correction_prefix(blocks)

    # Correction increments vary by at most one atomic unit within windows.
    # Verify that the base drop absorbs that variation on every interval.
    for i in range(len(xs)-1):
        if any(xs[i] < hi and xs[i+1] > lo for lo, hi, _ in corrections):
            if (ys[i]-ys[i+1]) // (xs[i+1]-xs[i]) < 1:
                raise AssertionError('Insufficient slope inside correction window')
    boundaries = set(xs)
    for lo, hi, _ in corrections:
        boundaries.update((lo, hi))
    for x in boundaries:
        if 0 < x < END and at(x) < at(x+1):
            raise AssertionError(f'Corrected boundary monotonicity: {x}')
    for height, target in TARGETS:
        if total(height) != target:
            raise AssertionError('Exact milestone budget mismatch')
    if at(END) != 75_000_000:
        raise AssertionError('Corrected final reward mismatch')

    # Exhaust every block in representative early/middle/final intervals.
    for i in (0, len(xs)//2, len(xs)-2):
        start, stop = xs[i], xs[i+1]
        direct = sum(at(x+1) for x in range(start, stop))
        if total(stop)-total(start) != direct:
            raise AssertionError('Schedule sum mismatch')
    # Within each interval floor interpolation preserves descending order.
    for i in range(len(xs)-1):
        if at(xs[i]+1) < at(xs[i+1]) or at(xs[i+1]) < at(xs[i+1]+1):
            raise AssertionError('Boundary monotonicity mismatch')
    if at(0) != 0 or at(END+1) != 0:
        raise AssertionError('Primary schedule bounds mismatch')

    print('Candidate B: corrected integer prototype; NOT consensus code')
    print(f'{len(xs):,} offline-generated integer knots; exact integer sums.')
    print('Integer summation, representative intervals and boundary checks passed.')
    print('Monotone interpolation between knots; minimum primary reward 0.75.')
    print('\nHeight          Scheduled RTNC           Difference from target RTNC')
    for height, target in TARGETS:
        actual = total(height)
        print(f'{height:10,d}  {money(actual):>25}  {money(actual-target):>32}')
    print('\nFirst primary reward:', money(at(1)))
    print('Final primary reward:', money(at(END)))
    print('After primary ends:', money(at(END+1)), '(primary component only)')
    print('\nAll milestone budgets are exact in atomic units.')
    print('Corrections are distributed across the middle 80% of each phase.')
    print('The final primary reward remains exactly 0.75 RTNC.')
    print('Maximum per-block correction:', money(max(
        (abs(d)+hi-lo-1)//(hi-lo) for lo, hi, d in corrections)))
    print('No consensus source files or chain data are modified.')


if __name__ == '__main__':
    main()
