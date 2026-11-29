#include "infra/ItemGiver.h"

#include "core/TierRules.h"

#include "mc/world/actor/player/Player.h"
#include "mc/world/actor/player/Inventory.h"
#include "mc/world/item/ItemStack.h"

#include <utility>
#include <vector>

namespace rejoin::infra {

GiveResult ItemGiver::give(::Player& player, std::vector<core::ItemSpec> const& items) {
    Inventory& inventory = player.getInventory();

    int freeSlots = 0;
    int const size = inventory.getContainerSize();
    for (int slot = 0; slot < size; ++slot) {
        if (inventory.getItem(slot).isNull()) ++freeSlots;
    }

    int const needed = core::requiredStacks(items);
    if (freeSlots < needed) {
        return {false,
                "背包空间不足：需要 " + std::to_string(needed) + " 格，当前空位 " + std::to_string(freeSlots) +
                    " 格。请清理背包后重试（领取资格会保留）",
                0};
    }

    GiveResult result;

    // 先把所有条目建成 ItemStack 校验一遍，再动背包：避免“发到一半发现物品 id 写错”，
    // 玩家拿了半套却因为没记账可以再领一次。
    std::vector<ItemStack> stacks;
    stacks.reserve(items.size());
    for (auto const& spec : items) {
        ItemStack stack;
        stack.reinit(spec.type, spec.count, 0);
        if (stack.isNull()) {
            result.message = "配置里有服务端不认识的物品：" + spec.type + "（本次未发放任何物品）";
            return result;
        }
        stacks.push_back(std::move(stack));
    }

    for (auto& stack : stacks) {
        if (!inventory.add(stack)) {
            result.message = "背包写入失败，已发放 " + std::to_string(result.given) + " 组，剩余未发放";
            return result;
        }
        ++result.given;
    }
    result.ok = true;
    return result;
}

} // namespace rejoin::infra
