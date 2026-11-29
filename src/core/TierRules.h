#pragma once

#include <string>
#include <vector>

#include "core/Types.h"

namespace rejoin::core {

[[nodiscard]] bool isValidItemId(std::string_view id);

// 归一：tiers 按 minDays 升序、去重、物品去重合并、坏档丢弃；空表回退内置五档。
[[nodiscard]] NormalizedConfig normalize(RejoinConfig input);

// 返回满足 days >= minDays 的最高一档；不满足返回 nullptr。
[[nodiscard]] Tier const* tierFor(std::vector<Tier> const& tiers, long long days);

// 距离上次在线多少天（向下取整，负数按 0）。
[[nodiscard]] long long daysSince(long long now, long long lastSeen);

// 背包格数估算：每 64 个算一组。
[[nodiscard]] int requiredStacks(std::vector<ItemSpec> const& items);

} // namespace rejoin::core
