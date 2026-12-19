#!/usr/bin/env python3
"""Exploratory issuance curve; floating-point model, not consensus code."""

from math import isclose

BLOCKS_PER_YEAR = 365.25 * 86400 / 30
YEARS = (0.0, 2.8, 7.0, 20.0, 40.0)
SUPPLY = (0, 3_000_000_000, 6_000_000_000,
          9_000_000_000, 9_999_000_000)
FINAL_REWARD = 0.75

# A symmetric smoothstep transition has mean reward (start + end)/2.
# Solve backward from the chosen final reward to match each issuance budget.
rewards = [0.0] * len(YEARS)
rewards[-1] = FINAL_REWARD

for i in range(len(YEARS) - 2, -1, -1):
    blocks = (YEARS[i + 1] - YEARS[i]) * BLOCKS_PER_YEAR
    mean = (SUPPLY[i + 1] - SUPPLY[i]) / blocks
    rewards[i] = 2 * mean - rewards[i + 1]

assert all(r > 0 for r in rewards)
assert all(a >= b for a, b in zip(rewards, rewards[1:]))


def evaluate(year):
    assert YEARS[0] <= year <= YEARS[-1]
    for i in range(len(YEARS) - 1):
        if year <= YEARS[i + 1]:
            duration = YEARS[i + 1] - YEARS[i]
            u = (year - YEARS[i]) / duration
            start, end = rewards[i], rewards[i + 1]
            shape = 3 * u**2 - 2 * u**3
            reward = start + (end - start) * shape

            # Integral of the reward shape, converted to issued coins.
            integral = start * u + (end - start) * (u**3 - u**4 / 2)
            issued = SUPPLY[i] + duration * BLOCKS_PER_YEAR * integral
            return issued, reward
    raise AssertionError("Missing interval")


for year, target, reward in zip(YEARS, SUPPLY, rewards):
    actual, actual_reward = evaluate(year)
    assert isclose(actual, target, rel_tol=0, abs_tol=0.01)
    assert isclose(actual_reward, reward, rel_tol=0, abs_tol=1e-8)

previous_supply = -1.0
previous_reward = float("inf")
for sample in range(4001):
    issued, reward = evaluate(sample / 100)
    assert issued >= previous_supply
    assert reward <= previous_reward + 1e-8
    assert reward >= FINAL_REWARD - 1e-8
    assert issued <= SUPPLY[-1] + 0.01
    previous_supply, previous_reward = issued, reward

print("Milestone and sampled monotonicity checks passed.")
print("\nYear       Issued RTNC       Subsidy/block")
for year in (0, 1, 2, 2.8, 5, 7, 10, 15, 20, 25, 30,
             35, 36, 37, 38, 39, 39.5, 39.9, 40):
    issued, reward = evaluate(year)
    print(f"{year:5.1f}  {issued:17,.2f}  {reward:15.8f}")

print("\nFinal five years: annual issuance and reward reduction")
for year in range(35, 40):
    s0, r0 = evaluate(year)
    s1, r1 = evaluate(year + 1)
    print(
        f"{year}-{year+1}: {s1-s0:,.2f} RTNC issued; "
        f"reward {r0:.8f} -> {r1:.8f} "
        f"({100*(r0-r1)/r0:.2f}% reduction)"
    )

print("\nExpected timing assumes 30-second average blocks.")
print("Fees are additional; reserve/residual support is not modelled here.")
print("Endpoint subsidy is 0.75; primary issuance then stops.")
print("This does not establish an unconditional post-primary payout.")
print("Production requires integer rules and exact final-block handling.")
