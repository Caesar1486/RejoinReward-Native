#include "core/ClaimRules.h"

#include "core/TierRules.h"

namespace rejoin::core {

ClaimDecision decide(SeenRecord const* record, long long now, RejoinConfig const& config) {
    if (!config.enabled) return {false, 0, false, "回归奖励已关闭"};

    // 上次背包满挂起的档位优先补发，不受本次离开天数影响。
    if (record != nullptr && record->pendingDays > 0) {
        return {true, record->pendingDays, true, {}};
    }

    if (record == nullptr || record->lastSeen <= 0) {
        return {false, 0, false, "首次进入服务器，没有上次在线记录"};
    }

    long long const days = daysSince(now, record->lastSeen);
    if (days < config.minDays) {
        return {false, 0, false, "距离上次在线 " + std::to_string(days) + " 天，未达最低档 " +
                                    std::to_string(config.minDays) + " 天"};
    }

    Tier const* tier = tierFor(config.tiers, days);
    if (tier == nullptr) {
        return {false, 0, false, "没有匹配的档位（检查配置里的 tiers）"};
    }

    // 同档位冷却：领取时间 + 档位天数 之后才允许再次命中同一档。
    if (record->lastClaimDays == tier->minDays && record->lastClaimAt > 0 &&
        now - record->lastClaimAt < static_cast<long long>(tier->minDays) * 86400LL) {
        return {false, 0, false, "「" + tier->title + "」已在 " + std::to_string(record->lastClaimDays) +
                                    " 天档领取过，冷却未结束"};
    }

    return {true, tier->minDays, false, {}};
}

} // namespace rejoin::core
