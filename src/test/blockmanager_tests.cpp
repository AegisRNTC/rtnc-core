// Copyright (c) 2022 The Bitcoin Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <chain.h>
#include <chainparams.h>
#include <clientversion.h>
#include <node/blockstorage.h>
#include <node/context.h>
#include <node/kernel_notifications.h>
#include <script/solver.h>
#include <primitives/block.h>
#include <util/chaintype.h>
#include <validation.h>

#include <boost/test/unit_test.hpp>
#include <test/util/logging.h>
#include <test/util/setup_common.h>

using node::STORAGE_HEADER_BYTES;
using node::BlockManager;
using node::KernelNotifications;
using node::MAX_BLOCKFILE_SIZE;

// use BasicTestingSetup here for the data directory configuration, setup, and cleanup
BOOST_FIXTURE_TEST_SUITE(blockmanager_tests, BasicTestingSetup)

BOOST_AUTO_TEST_CASE(rtnc_issuance_database_storage)
{
    LOCK(::cs_main);
    using DB = kernel::BlockTreeDB;
    using Status = DB::IssuanceReadStatus;
    const fs::path path = m_args.GetDataDirBase() / "rtnc-issuance-storage";

    // Metadata-only storage fixture; this does not simulate block validation.
    CBlockIndex parent;
    parent.phashBlock = &uint256::ONE;
    CBlockHeader header;
    header.nVersion = 1;
    header.hashPrevBlock = parent.GetBlockHash();
    header.nTime = 2;
    header.nBits = 0x207fffff;
    const uint256 hash = header.GetHash();
    CBlockIndex index{header};
    index.phashBlock = &hash;
    index.pprev = &parent;
    index.nHeight = 1;
    index.nStatus = BLOCK_VALID_SCRIPTS;

    // Verified zero must survive persistence and remain distinct from missing.
    const node::IssuanceRecord record{hash, parent.GetBlockHash(), {0, 0}};
    CBlockHeader other_header{header};
    other_header.nNonce = 1;
    const uint256 other_hash = other_header.GetHash();
    CBlockIndex other_index{other_header};
    other_index.phashBlock = &other_hash;
    other_index.pprev = &parent;
    other_index.nHeight = 1;
    other_index.nStatus = BLOCK_VALID_SCRIPTS;
    const node::IssuanceRecord nonzero{other_hash, parent.GetBlockHash(), {Consensus::PRIMARY_ISSUANCE_LIMIT, MAX_MONEY}};
    node::IssuanceRecord out;
    {
        DB db{{.path = path, .cache_bytes = 1 << 20, .wipe_data = true}};
        BOOST_CHECK(db.ReadIssuanceRecord(hash, parent.GetBlockHash(), out) == Status::MISSING);
        BOOST_CHECK(!out.IsValid());
        BOOST_REQUIRE(db.WriteBatchSync({}, 0, {&index, &other_index}, {record, nonzero}));
        BOOST_CHECK(db.ReadIssuanceRecord(hash, parent.GetBlockHash(), out) == Status::FOUND);
        BOOST_CHECK_EQUAL(out.primary_issued, 0);
        BOOST_CHECK_EQUAL(out.outstanding, 0);

        // Rejected metadata must not commit even other values in that batch.
        index.nStatus = BLOCK_VALID_TREE;
        BOOST_CHECK(!db.WriteBatchSync({}, 99, {&index}, {record}));
        index.nStatus = BLOCK_VALID_SCRIPTS;
        BOOST_CHECK(!db.WriteBatchSync({}, 99, {&index}, {record, record}));
        const node::IssuanceRecord changed{hash, parent.GetBlockHash(), {1, 0}};
        BOOST_CHECK(!db.WriteBatchSync({}, 99, {&index}, {changed}));
        const node::IssuanceRecord changed_outstanding{hash, parent.GetBlockHash(), {0, 1}};
        BOOST_CHECK(!db.WriteBatchSync({}, 99, {&index}, {changed_outstanding}));
        // An identical repeat is allowed.
        BOOST_CHECK(db.WriteBatchSync({}, 0, {&index}, {record}));
        const node::IssuanceRecord wrong{parent.GetBlockHash(), hash, {1, 1}};
        BOOST_CHECK(!db.WriteBatchSync({}, 99, {&index}, {wrong}));
        int last_file{-1};
        BOOST_REQUIRE(db.ReadLastBlockFile(last_file));
        BOOST_CHECK_EQUAL(last_file, 0);
    }
    {
        DB db{{.path = path, .cache_bytes = 1 << 20}};
        BOOST_CHECK(db.ReadIssuanceRecord(hash, parent.GetBlockHash(), out) == Status::FOUND);
        BOOST_CHECK_EQUAL(out.primary_issued, 0);
        BOOST_CHECK_EQUAL(out.outstanding, 0);
        BOOST_CHECK(db.ReadIssuanceRecord(
            other_hash, parent.GetBlockHash(), out) == Status::FOUND);
        BOOST_CHECK_EQUAL(out.primary_issued, Consensus::PRIMARY_ISSUANCE_LIMIT);
        BOOST_CHECK_EQUAL(out.outstanding, MAX_MONEY);
        CDiskBlockIndex stored_index;
        BOOST_REQUIRE(db.Read(std::make_pair(uint8_t{'b'}, hash), stored_index));
        BOOST_CHECK(stored_index.ConstructBlockHash() == hash);

        BOOST_CHECK(db.ReadIssuanceRecord(hash, uint256{}, out) == Status::INVALID);
        BOOST_CHECK(!out.IsValid());

        // Deliberately bypass the API to inject corrupt disk data.
        const auto key = std::make_pair(uint8_t{'I'}, hash);
        const node::IssuanceRecord wrong{parent.GetBlockHash(), hash, {1, 1}};
        BOOST_REQUIRE(db.Write(key, wrong));
        BOOST_CHECK(db.ReadIssuanceRecord(hash, parent.GetBlockHash(), out) == Status::INVALID);
        BOOST_CHECK(!out.IsValid());
        BOOST_REQUIRE(db.Write(key, uint32_t{2}));
        // Corrupt records require explicit recovery, not silent replacement.
        BOOST_CHECK(!db.WriteBatchSync({}, 99, {&index}, {record}));
        BOOST_CHECK(db.ReadIssuanceRecord(hash, parent.GetBlockHash(), out) == Status::INVALID);
        BOOST_CHECK(!out.IsValid());
    }
}

