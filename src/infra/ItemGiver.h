#pragma once

class Player; // 前置声明，头文件不拖 mc 世界头进来

#include <string>
#include <vector>

#include "core/Types.h"

namespace rejoin::infra {

struct GiveResult {
    bool        ok{false};
    std::string message; // 失败时给玩家看的原因；成功时为空
    int         given{0};
};

// 只负责“把物品塞进玩家背包”。先查空位再发放，避免出现半套礼包。
class ItemGiver {
public:
    [[nodiscard]] GiveResult give(::Player& player, std::vector<core::ItemSpec> const& items);
};

} // namespace rejoin::infra
