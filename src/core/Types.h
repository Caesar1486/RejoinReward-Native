#pragma once

#include <string>
#include <vector>

namespace rejoin::core {

struct ItemSpec {
    std::string type; // "minecraft:iron_ingot"
    int         count{1};
};

// 一档回归奖励：离开天数达到 minDays 才能领，取满足条件的最高一档。
struct Tier {
    int                   minDays{30};
    std::string           title;
    std::vector<ItemSpec> items;
    long long             coins{0}; // 额外发放的金币，0 表示只发方块
};

struct RejoinConfig {
    bool              enabled{true};
    bool              autoClaim{true};
    int               minDays{30};
    bool              economyEnabled{false};
    std::string       payCommand; // {player} / {amount} 占位符
    std::vector<Tier> tiers;
};

// 按 XUID 记档：上次在线时间 + 已经领过的档位，避免同一段离开重复领。
struct SeenRecord {
    std::string name;
    long long   lastSeen{0};      // Unix 秒
    int         lastClaimDays{0}; // 本次回归已领档位的 minDays
    long long   lastClaimAt{0};   // 上次领取时间（Unix 秒），用于同档位冷却
    int         pendingDays{0};   // 背包满时暂存的待领档位（minDays），下次 /rejoin claim 补发
    long long   pendingCoins{0};  // 经济插件不可用时挂起的金币，下次补发
    int         returns{0};       // 累计回归次数

    [[nodiscard]] bool hasPending() const { return pendingDays > 0 || pendingCoins > 0; }
};

struct NormalizedConfig {
    RejoinConfig             config;
    std::vector<std::string> warnings;
};

} // namespace rejoin::core
