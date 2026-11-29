#pragma once

#include <string>

#include "core/Types.h"

namespace rejoin::core {

// 一次登录时的领取判定结果。纯函数，不碰世界、不写盘，方便单测。
struct ClaimDecision {
    bool        eligible{false};
    int         tierDays{0};     // 命中的档位（minDays）
    bool        pending{false};  // 本次是在补发上次因背包满而挂起的档位
    std::string reason;          // 不可领时的原因；可领时为空
};

// 判定顺序：待领取补发 → 最低档门槛 → 同档位冷却。
// 冷却以「档位天数」为单位：365 天档领过之后，再等 365 天才可能重复拿到，
// 避免玩家反复上下线把最高档刷成日常奖励。
[[nodiscard]] ClaimDecision decide(SeenRecord const* record, long long now, RejoinConfig const& config);

} // namespace rejoin::core