BOOST_AUTO_TEST_CASE(rtnc_issuance_index_loading)
{
    LOCK(::cs_main);
    const auto params = CreateChainParams(ArgsManager{}, ChainType::REGTEST);
    const auto& genesis = params->GenesisBlock();
    const uint256 hash = genesis.GetHash();
    CBlockIndex index{genesis.GetBlockHeader()};
    index.phashBlock = &hash;
    index.nStatus = BLOCK_VALID_SCRIPTS;
    index.nTx = 1;

    kernel::BlockTreeDB db{{
        .path = m_args.GetDataDirBase() / "rtnc-issuance-loading",
        .cache_bytes = 1 << 20,
        .wipe_data = true,
    }};
    std::map<uint256, CBlockIndex> loaded;
    const auto insert = [&](const uint256& key) -> CBlockIndex* {
        if (key.IsNull()) return nullptr;
        auto [it, inserted] = loaded.try_emplace(key);
        it->second.phashBlock = &it->first;
        return &it->second;
    };
    const auto load = [&]() {
        return db.LoadBlockIndexGuts(
            params->GetConsensus(), insert, *Assert(m_node.shutdown_signal));
    };
    const auto key = std::make_pair(uint8_t{'I'}, hash);
    const node::IssuanceRecord zero{hash, uint256{}, {0, 0}};

    BOOST_REQUIRE(db.WriteBatchSync({}, 0, {&index}));
    BOOST_REQUIRE(load());
    BOOST_CHECK(!loaded.at(hash).m_verified_money_state.has_value());
    BOOST_CHECK(!loaded.at(hash).m_stored_money_state.has_value());

    BOOST_REQUIRE(db.WriteBatchSync({}, 0, {&index}, {zero}));
    BOOST_REQUIRE(load());
    BOOST_CHECK(!loaded.at(hash).m_verified_money_state.has_value());
    BOOST_REQUIRE(loaded.at(hash).m_stored_money_state.has_value());
    BOOST_CHECK_EQUAL(loaded.at(hash).m_stored_money_state->primary_issued, 0);
    BOOST_CHECK_EQUAL(loaded.at(hash).m_stored_money_state->outstanding, 0);

    // Deliberately inject disk corruption and inconsistent metadata.
    BOOST_REQUIRE(db.Write(key, uint32_t{2}));
    BOOST_CHECK(!load());
    BOOST_CHECK(!loaded.at(hash).m_stored_money_state.has_value());

    BOOST_REQUIRE(db.Write(key, node::IssuanceRecord{hash, uint256::ONE, {0, 0}}));
    BOOST_CHECK(!load());
    BOOST_REQUIRE(db.Write(key, node::IssuanceRecord{hash, uint256{}, {1, 1}}));
    BOOST_CHECK(!load());
    BOOST_REQUIRE(db.Write(key, node::IssuanceRecord{hash, uint256{}, {0, 1}}));
    BOOST_CHECK(!load());

    BOOST_REQUIRE(db.Write(key, zero));
    index.nStatus = BLOCK_VALID_TREE;
    BOOST_REQUIRE(db.WriteBatchSync({}, 0, {&index}));
    BOOST_CHECK(!load());

    // Historical metadata may be kept for an explicitly invalidated block.
    // Loading it still does not confer verified state or chain eligibility.
    index.nStatus = BLOCK_VALID_SCRIPTS | BLOCK_FAILED_VALID;
    BOOST_REQUIRE(db.WriteBatchSync({}, 0, {&index}, {zero}));
    BOOST_REQUIRE(load());
    BOOST_CHECK(!loaded.at(hash).IsValid(BLOCK_VALID_SCRIPTS));
    BOOST_REQUIRE(loaded.at(hash).m_stored_money_state.has_value());
    BOOST_CHECK(!loaded.at(hash).m_verified_money_state.has_value());
    index.nStatus = BLOCK_VALID_SCRIPTS;
    BOOST_REQUIRE(db.WriteBatchSync({}, 0, {&index}));
    BOOST_REQUIRE(db.Erase(key));
    loaded.at(hash).m_stored_money_state = Consensus::PrimaryMoneyState{Consensus::PRIMARY_ISSUANCE_LIMIT, MAX_MONEY};
    loaded.at(hash).m_verified_money_state = Consensus::PrimaryMoneyState{1, 1};
    BOOST_REQUIRE(load());
    BOOST_CHECK(!loaded.at(hash).m_verified_money_state.has_value());
    BOOST_CHECK(!loaded.at(hash).m_stored_money_state.has_value());
}

