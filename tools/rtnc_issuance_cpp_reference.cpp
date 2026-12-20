// Standalone Candidate B arithmetic qualification. NOT consensus activation.
// Input is an integer fixture exported from the checksum-pinned frozen table.
// stdout is a little-endian int64 reward stream; diagnostics go to stderr.

#include <algorithm>
#include <array>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

#ifdef RTNC_CHECK_PRIMARY_CORE
#include <consensus/rtnc_subsidy.h>
#endif

#ifndef __SIZEOF_INT128__
#error This standalone qualification tool requires signed 128-bit integers.
#endif

using Amount = std::int64_t;
using Wide = __int128;
constexpr Amount REFERENCE_COIN = 100000000;
constexpr Amount REFERENCE_MAX_MONEY = 10000000000LL * REFERENCE_COIN;
constexpr Amount END = 42076800;
constexpr Amount FINAL = 75000000;

void Require(bool condition, const std::string& message)
{
    if (!condition) throw std::runtime_error(message);
}

Amount Narrow(Wide value)
{
    Require(value >= std::numeric_limits<Amount>::min() &&
            value <= std::numeric_limits<Amount>::max(), "int64 narrowing overflow");
    return static_cast<Amount>(value);
}

Wide FloorDiv(Wide numerator, Wide denominator)
{
    Require(denominator > 0, "non-positive denominator");
    const Wide quotient = numerator / denominator;
    return quotient - (numerator % denominator < 0 ? 1 : 0);
}

struct Knot { Amount x; Amount reward; };
struct Correction { Amount lo; Amount hi; Amount delta; };

struct Schedule {
    std::vector<Knot> knots;
    std::vector<Correction> corrections;
    std::vector<Amount> queries;

    explicit Schedule(const std::string& path)
    {
        std::ifstream input(path);
        Require(input.good(), "cannot open integer fixture");
        auto read = [&]() {
            Amount value{};
            Require(static_cast<bool>(input >> value), "truncated or malformed fixture");
            return value;
        };
        Require(read() == 1 && read() == END && read() == REFERENCE_COIN && read() == FINAL,
                "unexpected fixture version or monetary constants");
        const Amount knot_count = read();
        Require(knot_count == 14613, "unexpected knot count");
        for (Amount i = 0; i < knot_count; ++i) {
            const Amount x = read();
            const Amount value = read();
            Require(x >= 0 && x < END && value >= FINAL && value <= REFERENCE_MAX_MONEY,
                    "knot range");
            if (!knots.empty()) {
                Require(x > knots.back().x && value <= knots.back().reward,
                        "knot order");
            }
            knots.push_back({x, value});
        }
        Require(knots.front().x == 0 && knots.front().reward == 104613297340LL &&
                knots.back().x == END - 1 && knots.back().reward == FINAL,
                "knot endpoints");
        const Amount correction_count = read();
        Require(correction_count == 4, "unexpected correction count");
        Amount previous_hi = 0;
        for (Amount i = 0; i < correction_count; ++i) {
            const Amount lo = read();
            const Amount hi = read();
            const Amount delta = read();
            Require(previous_hi <= lo && lo < hi && hi < END - 1,
                    "correction window order");
            Require(delta >= -REFERENCE_MAX_MONEY && delta <= REFERENCE_MAX_MONEY,
                    "correction magnitude");
            corrections.push_back({lo, hi, delta});
            previous_hi = hi;
        }
        const Amount query_count = read();
        Require(query_count > 0 && query_count < 200000, "query count");
        Amount previous_query = -1;
        for (Amount i = 0; i < query_count; ++i) {
            const Amount height = read();
            Require(height > previous_query && height <= END + 1, "query order or range");
            queries.push_back(height);
            previous_query = height;
        }
        std::string trailing;
        Require(!(input >> trailing), "unexpected trailing fixture data");
    }

    Wide CorrectionPrefix(Amount blocks) const
    {
        Wide total = 0;
        for (const auto& c : corrections) {
            const Amount count = std::clamp(blocks - c.lo, Amount{0}, c.hi - c.lo);
            total += FloorDiv(Wide{c.delta} * count, c.hi - c.lo);
        }
        return total;
    }

