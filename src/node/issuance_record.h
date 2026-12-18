// Distributed under the MIT software license; see COPYING.
#ifndef RTNC_NODE_ISSUANCE_RECORD_H
#define RTNC_NODE_ISSUANCE_RECORD_H

#include <consensus/amount.h>
#include <serialize.h>
#include <uint256.h>

#include <cstdint>
#include <ios>

namespace node {

/** Persisted metadata for one fully validated block; not a validity proof. */
struct IssuanceRecord {
    static constexpr uint32_t CURRENT_VERSION{1};

    // A default object is invalid, not a verified zero-issuance record.
    uint32_t version{0};
    uint256 block_hash{};
    uint256 parent_hash{};
    CAmount primary_issued{0};

    IssuanceRecord() = default;

    IssuanceRecord(const uint256& block, const uint256& parent, CAmount total)
        : version{CURRENT_VERSION}, block_hash{block},
          parent_hash{parent}, primary_issued{total} {}

    bool IsValid() const
    {
        return version == CURRENT_VERSION &&
            !block_hash.IsNull() && block_hash != parent_hash &&
            MoneyRange(primary_issued);
    }

    bool Matches(const uint256& block, const uint256& parent) const
    {
        return IsValid() && block_hash == block && parent_hash == parent;
    }

    SERIALIZE_METHODS(IssuanceRecord, obj)
    {
        READWRITE(obj.version, obj.block_hash, obj.parent_hash, obj.primary_issued);
        if (!obj.IsValid()) {
            throw std::ios_base::failure("Invalid RTNC issuance record");
        }
    }
};

} // namespace node
#endif // RTNC_NODE_ISSUANCE_RECORD_H
