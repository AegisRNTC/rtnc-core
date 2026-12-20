// Distributed under the MIT software license; see COPYING.
#include <consensus/rtnc_subsidy.h>
#include <consensus/rtnc_subsidy_data.h>

#include <algorithm>
#include <iterator>

namespace Consensus {
namespace {

// Python's reference uses floor division, including negative numerators.
// The generator verifies positive denominators and int64 intermediate bounds
// for every compiled interval and correction. INT64_MIN is never a numerator.
CAmount FloorDiv(CAmount numerator, std::int64_t denominator)
{
    return numerator / denominator - (numerator % denominator < 0 ? 1 : 0);
}

CAmount CorrectionPrefix(std::int64_t blocks)
{
    CAmount result{0};
    for (const auto& c : detail::PRIMARY_CORRECTIONS) {
        const auto count = std::clamp(blocks - c.lo, std::int64_t{0}, c.hi - c.lo);
        result += FloorDiv(c.delta * count, c.hi - c.lo);
    }
    return result;
}

} // namespace

std::optional<CAmount> GetPrimaryBlockSubsidy(std::int64_t height)
{
    if (height < 0) return std::nullopt;
    if (height == 0 || height > PRIMARY_END_HEIGHT) return CAmount{0};

    const auto x = height - 1;
    const auto after = std::upper_bound(detail::PRIMARY_KNOTS.begin(),
        detail::PRIMARY_KNOTS.end(), x,
        [](std::int64_t index, const detail::PrimaryKnot& knot) { return index < knot.x; });
    const auto left = std::prev(after);
    CAmount value = left->reward;
    if (after != detail::PRIMARY_KNOTS.end()) {
        value += FloorDiv((after->reward - left->reward) * (x - left->x),
                          after->x - left->x);
    }
    return value + CorrectionPrefix(height) - CorrectionPrefix(height - 1);
}

} // namespace Consensus
