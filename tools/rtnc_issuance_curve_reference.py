#!/usr/bin/env python3
"""Selected Candidate B: exploratory floating-point model, NOT consensus code.

Selected by Mike on 2026-12-19. Candidate A is retained separately.
Years are expected timing at 30-second average blocks, not calendar rules.
The 0.75 endpoint is the final primary subsidy, not a post-primary guarantee.
"""

from math import exp, isclose, isfinite

BLOCKS_PER_YEAR = 1_051_920
YEARS = (0.0, 2.8, 7.0, 20.0, 40.0)
SUPPLY = (0, 3_000_000_000, 6_000_000_000,
          9_000_000_000, 9_999_000_000)
FINAL_REWARD = 0.75
CENTRES = (5.839543864048188, 7.401454093959123,
           15.810046890289666, 30.65904688771751)
WIDTHS = (1.0431763856962215, 1.6914397346066004,
          5.435042185252364, 4.865189640630036)
AMPLITUDES = (587.0267683005989, 130.37214486929315,
              177.47303264741424, 150.51102758333158)


def logistic(x):
    return 1.0 / (1.0 + exp(-x))


COMPONENTS = tuple(
    (c, w, a, logistic((c - 40.0) / w),
     logistic(c / w) - logistic((c - 40.0) / w))
    for c, w, a in zip(CENTRES, WIDTHS, AMPLITUDES)
)


def reward(year):
    if not isfinite(year) or not 0.0 <= year <= 40.0:
        raise ValueError('Reference domain is years 0 through 40 inclusive')
    return FINAL_REWARD + sum(
        a * ((logistic((c - year) / w) - endpoint) / scale)**2
        for c, w, a, endpoint, scale in COMPONENTS
    )


def issued(year, panels=8192):
    """Composite Simpson integration, for exploration only."""
    reward(year)
    if panels <= 0 or panels % 2:
        raise ValueError('Integration panel count must be positive and even')
    if year == 0.0:
        return 0.0
    h = year / panels
    total = reward(0.0) + reward(year)
    for i in range(1, panels):
        total += (4 if i % 2 else 2) * reward(i * h)
    return total * h / 3.0 * BLOCKS_PER_YEAR


def check(condition, message):
    if not condition:
        raise AssertionError(message)


def main():
    for year, target in zip(YEARS, SUPPLY):
        actual = issued(year)
        refined = issued(year, panels=16384)
        check(abs(actual - refined) < 0.01,
              f'Integration convergence: {year}')
        check(isclose(refined, target, rel_tol=0, abs_tol=0.05),
              f'Milestone {year}: {refined} versus {target}')

    previous = float('inf')
    for sample in range(40001):
        current = reward(sample / 1000)
        check(isfinite(current), 'Non-finite reward')
        check(FINAL_REWARD <= current <= previous + 1e-10,
              f'Reward floor or monotonicity: sample {sample}')
        previous = current
    check(reward(40.0) == FINAL_REWARD, 'Final reward mismatch')

    print('SELECTED: Candidate B (2026-12-19)')
    print('Milestones, integration convergence and sampled reward checks passed.')
    print('Positive reward implies increasing integrated issuance.')

    print('\nMilestone year       Issued RTNC       Target error RTNC')
    for year, target in zip(YEARS, SUPPLY):
        actual = issued(year, panels=16384)
        print(f'{year:14.1f}  {actual:18,.4f}  {actual-target:+18.6f}')

    print('\nYear      Subsidy/block     Drop from preceding year')
    for year in range(41):
        current = reward(year)
        change = '--' if year == 0 else f'{100*(1-current/reward(year-1)):.2f}%'
        print(f'{year:4d}  {current:17.8f}  {change:>27}')

    print('\nYears are estimates at 30-second average blocks.')
    print('Primary issuance ends at 9.999B; final primary subsidy: 0.75.')
    print('The outstanding-supply hard cap remains 10B, not 9.999B.')
    print('Fees, reserve support and residual issuance are excluded.')
    print('No hardware transition is enforced by this curve.')
    print('Production needs deterministic integer/block-height rules,')
    print('exact totals and final-block clipping; these are not implemented here.')


if __name__ == '__main__':
    main()
