#include "domain/RejoinService.h"

#include "core/ClaimRules.h"
#include "core/TierRules.h"

#include "mc/world/actor/player/Player.h"

namespace rejoin::domain {

namespace {

long long nowSeconds() {
    using namespace std::chrono;
    return duration_cast<seconds>(system_clock::now().time_since_epoch()).count();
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
        mLog->info("RejoinReward 已加载： " + std::to_string(tierCount()) + " 档，台账 " +
                   std::to_string(mStore.size()) + " 人");
    }
}

void RejoinService::onJoin(std::string const& xuid, std::string const& name, bool autoClaim, Player* player) {
    long long const now = nowSeconds();
    auto const*     rec = mStore.find(xuid);

    core::ClaimDecision decision = core::decide(rec, now, mConfig.config);

    // 先把 lastSeen 推到当前：本次在线不参与下一次的离开天数计算。
    core::SeenRecord updated = rec != nullptr ? *rec : core::SeenRecord{};
    updated.name     = name;
    updated.lastSeen = now;
    (void)mStore.upsert(xuid, std::move(updated));

    if (!autoClaim || !decision.eligible || player == nullptr) return;

    auto outcome = giveFor(*player, xuid, name, decision.tierDays);
    if (outcome.ok) {
        player->sendMessage("[回归奖励] " + outcome.message);
        if (mLog) mLog->info("自动发放回归奖励：" + name + "（档位 " + std::to_string(decision.tierDays) + " 天）");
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

    return giveFor(player, xuid, name, decision.tierDays);
}

Outcome RejoinService::giveFor(::Player& player, std::string const& xuid, std::string const& name, int tierDays) {
    core::Tier const* tier = nullptr;
    for (auto const& candidate : mConfig.config.tiers) {
        if (candidate.minDays == tierDays) {
            tier = &candidate;
            break;
        }
    }
    if (tier == nullptr) return {false, "档位 " + std::to_string(tierDays) + " 天不在配置里"};

    auto give = mGiver.give(player, tier->items);
    if (!give.ok) {
        // 背包满：挂起档位，下次登录或 /rejoin claim 时补发，不消耗任何次数。
        auto const*        old = mStore.find(xuid);
        core::SeenRecord   rec = old != nullptr ? *old : core::SeenRecord{};
        rec.name               = name;
        rec.pendingDays        = tierDays;
        (void)mStore.upsert(xuid, std::move(rec));
        return {false, give.message};
    }

    auto const*      old = mStore.find(xuid);
    core::SeenRecord rec = old != nullptr ? *old : core::SeenRecord{};
    rec.name             = name;
    rec.lastClaimDays    = tier->minDays;
    rec.lastClaimAt      = nowSeconds();
    rec.pendingDays      = 0;
    rec.returns          = rec.returns + 1;
    if (!mStore.upsert(xuid, std::move(rec))) {
        return {true, "奖励已发放（" + std::to_string(give.given) + " 组），但台账写入失败，请检查 data/lastseen.json"};
    }
    return {true, "已发放「" + tier->title + "」：" + std::to_string(give.given) + " 组方块资源"};
}

Outcome RejoinService::resetByName(std::string const& name, bool all) {
    if (all) {
        mStore.clear();
        return {true, "已清空全部回归记录"};
    }
    if (name.empty()) return {false, "请指定玩家名"};
    // 台账以 XUID 为键；按名字查需要遍历，规模小，代价可接受。
    // 这里只清 pendingDays 与领取标记，不改 lastSeen，避免把离开天数清零。
    bool found = false;
    if (auto const* rec = mStore.findByName(name)) {
        core::SeenRecord updated = *rec;
        updated.lastClaimDays    = 0;
        updated.lastClaimAt      = 0;
        updated.pendingDays      = 0;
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
    text += " warnings=" + std::to_string(mConfig.warnings.size());
    return {true, text};
}

} // namespace rejoin::domain
