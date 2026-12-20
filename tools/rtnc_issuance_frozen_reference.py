#!/usr/bin/env python3
"""Integer-only evaluator of frozen Candidate B data. NOT active consensus.

Never imports or regenerates the floating-point curve. Python // is FLOOR
division, including negative numerators; a C++ port must preserve that rule.
Heights 1..42,076,800 receive scheduled primary rewards; genesis contributes
zero. This models maximum scheduled issuance assuming full claims, excluding
fees, burns, residual issuance, reserve support and outstanding-supply clipping.
"""

from bisect import bisect_right
import hashlib
import json
from pathlib import Path

TABLE_SHA256 = '65458ad1be430db38f7d0035278b0edf0c3f80914cbea997130bbae561a19280'
COIN = 100_000_000
END = 42_076_800
FINAL = 75_000_000
TARGETS = ((2_945_376, 300_000_000_000_000_000),
           (7_363_440, 600_000_000_000_000_000),
           (21_038_400, 900_000_000_000_000_000),
           (END, 999_900_000_000_000_000))


def require(condition, message):
    if not condition:
        raise AssertionError(message)


def floor_sum(n, m, a, b):
    if n < 0 or m <= 0:
        raise ValueError('Invalid floor-sum domain')
    qa, a = divmod(a, m)
    qb, b = divmod(b, m)
    result = qa*n*(n-1)//2 + qb*n
    while True:
        if a >= m:
            result += n*(n-1)*(a//m)//2
            a %= m
        if b >= m:
            result += n*(b//m)
            b %= m
        y = a*n+b
        if y < m:
            return result
        n, b = divmod(y, m)
        m, a = a, m


def reject_float(value):
    raise ValueError('Non-integer number in frozen table: '+value)


class Schedule:
    def __init__(self):
        raw = Path(__file__).with_name('rtnc_issuance_frozen_table.json').read_bytes()
        require(hashlib.sha256(raw).hexdigest() == TABLE_SHA256,
                'Frozen table checksum mismatch')
        data = json.loads(raw, parse_float=reject_float, parse_constant=reject_float)
        require(data['schema'] == 1 and data['source_commit'] == 'c5fe20e70b',
                'Unexpected schema or source')
        require((data['coin'], data['end_height'], data['final_reward']) ==
                (COIN, END, FINAL), 'Unexpected schedule parameters')
        require(data['targets'] == [list(t) for t in TARGETS], 'Unexpected targets')
        self.knots = data['knots']
        self.corrections = data['corrections']
        require(all(len(row) == 2 and all(type(v) is int for v in row)
                    for row in self.knots), 'Malformed knots')
        require(all(len(row) == 3 and all(type(v) is int for v in row)
                    for row in self.corrections), 'Malformed corrections')
        self.xs = [x for x, _ in self.knots]
        self.ys = [y for _, y in self.knots]
        require(self.xs[0] == 0 and self.xs[-1] == END-1, 'Endpoint indexes')
        require(self.ys[0] == 104_613_297_340 and self.ys[-1] == FINAL,
                'Endpoint rewards')
        require(all(a < b for a, b in zip(self.xs, self.xs[1:])), 'Knot order')
        require(all(a >= b >= FINAL for a, b in zip(self.ys, self.ys[1:])),
                'Knot reward order')
        previous = 0
        for lo, hi, _ in self.corrections:
            require(previous <= lo < hi < END-1, 'Correction window order')
            previous = hi
        self.prefix = [0]
        for i in range(len(self.xs)-1):
            n = self.xs[i+1]-self.xs[i]
            amount = n*self.ys[i]+floor_sum(n, n, self.ys[i+1]-self.ys[i], 0)
            self.prefix.append(self.prefix[-1]+amount)

    def correction(self, blocks):
        return sum(delta*max(0, min(hi-lo, blocks-lo))//(hi-lo)
                   for lo, hi, delta in self.corrections)

    def reward(self, height):
        if type(height) is not int or height < 0:
            raise ValueError('Height must be a non-negative integer')
        if height == 0 or height > END:
            return 0
        x = height-1
        i = bisect_right(self.xs, x)-1
        base = self.ys[i]
        if i < len(self.xs)-1:
            base += (self.ys[i+1]-base)*(x-self.xs[i])//(self.xs[i+1]-self.xs[i])
        return base+self.correction(height)-self.correction(height-1)

    def total(self, blocks):
        if type(blocks) is not int or blocks < 0:
            raise ValueError('Block count must be a non-negative integer')
        blocks = min(blocks, END)
        i = bisect_right(self.xs, blocks)-1
        base = self.prefix[i]
        if i == len(self.xs)-1:
            base += (blocks-self.xs[i])*self.ys[i]
        else:
            n = blocks-self.xs[i]
            width = self.xs[i+1]-self.xs[i]
            base += n*self.ys[i]+floor_sum(n, width, self.ys[i+1]-self.ys[i], 0)
        return base+self.correction(blocks)


def money(units):
    return f'{units//COIN:,}.{units%COIN:08d}'


def main():
    for n in (0, 1, 2, 9, 31):
        for m in (1, 2, 7, 19):
            for a in (-101, -7, 0, 3, 92):
                for b in (-25, 0, 17):
                    require(floor_sum(n, m, a, b) ==
                            sum((a*k+b)//m for k in range(n)), 'Floor sum')
    s = Schedule()
    require(s.total(0) == 0 and s.reward(0) == 0, 'Genesis must issue zero')
    require(s.reward(END) == FINAL and s.reward(END+1) == 0, 'Final boundary')
    require(s.total(END+1) == s.total(END), 'Post-primary total')
    for height, target in TARGETS:
        require(s.total(height) == target, f'Exact target: {height}')

    # Between boundary points the integer correction changes by at most one
    # atomic unit per block. A base drop >=1 absorbs all such variations.
    for i in range(len(s.xs)-1):
        if any(s.xs[i] < hi and s.xs[i+1] > lo for lo, hi, _ in s.corrections):
            require((s.ys[i]-s.ys[i+1])//(s.xs[i+1]-s.xs[i]) >= 1,
                    'Slope insufficient to preserve monotonicity')
    boundaries = set(s.xs)
    for lo, hi, _ in s.corrections:
        boundaries.update((lo, hi))
    for x in boundaries:
        if 0 < x < END:
            require(s.reward(x) >= s.reward(x+1), f'Reward boundary: {x}')
        for h in (x, x+1):
            if 0 < h <= END:
                require(s.total(h)-s.total(h-1) == s.reward(h),
                        f'Total/reward consistency: {h}')
    for i in (0, len(s.xs)//2, len(s.xs)-2):
        lo, hi = s.xs[i], s.xs[i+1]
        require(sum(s.reward(h) for h in range(lo+1, hi+1)) ==
                s.total(hi)-s.total(lo), 'Direct interval summation')

    print('Frozen Candidate B: integer-only reference checks PASSED')
    print('No floating-point curve imported or evaluated.')
    print(f'{len(s.xs):,} frozen integer knots; table checksum verified.')
    print('Exact totals, reward/sum consistency and monotonicity checks passed.')
    for height, _ in TARGETS:
        print(f'Height {height:>10,d}: {money(s.total(height))} RTNC scheduled')
    print('Final primary reward:', money(s.reward(END)), 'RTNC')
    print('Primary reward after endpoint: 0; reserve/residual support excluded.')
    print('NOT consensus activation; bounded C++ arithmetic still needs verification.')


if __name__ == '__main__':
    main()
