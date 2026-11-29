#include "core/TierRules.h"

#include <algorithm>
#include <cctype>

namespace rejoin::core {

namespace {

constexpr int kMaxCountPerStack = 64;

std::string trim(std::string v) {
    auto notSpace = [](unsigned char c) { return std::isspace(c) == 0; };
    v.erase(v.begin(), std::find_if(v.begin(), v.end(), notSpace));
    v.erase(std::find_if(v.rbegin(), v.rend(), notSpace).base(), v.end());
    return v;
}

} // namespace

bool isValidItemId(std::string_view id) {
    if (id.size() < 3 || id.size() > 64) return false;
    auto colon = id.find(':');
    if (colon == std::string_view::npos || colon == 0 || colon + 1 >= id.size()) return false;
    for (char c : id) {
        bool ok = std::islower(static_cast<unsigned char>(c)) != 0 ||
                  std::isdigit(static_cast<unsigned char>(c)) != 0 || c == ':' || c == '_' || c == '.' || c == '-';
        if (!ok) return false;
    }
    return true;
}

NormalizedConfig normalize(RejoinConfig input) {
    NormalizedConfig out;
    out.config.enabled   = input.enabled;
    out.config.autoClaim = input.autoClaim;
    out.config.minDays   = std::clamp(input.minDays, 1, 3650);

    // 经济插件：开关打开、模板同时含 {player} 与 {amount}、不换行才算可用。
    // 不可用时把各档 coins 归零并告警，避免运行时发了方块却把金币悄悄挂起。
    std::string pay = trim(input.payCommand);
    bool economyUsable = input.economyEnabled && !pay.empty() && pay.size() <= 200 &&
                         pay.find("{player}") != std::string::npos &&
                         pay.find("{amount}") != std::string::npos &&
                         pay.find('\n') == std::string::npos;
    out.config.economyEnabled = economyUsable;
    out.config.payCommand     = economyUsable ? pay : std::string{};
    if (input.economyEnabled && !economyUsable) {
        out.warnings.push_back("economy.payCommand 不可用（需要同时包含 {player} 与 {amount}，且不能换行），金币发放已关闭");
    }

    for (auto const& raw : input.tiers) {
        Tier tier;
        tier.minDays = std::clamp(raw.minDays, 1, 3650);
        tier.title   = trim(raw.title);
        if (tier.title.empty()) tier.title = "回归礼·" + std::to_string(tier.minDays) + " 天";
        tier.coins   = economyUsable ? std::max(0LL, raw.coins) : 0LL;

        for (auto const& item : raw.items) {
            std::string const id = trim(item.type);
            if (!isValidItemId(id)) {
                out.warnings.push_back("忽略非法物品标识：" + (id.empty() ? std::string("<空>") : id));
                continue;
            }
            int const count = std::clamp(item.count, 1, kMaxCountPerStack);
            auto it = std::find_if(tier.items.begin(), tier.items.end(),
                                   [&](ItemSpec const& s) { return s.type == id; });
            if (it == tier.items.end()) tier.items.push_back({id, count});
            else it->count = std::clamp(it->count + count, 1, kMaxCountPerStack);
        }
        if (tier.items.empty() && tier.coins <= 0) {
            out.warnings.push_back("档位 " + std::to_string(tier.minDays) + " 天没有任何奖励，已跳过");
            continue;
        }

        auto dup = std::find_if(out.config.tiers.begin(), out.config.tiers.end(),
                                [&](Tier const& t) { return t.minDays == tier.minDays; });
        if (dup != out.config.tiers.end()) {
            out.warnings.push_back("重复的档位 " + std::to_string(tier.minDays) + " 天，保留第一个");
            continue;
        }
        out.config.tiers.push_back(std::move(tier));
    }

    std::sort(out.config.tiers.begin(), out.config.tiers.end(),
              [](Tier const& a, Tier const& b) { return a.minDays < b.minDays; });

    if (out.config.tiers.empty()) {
        out.warnings.push_back("tiers 为空，已回退内置五档（方块资源）");
        out.config.tiers = {
            {30, "回归礼·归来", {{"minecraft:iron_block", 8}, {"minecraft:redstone_block", 4}, {"minecraft:quartz_block", 16}}},
            {60, "回归礼·挂念", {{"minecraft:gold_block", 4}, {"minecraft:iron_block", 16}, {"minecraft:emerald_block", 2}}},
            {90, "回归礼·久别", {{"minecraft:diamond_block", 2}, {"minecraft:gold_block", 8}, {"minecraft:lapis_block", 4}}},
            {180, "回归礼·重逢", {{"minecraft:netherite_block", 1}, {"minecraft:diamond_block", 4}, {"minecraft:emerald_block", 6}}},
            {365, "回归礼·故人", {{"minecraft:netherite_block", 2}, {"minecraft:diamond_block", 8}, {"minecraft:emerald_block", 12}, {"minecraft:gold_block", 16}}},
        };
    }

    // minDays 不能小于全局门槛，否则第一档永远不可达
    if (out.config.tiers.front().minDays < out.config.minDays) {
        out.warnings.push_back("最低档位低于 minDays，已抬到 " + std::to_string(out.config.minDays));
        out.config.tiers.front().minDays = out.config.minDays;
    }

    return out;
}

Tier const* tierFor(std::vector<Tier> const& tiers, long long days) {
    Tier const* best = nullptr;
    for (auto const& tier : tiers) {
        if (days >= tier.minDays && (best == nullptr || tier.minDays > best->minDays)) best = &tier;
    }
    return best;
}

long long daysSince(long long now, long long lastSeen) {
    if (lastSeen <= 0) return 0;
    long long diff = now - lastSeen;
    if (diff <= 0) return 0;
    return diff / 86400;
}

int requiredStacks(std::vector<ItemSpec> const& items) {
    int total = 0;
    for (auto const& item : items) {
        if (item.count <= 0) continue;
        total += (item.count + kMaxCountPerStack - 1) / kMaxCountPerStack;
    }
    return total;
}

} // namespace rejoin::core
