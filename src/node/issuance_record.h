// Distributed under the MIT software license; see COPYING.
#ifndef RTNC_NODE_ISSUANCE_RECORD_H
#define RTNC_NODE_ISSUANCE_RECORD_H

#include <consensus/rtnc_primary_accounting.h>
#include <serialize.h>
#include <uint256.h>

#include <cstdint>
#include <ios>

namespace node {

/** Monetary metadata for one validated block; not a validity proof.
 * Version 1 lacked outstanding supply and is deliberately not inferred/migrated.
 */
struct IssuanceRecord {
    static constexpr uint32_t CURRENT_VERSION{2};

    uint32_t version{0};
    uint256 block_hash{};
    uint256 parent_hash{};
    CAmount primary_issued{0};
    CAmount outstanding{0};

    IssuanceRecord() = default;

    IssuanceRecord(const uint256& block, const uint256& parent,
                   Consensus::PrimaryMoneyState state)
        : version{CURRENT_VERSION}, block_hash{block}, parent_hash{parent},
          primary_issued{state.primary_issued}, outstanding{state.outstanding} {}

    Consensus::PrimaryMoneyState State() const
    {
        return {primary_issued, outstanding};
    }

    bool IsValid() const
    {
        return version == CURRENT_VERSION && !block_hash.IsNull() &&
            block_hash != parent_hash && Consensus::PrimaryMoneyRange(State());
    }

    bool Matches(const uint256& block, const uint256& parent) const
    {
        return IsValid() && block_hash == block && parent_hash == parent;
    }

    SERIALIZE_METHODS(IssuanceRecord, obj)
    {
        READWRITE(obj.version);
        if (obj.version != CURRENT_VERSION) {
            throw std::ios_base::failure("Unsupported RTNC monetary record version");
        }
        READWRITE(obj.block_hash, obj.parent_hash, obj.primary_issued, obj.outstanding);
        if (!obj.IsValid()) {
            throw std::ios_base::failure("Invalid RTNC monetary record");
        }
    }
};

} // namespace node
#endif // RTNC_NODE_ISSUANCE_RECORD_H