    Amount Reward(Amount height) const
    {
#ifdef RTNC_CHECK_PRIMARY_CORE
        const auto value = Consensus::GetPrimaryBlockSubsidy(height);
        Require(value.has_value(), "negative height");
        return *value;
#else
        Require(height >= 0, "negative height");
        if (height == 0 || height > END) return 0;
        const Amount x = height - 1;
        const auto after = std::upper_bound(knots.begin(), knots.end(), x,
            [](Amount index, const Knot& knot) { return index < knot.x; });
        const auto i = static_cast<std::size_t>(after - knots.begin() - 1);
        Wide base = knots[i].reward;
        if (i + 1 < knots.size()) {
            const Amount delta = knots[i + 1].reward - knots[i].reward;
            base += FloorDiv(Wide{delta} * (x - knots[i].x),
                             knots[i + 1].x - knots[i].x);
        }
        const Amount value = Narrow(base + CorrectionPrefix(height) -
                                    CorrectionPrefix(height - 1));
        Require(value >= FINAL && value <= REFERENCE_MAX_MONEY, "primary reward range");
        return value;
#endif
    }
};

void WriteReward(Amount reward)
{
    std::array<char, 8> bytes{};
    const auto value = static_cast<std::uint64_t>(reward);
    for (unsigned i = 0; i < bytes.size(); ++i) {
        bytes[i] = static_cast<char>((value >> (8 * i)) & 255);
    }
    std::cout.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    Require(std::cout.good(), "reward stream write failed");
}

int main(int argc, char** argv)
{
    try {
        std::ios::sync_with_stdio(false);
        Require(argc == 3, "usage: executable fixture --quick|--full");
        const std::string mode = argv[2];
        Require(mode == "--quick" || mode == "--full", "unknown mode");
        for (Amount n = -101; n <= 101; ++n) {
            for (Amount d = 1; d <= 31; ++d) {
                const Wide q = FloorDiv(n, d);
                Require(q * d <= n && (q + 1) * d > n, "signed floor division");
            }
        }
        Require(FloorDiv(-Wide{REFERENCE_MAX_MONEY} * END, END) == -Wide{REFERENCE_MAX_MONEY},
                "wide negative product");
        Require(Narrow(Wide{REFERENCE_MAX_MONEY}) == REFERENCE_MAX_MONEY, "amount narrowing boundary");
        bool overflow_rejected = false;
        try { (void)Narrow(Wide{std::numeric_limits<Amount>::max()} + 1); }
        catch (const std::runtime_error&) { overflow_rejected = true; }
        Require(overflow_rejected, "narrowing overflow accepted");

        const Schedule schedule(argv[1]);
        Require(schedule.Reward(0) == 0 && schedule.Reward(END) == FINAL &&
                schedule.Reward(END + 1) == 0, "primary endpoints");
        bool negative_rejected = false;
        try { (void)schedule.Reward(-1); }
        catch (const std::runtime_error&) { negative_rejected = true; }
        Require(negative_rejected, "negative height accepted");

        if (mode == "--quick") {
            for (const Amount height : schedule.queries) WriteReward(schedule.Reward(height));
        } else {
            constexpr std::array<Amount, 4> heights{2945376, 7363440, 21038400, END};
            constexpr std::array<Amount, 4> targets{
                300000000000000000LL, 600000000000000000LL,
                900000000000000000LL, 999900000000000000LL};
            Amount total = 0;
            Amount previous = std::numeric_limits<Amount>::max();
            std::size_t milestone = 0;
            for (Amount height = 0; height <= END + 1; ++height) {
                const Amount value = schedule.Reward(height);
                if (height > 0 && height <= END) {
                    Require(value <= previous, "reward increase at height " + std::to_string(height));
                    Require(value <= REFERENCE_MAX_MONEY - total, "cumulative primary range");
                    total += value;
                    previous = value;
                    if (milestone < heights.size() && height == heights[milestone]) {
                        Require(total == targets[milestone], "exact milestone total");
                        ++milestone;
                    }
                }
                WriteReward(value);
            }
            Require(milestone == heights.size() && total == targets.back(), "final primary total");
        }
        std::cout.flush();
        Require(std::cout.good(), "reward stream flush failed");
        std::cerr << "C++ arithmetic checks passed (" << mode << ").\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "C++ qualification FAILED: " << e.what() << '\n';
        return 1;
    }
}
