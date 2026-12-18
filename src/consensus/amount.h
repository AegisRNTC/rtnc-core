// Copyright (c) 2009-2010 Satoshi Nakamoto
// Copyright (c) 2009-2021 The Bitcoin Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#ifndef BITCOIN_CONSENSUS_AMOUNT_H
#define BITCOIN_CONSENSUS_AMOUNT_H

#include <cstdint>

/** Amount in RTNC atomic units (can be negative). */
typedef int64_t CAmount;

/** Number of atomic units in one RTNC. */
static constexpr CAmount COIN = 100000000;

/**
 * Consensus-critical upper bound for individual amounts and transaction totals.
 * This range check does not independently enforce aggregate outstanding supply
 * or cumulative primary issuance; those require separate consensus rules.
 */
static constexpr CAmount MAX_MONEY = 10'000'000'000LL * COIN;
inline bool MoneyRange(const CAmount& nValue) { return (nValue >= 0 && nValue <= MAX_MONEY); }

#endif // BITCOIN_CONSENSUS_AMOUNT_H
