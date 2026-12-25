#include "domain/RejoinService.h"

#include "core/TierRules.h"

#include "ll/api/command/CommandRegistrar.h"
#include "ll/api/service/Bedrock.h"
#include "mc/server/ServerLevel.h"
#include "mc/server/commands/CommandOutput.h"
#include "mc/server/commands/CommandPermissionLevel.h"
#include "mc/server/commands/ServerCommandOrigin.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/level/dimension/DimensionType.h"

#include <cctype>

namespace rejoin::domain {

namespace {

long long nowSeconds() {
    using namespace std::chrono;
    return duration_cast<seconds>(system_clock::now().time_since_epoch()).count();
}

bool isValidPlayerName(std::string const& name) {
    if (name.empty() || name.size() > 16) return false;
    for (char c : name) {
        if (std::isalnum(static_cast<unsigned char>(c)) == 0 && c != '_') return false;
    }
    return true;
}

std::string joinBlocks(std::vector<core::ItemSpec> const& items) {
    std::string text;
    for (auto const& item : items) {
        if (!text.empty()) text += "、";
        text += item.type + " x" + std::to_string(item.count);
    }
    return text;
}

} // namespace

RejoinService::RejoinService(std::filesystem::path root, infra::Log* log)
: mRoot(std::move(root)),
  mLog(log),
  mConfigFile(mRoot / "config.json", log),
  mStore(mRoot / "data" / "lastseen.json", log),
  mGiver() {}

void RejoinService::reload() {
    mConfig = mConfigFile.load();
    mStore.load();
    if (mLog) {
        std::string line = "RejoinReward 已加载： " + std::to_string(tierCount()) + " 档，台账 " +
                           std::to_string(mStore.size()) + " 人";
        line += mConfig.config.economyEnabled ? ("，金币命令：" + mConfig.config.payCommand) : "，金币发放未启用";
        mLog->info(line);
    }
}

void RejoinService::onJoin(std::string const& xuid, std::string const& name, bool autoClaim, Player* player) {
    long long const now = nowSeconds();
    auto const*     rec = mStore.find(xuid);

    core::ClaimDecision decision = core::decide(rec, now, mConfig.config);

    // 先把 lastSeen 推到当前：本次在线不参与下一次的离开天数计算。
    core::SeenRecord updated = rec != nullptr ? *rec : core::SeenRecord{};
    updated.name             = name;
    updated.lastSeen         = now;
    (void)mStore.upsert(xuid, std::move(updated));

    if (!autoClaim || !decision.eligible || player == nullptr) return;

    auto outcome = giveFor(*player, xuid, name, decision);
    if (outcome.ok) {
        player->sendMessage("[回归奖励] " + outcome.message);
        if (mLog) {
            mLog->info("自动发放回归奖励：" + name + (decision.tierDays > 0
                                                          ? "（档位 " + std::to_string(decision.tierDays) + " 天）"
                                                          : "（补发挂起金币）"));
        }
    } else if (mLog) {
        mLog->warn("自动发放未完成：" + name + " — " + outcome.message);
    }
}

void RejoinService::onLeave(std::string const& xuid) {
    auto const* rec = mStore.find(xuid);
    if (rec == nullptr) return;
    core::SeenRecord updated = *rec;
    updated.lastSeen         = nowSeconds();
    (void)mStore.upsert(xuid, std::move(updated));
}

Outcome RejoinService::claim(::Player& player) {
    std::string const xuid = player.getXuid();
    std::string const name = player.getRealName();
    long long const   now  = nowSeconds();

    core::ClaimDecision decision = core::decide(mStore.find(xuid), now, mConfig.config);
    if (!decision.eligible) return {false, decision.reason};

    return giveFor(player, xuid, name, decision);
}

bool RejoinService::payCoins(std::string const& playerName, long long amount) const {
    if (!mConfig.config.economyEnabled || amount <= 0 || !isValidPlayerName(playerName)) return false;

    std::string command = mConfig.config.payCommand;
    auto replaceAll      = [](std::string text, std::string const& from, std::string const& to) {
        std::size_t pos = 0;
        while ((pos = text.find(from, pos)) != std::string::npos) {
            text.replace(pos, from.size(), to);
            pos += to.size();
        }
        return text;
    };
    command = replaceAll(std::move(command), "{player}", playerName);
    command = replaceAll(std::move(command), "{amount}", std::to_string(amount));

    auto level = ll::service::getLevel();
    if (!level) return false;

    ::ServerCommandOrigin origin(
        "RejoinReward",
        static_cast<::ServerLevel&>(*level),
        ::CommandPermissionLevel::Owner,
        ::DimensionType(0)
    );
    auto output = ll::command::CommandRegistrar::getServerInstance().executeCommand(
        command,
        origin,
        ::CommandOutputType::AllOutput
    );
    bool ok = output.mSuccessCount > 0;
    if (!ok && mLog) mLog->warn("金币命令执行失败：" + command);
    return ok;
}

Outcome RejoinService::giveFor(::Player& player, std::string const& xuid, std::string const& name,
                               core::ClaimDecision const& decision) {
    auto const* old = mStore.find(xuid);
    core::SeenRecord rec = old != nullptr ? *old : core::SeenRecord{};
    rec.name             = name;

    std::string detail;
    auto        append = [&](std::string const& part) {
        if (!detail.empty()) detail += "；";
        detail += part;
    };

    // 一、先补上次没发出去的金币。补不上就整次中止，挂起数额原样保留。
    if (rec.pendingCoins > 0) {
        long long const owed = rec.pendingCoins;
        if (!payCoins(name, owed)) {
            return {false,
                    "金币补发失败（" + std::to_string(owed) + "），已保留待领取；请检查 economy.payCommand"};
        }
        rec.pendingCoins = 0;
        append("补发金币 " + std::to_string(owed));
    }

    // 二、发方块。待领取时用挂起的档位，否则用本次命中的档位。
    int const         days = decision.pending ? rec.pendingDays : decision.tierDays;
    core::Tier const* tier = nullptr;
    for (auto const& candidate : mConfig.config.tiers) {
        if (candidate.minDays == days) {
            tier = &candidate;
            break;
        }
    }
    if (days > 0 && tier == nullptr) return {false, "档位 " + std::to_string(days) + " 天不在配置里"};

    int givenBlocks = 0;
    if (tier != nullptr && !tier->items.empty()) {
        auto give = mGiver.give(player, tier->items);
        if (!give.ok) {
            // 背包满：挂起档位，下次登录或 /rejoin claim 时补发，不消耗任何次数。
            // 这一档的金币还没发过，一并挂起，免得补发时只给方块。
            rec.pendingDays = tier->minDays;
            if (!decision.pending && tier->coins > 0) rec.pendingCoins += tier->coins;
            (void)mStore.upsert(xuid, std::move(rec));
            return {false, give.message};
        }
        givenBlocks     = give.given;
        rec.pendingDays = 0;
        append(std::to_string(givenBlocks) + " 组方块（" + joinBlocks(tier->items) + "）");
    }

    // 三、这一档的金币：只在新领取时发，挂起补发不会重复。
    bool coinsPending = false;
    if (tier != nullptr && !decision.pending && tier->coins > 0) {
        if (payCoins(name, tier->coins)) {
            append("金币 " + std::to_string(tier->coins));
        } else {
            rec.pendingCoins += tier->coins;
            coinsPending = true;
            append("金币 " + std::to_string(tier->coins) + "（暂未发放，已挂起）");
        }
    }

    // 四、记账：消耗这一档，避免同一段离开重复领。
    if (!decision.pending && tier != nullptr) {
        rec.lastClaimDays = tier->minDays;
        rec.lastClaimAt   = nowSeconds();
        rec.returns       = rec.returns + 1;
    }

    if (detail.empty()) detail = "没有可发放的内容";
    if (coinsPending) detail += "；经济插件恢复后登录即自动补发";
    if (!mStore.upsert(xuid, std::move(rec))) {
        return {true, "已发放：" + detail + "，但台账写入失败，请检查 data/lastseen.json"};
    }
    return {true, "已发放：" + detail};
}

Outcome RejoinService::resetByName(std::string const& name, bool all) {
    if (all) {
        mStore.clear();
        return {true, "已清空全部回归记录"};
    }
    if (name.empty()) return {false, "请指定玩家名"};
    // 台账以 XUID 为键；按名字查需要遍历，规模小，代价可接受。
    // 这里只清 pendingDays/pendingCoins 与领取标记，不改 lastSeen，避免把离开天数清零。
    bool found = false;
    if (auto const* rec = mStore.findByName(name)) {
        core::SeenRecord updated = *rec;
        updated.lastClaimDays    = 0;
        updated.lastClaimAt      = 0;
        updated.pendingDays      = 0;
        updated.pendingCoins     = 0;
        found                    = mStore.replaceByName(name, std::move(updated));
    }
    return {found, found ? "已重置 " + name + " 的领取标记" : "台账里没有 " + name};
}

Outcome RejoinService::status() const {
    std::string text = "enabled=" + std::string(mConfig.config.enabled ? "true" : "false");
    text += " autoClaim=" + std::string(mConfig.config.autoClaim ? "true" : "false");
    text += " minDays=" + std::to_string(mConfig.config.minDays);
    text += " tiers=" + std::to_string(tierCount());
    text += " records=" + std::to_string(mStore.size());
    text += " economy=" + (mConfig.config.economyEnabled ? mConfig.config.payCommand : std::string("off"));
    text += " warnings=" + std::to_string(mConfig.warnings.size());
    return {true, text};
}

} // namespace rejoin::domain