BOOST_AUTO_TEST_CASE(rtnc_monetary_flush_retry)
{
    LOCK(::cs_main);
    const auto params = CreateChainParams(ArgsManager{}, ChainType::REGTEST);
    KernelNotifications notifications{Assert(m_node.shutdown_request), m_node.exit_status, *Assert(m_node.warnings)};
    const BlockManager::Options opts{
        .chainparams = *params,
        .blocks_dir = m_args.GetBlocksDirPath(),
        .notifications = notifications,
        .block_tree_db_params = DBParams{
            .path = m_args.GetDataDirNet() / "rtnc-monetary-flush-index",
            .cache_bytes = 1 << 20,
            .wipe_data = true,
        },
    };
    BlockManager blockman{*Assert(m_node.shutdown_signal), opts};
    // Metadata/flush fixture; setting status here is not block qualification.
    CBlockIndex* best = nullptr;
    auto* genesis = blockman.AddToBlockIndex(params->GenesisBlock().GetBlockHeader(), best);
    BOOST_REQUIRE(genesis);
    genesis->nStatus = BLOCK_VALID_SCRIPTS;
    genesis->m_verified_money_state = Consensus::PrimaryMoneyState{0, 0};
    CBlockHeader header = params->GenesisBlock().GetBlockHeader();
    header.hashPrevBlock = genesis->GetBlockHash();
    ++header.nTime;
    auto* child = blockman.AddToBlockIndex(header, best);
    BOOST_REQUIRE(child);
    BOOST_REQUIRE(child->pprev == genesis);
    child->m_verified_money_state = Consensus::PrimaryMoneyState{5 * COIN, 4 * COIN};
    BOOST_REQUIRE_EQUAL(blockman.WriteBlock(params->GenesisBlock(), 0).nFile, 0);

    // Child is not script-validated: reject the entire index/monetary/file batch.
    BOOST_CHECK(!blockman.WriteBlockIndexDB());
    BOOST_CHECK(!genesis->m_stored_money_state.has_value());
    BOOST_CHECK(!child->m_stored_money_state.has_value());
    node::IssuanceRecord record;
    using Status = kernel::BlockTreeDB::IssuanceReadStatus;
    BOOST_CHECK(blockman.m_block_tree_db->ReadIssuanceRecord(
        child->GetBlockHash(), genesis->GetBlockHash(), record) == Status::MISSING);
    CBlockFileInfo info;
    BOOST_CHECK(!blockman.m_block_tree_db->ReadBlockFileInfo(0, info));

    // No re-enqueue: a successful retry proves dirty entries survived failure.
    child->nStatus = BLOCK_VALID_SCRIPTS;
    BOOST_REQUIRE(blockman.WriteBlockIndexDB());
    BOOST_REQUIRE(child->m_stored_money_state.has_value());
    BOOST_CHECK_EQUAL(child->m_stored_money_state->primary_issued, 5 * COIN);
    BOOST_CHECK_EQUAL(child->m_stored_money_state->outstanding, 4 * COIN);
    BOOST_CHECK(blockman.m_block_tree_db->ReadIssuanceRecord(
        child->GetBlockHash(), genesis->GetBlockHash(), record) == Status::FOUND);
    BOOST_CHECK_EQUAL(record.primary_issued, 5 * COIN);
    BOOST_CHECK_EQUAL(record.outstanding, 4 * COIN);
    BOOST_REQUIRE(blockman.m_block_tree_db->ReadBlockFileInfo(0, info));
    BOOST_CHECK_EQUAL(info.nBlocks, 1);

    // A successful flush cleared the queue: an unmarked change is not written.
    child->m_verified_money_state = Consensus::PrimaryMoneyState{6 * COIN, 4 * COIN};
    BOOST_REQUIRE(blockman.WriteBlockIndexDB());
    BOOST_CHECK(blockman.m_block_tree_db->ReadIssuanceRecord(
        child->GetBlockHash(), genesis->GetBlockHash(), record) == Status::FOUND);
    BOOST_CHECK_EQUAL(record.primary_issued, 5 * COIN);
    child->m_verified_money_state = record.State();

    // Merely loading/storing a range-valid total never verifies it or causes
    // the normal flush path to publish it as validated monetary metadata.
    ++header.nNonce;
    auto* sibling = blockman.AddToBlockIndex(header, best);
    BOOST_REQUIRE(sibling);
    sibling->nStatus = BLOCK_VALID_SCRIPTS;
    sibling->m_stored_money_state = Consensus::PrimaryMoneyState{7 * COIN, 6 * COIN};
    BOOST_CHECK(!sibling->m_verified_money_state.has_value());
    BOOST_REQUIRE(blockman.WriteBlockIndexDB());
    BOOST_CHECK(!sibling->m_verified_money_state.has_value());
    BOOST_CHECK(blockman.m_block_tree_db->ReadIssuanceRecord(
        sibling->GetBlockHash(), genesis->GetBlockHash(), record) == Status::MISSING);
}

