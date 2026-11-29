#include <cstdio>
#include <string>
#include <vector>

#include "core/ClaimRules.h"
#include "core/TierRules.h"

namespace {

int gChecks = 0;
int gFailures = 0;

void check(bool condition, const char* what) {
    ++gChecks;
    if (!condition) {
        ++gFailures;
        std::printf("FAIL: %s\n", what);
    }
}

using namespace rejoin::core;

constexpr long long kDay = 86400;

RejoinConfig baseConfig() {
    RejoinConfig config;
    config.minDays = 30;
    config.tiers    = {
        {30, "归来", {{"minecraft:iron_block", 8}}},
        {90, "久别", {{"minecraft:diamond_block", 2}}},
    };
    return config;
}

void testDaysSince() {
    check(daysSince(100 * kDay, 70 * kDay) == 30, "70 天前 -> 30");
    check(daysSince(70 * kDay, 100 * kDay) == 0, "未来时间 -> 0");
    check(daysSince(70 * kDay, 0) == 0, "无记录 -> 0");
    check(daysSince(70 * kDay + 3600, 70 * kDay) == 0, "不足一天向下取整");
}

void testTierFor() {
    RejoinConfig config = baseConfig();
    check(tierFor(config.tiers, 29) == nullptr, "29 天无档位");
    check(tierFor(config.tiers, 30)->minDays == 30, "30 天命中 30 档");
    check(tierFor(config.tiers, 89)->minDays == 30, "89 天仍命中 30 档");
    check(tierFor(config.tiers, 365)->minDays == 90, "365 天命中最高档 90");
}

void testNormalizeBlocks() {
    RejoinConfig empty;
    auto         normalized = normalize(empty);
    check(normalized.config.tiers.size() == 5, "空表回退五档");
    check(normalized.config.tiers.front().minDays == 30, "首档 30 天");

    bool hasBlock = false;
    for (auto const& item : normalized.config.tiers.front().items) {
        if (item.type.find("_block") != std::string::npos) hasBlock = true;
        check(item.count >= 1 && item.count <= 64, "方块数量被钳制到 1..64");
        check(isValidItemId(item.type), "内置物品标识合法");
    }
    check(hasBlock, "默认奖励是方块资源");

    RejoinConfig bad;
    bad.minDays = 30;
    bad.tiers.push_back({10, "", {{"IRON BLOCK", 1}, {"minecraft:iron_block", 1}, {"minecraft:iron_block", 2}}});
    auto fixed = normalize(bad);
    check(fixed.config.tiers.front().minDays == 30, "低于 minDays 的首档被抬起");
    check(fixed.config.tiers.front().items.size() == 1, "非法标识被丢弃、重复合并");
    check(fixed.config.tiers.front().items.front().count == 3, "重复物品数量合并");
    check(!fixed.warnings.empty(), "归一过程留下告警");
}

void testRequiredStacks() {
    std::vector<ItemSpec> items{{"minecraft:iron_block", 64}, {"minecraft:gold_block", 65}, {"minecraft:diamond_block", 0}};
    check(requiredStacks(items) == 1 + 2, "65 个方块算 2 格");
}

void testDecide() {
    RejoinConfig config = baseConfig();
    long long const now = 300 * kDay;

    check(!decide(nullptr, now, config).eligible, "无记录不可领");

    SeenRecord fresh;
    fresh.lastSeen = now - 10 * kDay;
    auto d1 = decide(&fresh, now, config);
    check(!d1.eligible && d1.reason.find("未达最低档") != std::string::npos, "10 天不可领");

    SeenRecord absent;
    absent.lastSeen = now - 40 * kDay;
    auto d2 = decide(&absent, now, config);
    check(d2.eligible && d2.tierDays == 30 && !d2.pending, "40 天可领 30 档");

    SeenRecord claimed;
    claimed.lastSeen     = now - 40 * kDay;
    claimed.lastClaimDays = 30;
    claimed.lastClaimAt   = now - 10 * kDay;
    auto d3 = decide(&claimed, now, config);
    check(!d3.eligible && d3.reason.find("冷却") != std::string::npos, "同档冷却生效");

    SeenRecord cooled;
    cooled.lastSeen      = now - 200 * kDay;
    cooled.lastClaimDays = 30;
    cooled.lastClaimAt   = now - 60 * kDay;
    auto d4 = decide(&cooled, now, config);
    check(d4.eligible && d4.tierDays == 90, "冷却结束后命中更高档");

    SeenRecord pending;
    pending.pendingDays = 90;
    pending.lastSeen    = now - 1 * kDay;
    auto d5 = decide(&pending, now, config);
    check(d5.eligible && d5.pending && d5.tierDays == 90, "待领取优先补发");

    RejoinConfig disabled = config;
    disabled.enabled      = false;
    check(!decide(&absent, now, disabled).eligible, "总开关关闭不可领");

    SeenRecord coinPending;
    coinPending.pendingCoins = 500;
    auto d6 = decide(&coinPending, now, config);
    check(d6.eligible && d6.pending && d6.tierDays == 0, "只有金币挂起也能补领");

    RejoinConfig pureCoin;
    pureCoin.economyEnabled = true;
    pureCoin.payCommand     = "givemoney {player} {amount}";
    pureCoin.tiers.push_back(Tier{30, "纯金币", {}, 300});
    auto normalizedCoin = normalize(pureCoin);
    check(normalizedCoin.config.economyEnabled, "经济配置生效");
    check(normalizedCoin.config.tiers.size() == 1, "纯金币档位不被丢弃");
    check(normalizedCoin.config.tiers.front().coins == 300, "金币数量保留");

    RejoinConfig noPay = pureCoin;
    noPay.payCommand   = "givemoney Steve 100";
    auto rejected      = normalize(noPay);
    check(!rejected.config.economyEnabled, "缺占位符的命令被拒绝");
    check(rejected.config.tiers.front().coins == 0, "命令不可用时金币归零");
    check(!rejected.warnings.empty(), "拒绝命令留下告警");
}

} // namespace

int main() {
    testDaysSince();
    testTierFor();
    testNormalizeBlocks();
    testRequiredStacks();
    testDecide();

    std::printf("%d checks, %d failures\n", gChecks, gFailures);
    return gFailures == 0 ? 0 : 1;
}
