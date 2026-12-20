// Distributed under the MIT software license; see COPYING.
#include <chainparams.h>
#include <coins.h>
#include <consensus/params.h>
#include <consensus/rtnc_primary_accounting.h>
#include <consensus/validation.h>
#include <node/blockstorage.h>
#include <node/chainstate.h>
#include <node/miner.h>
#include <primitives/block.h>
#include <primitives/transaction.h>
#include <script/script.h>
#include <test/util/mining.h>
#include <test/util/setup_common.h>
#include <util/time.h>
#include <validation.h>
#include <validationinterface.h>

#include <boost/test/unit_test.hpp>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace {
using MoneyState = Consensus::PrimaryMoneyState;

struct MonetarySetup : TestingSetup {
    MonetarySetup()
        : TestingSetup{ChainType::REGTEST, TestOpts{
            .extra_args = {"-rtncmonetarytest=1"},
            .coins_db_in_memory = false,
            .block_tree_db_in_memory = false,
            .setup_net = false}}
    {
        SetMockTime(Params().GenesisBlock().GetBlockTime() + 1000);
    }

    std::shared_ptr<CBlock> Candidate()
    {
        node::BlockAssembler::Options options;
        options.coinbase_output_script = CScript{} << OP_TRUE;
        return PrepareBlock(m_node, options);
    }

    std::shared_ptr<CBlock> Mine()
    {
        auto block = Candidate();
        BOOST_REQUIRE(!MineBlock(m_node, block).IsNull());
        return block;
    }

    MoneyState TipMoney()
    {
        LOCK(cs_main);
        const auto* tip = m_node.chainman->ActiveChain().Tip();
        BOOST_REQUIRE(tip);
        BOOST_REQUIRE(tip->m_verified_money_state.has_value());
        return *tip->m_verified_money_state;
    }

    void CheckMoney(const MoneyState& actual, const MoneyState& expected)
    {
        BOOST_CHECK_EQUAL(actual.primary_issued, expected.primary_issued);
        BOOST_CHECK_EQUAL(actual.outstanding, expected.outstanding);
    }

    void SetCoinbase(CBlock& block, CAmount total)
    {
        CMutableTransaction tx{*block.vtx[0]};
        tx.vout[0].nValue = total;
        block.vtx[0] = MakeTransactionRef(std::move(tx));
        node::RegenerateCommitments(block, *m_node.chainman);
        block.fChecked = false;
    }

    node::IssuanceRecord TipRecord()
    {
        LOCK(cs_main);
        const auto* tip = m_node.chainman->ActiveChain().Tip();
        node::IssuanceRecord record;
        const auto parent = tip->pprev ? tip->pprev->GetBlockHash() : uint256{};
        BOOST_REQUIRE(m_node.chainman->m_blockman.m_block_tree_db->ReadIssuanceRecord(
            tip->GetBlockHash(), parent, record) == kernel::BlockTreeDB::IssuanceReadStatus::FOUND);
        return record;
    }

    void ReloadMonetaryMetadata()
    {
        LOCK(cs_main);
        auto& blockman = m_node.chainman->m_blockman;
        BOOST_REQUIRE(blockman.m_block_tree_db->LoadBlockIndexGuts(
            m_node.chainman->GetConsensus(),
            [&](const uint256& hash) EXCLUSIVE_LOCKS_REQUIRED(cs_main) { return blockman.InsertBlockIndex(hash); },
            *m_node.shutdown_signal));
    }

    void Restart()
    {
        m_node.chainman->ActiveChainstate().ForceFlushStateToDisk();
        m_node.validation_signals->SyncWithValidationInterfaceQueue();
        m_node.chainman.reset();
        m_make_chainman();
        LoadVerifyActivateChainstate();
    }
};
} // namespace

BOOST_FIXTURE_TEST_SUITE(rtnc_monetary_validation_tests, MonetarySetup)