BOOST_AUTO_TEST_CASE(blockmanager_find_block_pos)
{
    const auto params {CreateChainParams(ArgsManager{}, ChainType::MAIN)};
    KernelNotifications notifications{Assert(m_node.shutdown_request), m_node.exit_status, *Assert(m_node.warnings)};
    const BlockManager::Options blockman_opts{
        .chainparams = *params,
        .blocks_dir = m_args.GetBlocksDirPath(),
        .notifications = notifications,
        .block_tree_db_params = DBParams{
            .path = m_args.GetDataDirNet() / "blocks" / "index",
            .cache_bytes = 0,
        },
    };
    BlockManager blockman{*Assert(m_node.shutdown_signal), blockman_opts};
    // simulate adding a genesis block normally
    BOOST_CHECK_EQUAL(blockman.WriteBlock(params->GenesisBlock(), 0).nPos, STORAGE_HEADER_BYTES);
    // simulate what happens during reindex
    // simulate a well-formed genesis block being found at offset 8 in the blk00000.dat file
    // the block is found at offset 8 because there is an 8 byte serialization header
    // consisting of 4 magic bytes + 4 length bytes before each block in a well-formed blk file.
    const FlatFilePos pos{0, STORAGE_HEADER_BYTES};
    blockman.UpdateBlockInfo(params->GenesisBlock(), 0, pos);
    // now simulate what happens after reindex for the first new block processed
    // the actual block contents don't matter, just that it's a block.
    // verify that the write position is at offset 0x12d.
    // this is a check to make sure that https://github.com/bitcoin/bitcoin/issues/21379 does not recur
    // 8 bytes (for serialization header) + 285 (for serialized genesis block) = 293
    // add another 8 bytes for the second block's serialization header and we get 293 + 8 = 301
    FlatFilePos actual{blockman.WriteBlock(params->GenesisBlock(), 1)};
    BOOST_CHECK_EQUAL(actual.nPos, STORAGE_HEADER_BYTES + ::GetSerializeSize(TX_WITH_WITNESS(params->GenesisBlock())) + STORAGE_HEADER_BYTES);
}

