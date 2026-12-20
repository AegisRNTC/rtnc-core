// Distributed under the MIT software license; see COPYING.
#include <consensus/rtnc_subsidy.h>

#include <boost/test/unit_test.hpp>
#include <cstdint>
#include <initializer_list>
#include <limits>

BOOST_AUTO_TEST_SUITE(rtnc_primary_subsidy_tests)

BOOST_AUTO_TEST_CASE(height_domain_and_primary_endpoints)
{
    using Consensus::GetPrimaryBlockSubsidy;
    BOOST_CHECK(!GetPrimaryBlockSubsidy(-1));
    BOOST_CHECK(!GetPrimaryBlockSubsidy(std::numeric_limits<std::int64_t>::min()));
    const auto genesis = GetPrimaryBlockSubsidy(0);
    BOOST_REQUIRE(genesis.has_value());
    BOOST_CHECK_EQUAL(*genesis, 0);
    const auto first = GetPrimaryBlockSubsidy(1);
    BOOST_REQUIRE(first.has_value());
    BOOST_CHECK_EQUAL(*first, 104'613'297'340LL);
    const auto final = GetPrimaryBlockSubsidy(Consensus::PRIMARY_END_HEIGHT);
    BOOST_REQUIRE(final.has_value());
    BOOST_CHECK_EQUAL(*final, 75'000'000);
    for (const auto height : {Consensus::PRIMARY_END_HEIGHT + 1,
                             std::numeric_limits<std::int64_t>::max()}) {
        const auto after = GetPrimaryBlockSubsidy(height);
        BOOST_REQUIRE(after.has_value());
        BOOST_CHECK_EQUAL(*after, 0);
    }
    BOOST_CHECK_EQUAL(Consensus::PRIMARY_ISSUANCE_LIMIT, 999'900'000'000'000'000LL);
}

BOOST_AUTO_TEST_CASE(pinned_reference_vectors)
{
    struct Vector { std::int64_t height; CAmount reward; };
    // Independently extracted from the frozen Python reader, including every
    // correction-window entry/exit, milestone, and the final reward boundary.
    constexpr Vector vectors[] = {
        {0LL, 0LL},
        {1LL, 104613297340LL},
        {2LL, 104613296424LL},
        {3LL, 104613295509LL},
        {2879LL, 104610663544LL},
        {2880LL, 104610662629LL},
        {2881LL, 104610661714LL},
        {2882LL, 104610660797LL},
        {294536LL, 104320374912LL},
        {294537LL, 104320373831LL},
        {294538LL, 104320372791LL},
        {2650838LL, 98294447025LL},
        {2650839LL, 98294441860LL},
        {2650840LL, 98294436652LL},
        {2945375LL, 96608071528LL},
        {2945376LL, 96608065211LL},
        {2945377LL, 96608058894LL},
        {3387181LL, 93360453050LL},
        {3387182LL, 93360444583LL},
        {3387183LL, 93360430038LL},
        {6921633LL, 40555599773LL},
        {6921634LL, 40555588914LL},
        {6921635LL, 40555584131LL},
        {7363439LL, 36434948923LL},
        {7363440LL, 36434941026LL},
        {7363441LL, 36434933130LL},
        {8730935LL, 29668855903LL},
        {8730936LL, 29668852910LL},
        {8730937LL, 29668849052LL},
        {19670903LL, 15180526221LL},
        {19670904LL, 15180525183LL},
        {19670905LL, 15180525008LL},
        {21038399LL, 13782813045LL},
        {21038400LL, 13782812037LL},
        {21038401LL, 13782811029LL},
        {23142239LL, 11679949986LL},
        {23142240LL, 11679948988LL},
        {23142241LL, 11679948088LL},
        {39972959LL, 131839261LL},
        {39972960LL, 131839200LL},
        {39972961LL, 131839039LL},
        {42076797LL, 75000000LL},
        {42076798LL, 75000000LL},
        {42076799LL, 75000000LL},
        {42076800LL, 75000000LL},
        {42076801LL, 0LL},
    };
    for (const auto& v : vectors) {
        const auto actual = Consensus::GetPrimaryBlockSubsidy(v.height);
        BOOST_REQUIRE(actual.has_value());
        BOOST_CHECK_EQUAL(*actual, v.reward);
    }
}

BOOST_AUTO_TEST_SUITE_END()