BOOST_AUTO_TEST_CASE(activation_is_opt_in_and_genesis_is_zero)
{
    BOOST_CHECK(Params().GetConsensus().rtnc_monetary_test);
    CheckMoney(TipMoney(), {0, 0});
    for (const auto chain : {ChainType::MAIN, ChainType::TESTNET,
                             ChainType::TESTNET4, ChainType::SIGNET, ChainType::REGTEST}) {
        const auto normal = CreateChainParams(ArgsManager{}, chain);
        BOOST_CHECK(!normal->GetConsensus().rtnc_monetary_test);
        BOOST_CHECK_EQUAL(GetBlockSubsidy(1, normal->GetConsensus()), 50 * COIN);
    }
    BOOST_CHECK_EQUAL(GetBlockSubsidy(0, Params().GetConsensus()), 0);
    BOOST_CHECK_EQUAL(GetBlockSubsidy(1, Params().GetConsensus()), 104'613'297'340LL);
}

BOOST_AUTO_TEST_CASE(trial_validation_and_invalid_block_do_not_publish)
{
    auto block = Candidate();
    const auto before = TipMoney();
    {
        LOCK(cs_main);
        auto* tip = m_node.chainman->ActiveChain().Tip();
        const auto count = m_node.chainman->BlockIndex().size();
        const auto trial = TestBlockValidity(m_node.chainman->ActiveChainstate(), *block, false, false);
        BOOST_CHECK(trial.IsValid());
        BOOST_CHECK_EQUAL(m_node.chainman->BlockIndex().size(), count);
        CheckMoney(*tip->m_verified_money_state, before);

        // Unknown must be refused; a trial must not reconstruct or publish it.
        const auto saved = tip->m_verified_money_state;
        tip->m_verified_money_state.reset();
        const auto missing = TestBlockValidity(m_node.chainman->ActiveChainstate(), *block, false, false);
        const bool remained_unknown = !tip->m_verified_money_state.has_value();
        tip->m_verified_money_state = saved;
        BOOST_CHECK(missing.IsError());
        BOOST_CHECK(remained_unknown);
    }
    SetCoinbase(*block, block->vtx[0]->GetValueOut() + 1);
    BOOST_CHECK(MineBlock(m_node, block).IsNull());
    CheckMoney(TipMoney(), before);
    {
        LOCK(cs_main);
        const auto* rejected = m_node.chainman->m_blockman.LookupBlockIndex(block->GetHash());
        BOOST_REQUIRE(rejected);
        BOOST_CHECK(!rejected->m_verified_money_state.has_value());
        BOOST_CHECK(!rejected->m_stored_money_state.has_value());
    }
}

BOOST_AUTO_TEST_CASE(zero_claim_stays_verified_zero_and_next_height_is_not_delayed)
{
    auto block = Candidate();
    SetCoinbase(*block, 0);
    BOOST_REQUIRE(!MineBlock(m_node, block).IsNull());
    CheckMoney(TipMoney(), {0, 0});
    const auto second = Mine();
    const CAmount expected = *Consensus::GetPrimaryBlockSubsidy(2);
    BOOST_CHECK_EQUAL(second->vtx[0]->GetValueOut(), expected);
    CheckMoney(TipMoney(), {expected, expected});
}

BOOST_AUTO_TEST_CASE(parent_view_mismatch_is_refused_before_state_publication)
{
    auto block = Candidate();
    const auto before = TipMoney();
    {
        LOCK(cs_main);
        auto& chainstate = m_node.chainman->ActiveChainstate();
        CBlockIndex dummy{block->GetBlockHeader()};
        const auto hash = block->GetHash();
        dummy.phashBlock = &hash;
        dummy.pprev = m_node.chainman->ActiveChain().Tip();
        dummy.nHeight = dummy.pprev->nHeight + 1;
        CCoinsViewCache view{&chainstate.CoinsTip()};
        view.SetBestBlock(uint256::ONE);
        BlockValidationState state;
        BOOST_CHECK(!chainstate.ConnectBlock(*block, state, &dummy, view, true));
        BOOST_CHECK(state.IsError());
        BOOST_CHECK(!dummy.m_verified_money_state.has_value());
        BOOST_CHECK(!dummy.m_stored_money_state.has_value());
    }
    CheckMoney(TipMoney(), before);
}

BOOST_AUTO_TEST_CASE(reorg_uses_each_branch_parent_counters)
{
    auto a1 = Candidate();
    SetCoinbase(*a1, 0);
    BOOST_REQUIRE(!MineBlock(m_node, a1).IsNull());
    const auto a2 = Mine();
    const CAmount r2 = *Consensus::GetPrimaryBlockSubsidy(2);
    CheckMoney(TipMoney(), {r2, r2});

    auto fork = CreateBlockChain(3, Params());
    for (const auto& block : fork) {
        bool new_block{false};
        BOOST_REQUIRE(m_node.chainman->ProcessNewBlock(block, true, true, &new_block));
    }
    const CAmount fork_total = *Consensus::GetPrimaryBlockSubsidy(1) + r2 +
                              *Consensus::GetPrimaryBlockSubsidy(3);
    CheckMoney(TipMoney(), {fork_total, fork_total});
    CBlockIndex* fork_root{nullptr};
    {
        LOCK(cs_main);
        BOOST_CHECK(m_node.chainman->ActiveChain().Tip()->GetBlockHash() == fork.back()->GetHash());
        fork_root = m_node.chainman->m_blockman.LookupBlockIndex(fork.front()->GetHash());
        BOOST_REQUIRE(fork_root);
        const auto* old_tip = m_node.chainman->m_blockman.LookupBlockIndex(a2->GetHash());
        BOOST_REQUIRE(old_tip && old_tip->m_verified_money_state.has_value());
        CheckMoney(*old_tip->m_verified_money_state, {r2, r2});
    }
    BlockValidationState invalidation;
    BOOST_REQUIRE(m_node.chainman->ActiveChainstate().InvalidateBlock(invalidation, fork_root));
    BlockValidationState activation;
    BOOST_REQUIRE(m_node.chainman->ActiveChainstate().ActivateBestChain(activation));
    CheckMoney(TipMoney(), {r2, r2});
    Restart();
    CheckMoney(TipMoney(), {r2, r2});
}

BOOST_AUTO_TEST_CASE(disk_restart_rederives_counters_and_mining_continues)
{
    Mine();
    Mine();
    const auto expected = TipMoney();
    Restart();
    CheckMoney(TipMoney(), expected);
    const auto saved = TipRecord();
    CheckMoney(saved.State(), expected);
    const auto third = Mine();
    const auto subsidy = third->vtx[0]->GetValueOut();
    CheckMoney(TipMoney(), {expected.primary_issued + subsidy, expected.outstanding + subsidy});
}

BOOST_AUTO_TEST_CASE(missing_and_inconsistent_records_are_not_inferred_or_overwritten)
{
    Mine();
    Mine();
    m_node.chainman->ActiveChainstate().ForceFlushStateToDisk();
    const auto original = TipRecord();
    {
        LOCK(cs_main);
        auto& blockman = m_node.chainman->m_blockman;
        auto changed = original;
        ++changed.outstanding;
        BOOST_REQUIRE(blockman.m_block_tree_db->Write(std::make_pair(uint8_t{'I'}, original.block_hash), changed));
    }
    ReloadMonetaryMetadata();
    {
        LOCK(cs_main);
        auto* tip = m_node.chainman->ActiveChain().Tip();
        BOOST_CHECK(!tip->m_verified_money_state.has_value());
        BlockValidationState state;
        BOOST_CHECK(!m_node.chainman->ActiveChainstate().RestoreMonetaryState(tip, state));
        BOOST_CHECK(state.IsError());
        BOOST_CHECK(!tip->m_verified_money_state.has_value());
        BOOST_CHECK(!tip->pprev->m_verified_money_state.has_value());
        BOOST_REQUIRE(m_node.chainman->m_blockman.m_block_tree_db->Erase(std::make_pair(uint8_t{'I'}, original.block_hash)));
    }
    ReloadMonetaryMetadata();
    {
        LOCK(cs_main);
        auto* tip = m_node.chainman->ActiveChain().Tip();
        BlockValidationState state;
        BOOST_CHECK(!m_node.chainman->ActiveChainstate().RestoreMonetaryState(tip, state));
        BOOST_CHECK(!tip->m_verified_money_state.has_value());
        BOOST_REQUIRE(m_node.chainman->m_blockman.m_block_tree_db->Write(
            std::make_pair(uint8_t{'I'}, original.block_hash), original));
    }
    ReloadMonetaryMetadata();
    {
        LOCK(cs_main);
        BlockValidationState state;
        BOOST_REQUIRE(m_node.chainman->ActiveChainstate().RestoreMonetaryState(
            m_node.chainman->ActiveChain().Tip(), state));
    }
    CheckMoney(TipMoney(), original.State());
}

BOOST_AUTO_TEST_CASE(mode_marker_mismatch_refuses_startup_without_changing_history)
{
    Mine();
    const auto original = TipMoney();
    m_node.chainman->ActiveChainstate().ForceFlushStateToDisk();
    {
        LOCK(cs_main);
        BOOST_REQUIRE(m_node.chainman->m_blockman.m_block_tree_db->WriteFlag("rtnc-monetary-regtest-v2", false));
    }
    m_node.validation_signals->SyncWithValidationInterfaceQueue();
    m_node.chainman.reset();
    m_make_chainman();
    node::ChainstateLoadOptions options;
    options.mempool = m_node.mempool.get();
    options.coins_db_in_memory = false;
    const auto [status, error] = node::LoadChainstate(*m_node.chainman, m_kernel_cache_sizes, options);
    BOOST_CHECK(status == node::ChainstateLoadStatus::FAILURE_INCOMPATIBLE_DB);
    {
        LOCK(cs_main);
        BOOST_REQUIRE(m_node.chainman->m_blockman.m_block_tree_db->WriteFlag("rtnc-monetary-regtest-v2", true));
    }
    m_node.chainman.reset();
    m_make_chainman();
    LoadVerifyActivateChainstate();
    CheckMoney(TipMoney(), original);
}

BOOST_AUTO_TEST_CASE(mature_input_fees_are_recycled_and_omitted_fees_reduce_outstanding)
{
    std::vector<std::shared_ptr<CBlock>> early;
    for (int i = 0; i < 100; ++i) {
        auto block = Mine();
        if (i < 2) early.push_back(block);
    }
    for (int spend_index = 0; spend_index < 2; ++spend_index) {
        const auto before = TipMoney();
        CMutableTransaction spend;
        spend.vin.emplace_back(COutPoint{early[spend_index]->vtx[0]->GetHash(), 0});
        spend.vout.emplace_back(early[spend_index]->vtx[0]->GetValueOut() - 2 * COIN, CScript{} << OP_TRUE);
        auto block = Candidate();
        const auto scheduled = block->vtx[0]->GetValueOut();
        block->vtx.push_back(MakeTransactionRef(std::move(spend)));
        SetCoinbase(*block, spend_index == 0 ? scheduled + 2 * COIN : COIN);
        BOOST_REQUIRE(!MineBlock(m_node, block).IsNull());
        if (spend_index == 0) {
            CheckMoney(TipMoney(), {before.primary_issued + scheduled, before.outstanding + scheduled});
        } else {
            CheckMoney(TipMoney(), {before.primary_issued, before.outstanding - COIN});
        }
    }
    const auto expected = TipMoney();
    Restart();
    CheckMoney(TipMoney(), expected);
}

BOOST_AUTO_TEST_SUITE_END()