BOOST_FIXTURE_TEST_CASE(blockmanager_scan_unlink_already_pruned_files, TestChain100Setup)
{
    // Cap last block file size, and mine new block in a new block file.
    const auto& chainman = Assert(m_node.chainman);
    auto& blockman = chainman->m_blockman;
    const CBlockIndex* old_tip{WITH_LOCK(chainman->GetMutex(), return chainman->ActiveChain().Tip())};
    WITH_LOCK(chainman->GetMutex(), blockman.GetBlockFileInfo(old_tip->GetBlockPos().nFile)->nSize = MAX_BLOCKFILE_SIZE);
    CreateAndProcessBlock({}, GetScriptForRawPubKey(coinbaseKey.GetPubKey()));

    // Prune the older block file, but don't unlink it
    int file_number;
    {
        LOCK(chainman->GetMutex());
        file_number = old_tip->GetBlockPos().nFile;
        blockman.PruneOneBlockFile(file_number);
    }

    const FlatFilePos pos(file_number, 0);

    // Check that the file is not unlinked after ScanAndUnlinkAlreadyPrunedFiles
    // if m_have_pruned is not yet set
    WITH_LOCK(chainman->GetMutex(), blockman.ScanAndUnlinkAlreadyPrunedFiles());
    BOOST_CHECK(!blockman.OpenBlockFile(pos, true).IsNull());

    // Check that the file is unlinked after ScanAndUnlinkAlreadyPrunedFiles
    // once m_have_pruned is set
    blockman.m_have_pruned = true;
    WITH_LOCK(chainman->GetMutex(), blockman.ScanAndUnlinkAlreadyPrunedFiles());
    BOOST_CHECK(blockman.OpenBlockFile(pos, true).IsNull());

    // Check that calling with already pruned files doesn't cause an error
    WITH_LOCK(chainman->GetMutex(), blockman.ScanAndUnlinkAlreadyPrunedFiles());

    // Check that the new tip file has not been removed
    const CBlockIndex* new_tip{WITH_LOCK(chainman->GetMutex(), return chainman->ActiveChain().Tip())};
    BOOST_CHECK_NE(old_tip, new_tip);
    const int new_file_number{WITH_LOCK(chainman->GetMutex(), return new_tip->GetBlockPos().nFile)};
    const FlatFilePos new_pos(new_file_number, 0);
    BOOST_CHECK(!blockman.OpenBlockFile(new_pos, true).IsNull());
}

BOOST_FIXTURE_TEST_CASE(blockmanager_block_data_availability, TestChain100Setup)
{
    // The goal of the function is to return the first not pruned block in the range [upper_block, lower_block].
    LOCK(::cs_main);
    auto& chainman = m_node.chainman;
    auto& blockman = chainman->m_blockman;
    const CBlockIndex& tip = *chainman->ActiveTip();

    // Function to prune all blocks from 'last_pruned_block' down to the genesis block
    const auto& func_prune_blocks = [&](CBlockIndex* last_pruned_block)
    {
        LOCK(::cs_main);
        CBlockIndex* it = last_pruned_block;
        while (it != nullptr && it->nStatus & BLOCK_HAVE_DATA) {
            it->nStatus &= ~BLOCK_HAVE_DATA;
            it = it->pprev;
        }
    };

    // 1) Return genesis block when all blocks are available
    BOOST_CHECK_EQUAL(blockman.GetFirstBlock(tip, BLOCK_HAVE_DATA), chainman->ActiveChain()[0]);
    BOOST_CHECK(blockman.CheckBlockDataAvailability(tip, *chainman->ActiveChain()[0]));

    // 2) Check lower_block when all blocks are available
    CBlockIndex* lower_block = chainman->ActiveChain()[tip.nHeight / 2];
    BOOST_CHECK(blockman.CheckBlockDataAvailability(tip, *lower_block));

    // Prune half of the blocks
    int height_to_prune = tip.nHeight / 2;
    CBlockIndex* first_available_block = chainman->ActiveChain()[height_to_prune + 1];
    CBlockIndex* last_pruned_block = first_available_block->pprev;
    func_prune_blocks(last_pruned_block);

    // 3) The last block not pruned is in-between upper-block and the genesis block
    BOOST_CHECK_EQUAL(blockman.GetFirstBlock(tip, BLOCK_HAVE_DATA), first_available_block);
    BOOST_CHECK(blockman.CheckBlockDataAvailability(tip, *first_available_block));
    BOOST_CHECK(!blockman.CheckBlockDataAvailability(tip, *last_pruned_block));
}

BOOST_FIXTURE_TEST_CASE(blockmanager_readblock_hash_mismatch, TestingSetup)
{
    CBlockIndex index;
    {
        LOCK(cs_main);
        const auto tip{m_node.chainman->ActiveTip()};
        index.nStatus = tip->nStatus;
        index.nDataPos = tip->nDataPos;
        index.phashBlock = &uint256::ONE; // mismatched block hash
    }

    ASSERT_DEBUG_LOG("GetHash() doesn't match index");
    CBlock block;
    BOOST_CHECK(!m_node.chainman->m_blockman.ReadBlock(block, index));
}

BOOST_AUTO_TEST_CASE(blockmanager_flush_block_file)
{
    KernelNotifications notifications{Assert(m_node.shutdown_request), m_node.exit_status, *Assert(m_node.warnings)};
    node::BlockManager::Options blockman_opts{
        .chainparams = Params(),
        .blocks_dir = m_args.GetBlocksDirPath(),
        .notifications = notifications,
        .block_tree_db_params = DBParams{
            .path = m_args.GetDataDirNet() / "blocks" / "index",
            .cache_bytes = 0,
        },
    };
    BlockManager blockman{*Assert(m_node.shutdown_signal), blockman_opts};

    // Test blocks with no transactions, not even a coinbase
    CBlock block1;
    block1.nVersion = 1;
    CBlock block2;
    block2.nVersion = 2;
    CBlock block3;
    block3.nVersion = 3;

    // They are 80 bytes header + 1 byte 0x00 for vtx length
    constexpr int TEST_BLOCK_SIZE{81};

    // Blockstore is empty
    BOOST_CHECK_EQUAL(blockman.CalculateCurrentUsage(), 0);

    // Write the first block to a new location.
    FlatFilePos pos1{blockman.WriteBlock(block1, /*nHeight=*/1)};

    // Write second block
    FlatFilePos pos2{blockman.WriteBlock(block2, /*nHeight=*/2)};

    // Two blocks in the file
    BOOST_CHECK_EQUAL(blockman.CalculateCurrentUsage(), (TEST_BLOCK_SIZE + STORAGE_HEADER_BYTES) * 2);

    // First two blocks are written as expected
    // Errors are expected because block data is junk, thrown AFTER successful read
    CBlock read_block;
    BOOST_CHECK_EQUAL(read_block.nVersion, 0);
    {
        ASSERT_DEBUG_LOG("Errors in block header");
        BOOST_CHECK(!blockman.ReadBlock(read_block, pos1, {}));
        BOOST_CHECK_EQUAL(read_block.nVersion, 1);
    }
    {
        ASSERT_DEBUG_LOG("Errors in block header");
        BOOST_CHECK(!blockman.ReadBlock(read_block, pos2, {}));
        BOOST_CHECK_EQUAL(read_block.nVersion, 2);
    }

    // During reindex, the flat file block storage will not be written to.
    // UpdateBlockInfo will, however, update the blockfile metadata.
    // Verify this behavior by attempting (and failing) to write block 3 data
    // to block 2 location.
    CBlockFileInfo* block_data = blockman.GetBlockFileInfo(0);
    BOOST_CHECK_EQUAL(block_data->nBlocks, 2);
    blockman.UpdateBlockInfo(block3, /*nHeight=*/3, /*pos=*/pos2);
    // Metadata is updated...
    BOOST_CHECK_EQUAL(block_data->nBlocks, 3);
    // ...but there are still only two blocks in the file
    BOOST_CHECK_EQUAL(blockman.CalculateCurrentUsage(), (TEST_BLOCK_SIZE + STORAGE_HEADER_BYTES) * 2);

    // Block 2 was not overwritten:
    BOOST_CHECK(!blockman.ReadBlock(read_block, pos2, {}));
    BOOST_CHECK_EQUAL(read_block.nVersion, 2);
}

BOOST_AUTO_TEST_SUITE_END()
