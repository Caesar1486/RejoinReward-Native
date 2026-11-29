#pragma once

class Player;

#include <chrono>
#include <filesystem>
#include <string>

#include "core/ClaimRules.h"
#include "core/Types.h"
#include "infra/ConfigFile.h"
#include "infra/ItemGiver.h"
#include "infra/Log.h"
#include "infra/SeenStore.h"

namespace rejoin::domain {

struct Outcome {
    bool        ok{false};
    std::string message;
};

// 领取与台账的唯一入口：事件层、命令层都只调这里，保证判定规则只写一遍。
class RejoinService {
public:
    RejoinService(std::filesystem::path root, infra::Log* log);

    void reload();

    [[nodiscard]] core::RejoinConfig const& config() const { return mConfig.config; }
    [[nodiscard]] std::size_t               recordCount() const { return mStore.size(); }
    [[nodiscard]] int                       tierCount() const { return static_cast<int>(mConfig.config.tiers.size()); }

    // 进服：先按上次在线时间判定，再把 lastSeen 推到当前时刻。
    // 这样「在线期间」不会被算进离开天数，崩溃漏掉离服事件也只是少算，不会虚增。
    void onJoin(std::string const& xuid, std::string const& name, bool autoClaim, Player* player);

    // 离服：把 lastSeen 更新为当前时刻，作为下一段离开的起点。
    void onLeave(std::string const& xuid);

    Outcome claim(::Player& player);
    Outcome resetByName(std::string const& name, bool all);
    Outcome status() const;

private:
    [[nodiscard]] Outcome giveFor(::Player& player, std::string const& xuid, std::string const& name,
                                  core::ClaimDecision const& decision);
    [[nodiscard]] bool    payCoins(std::string const& playerName, long long amount) const;

    std::filesystem::path  mRoot;
    infra::Log*            mLog;
    infra::ConfigFile      mConfigFile;
    infra::SeenStore       mStore;
    infra::ItemGiver       mGiver;
    core::NormalizedConfig mConfig;
};

} // namespace rejoin::domain
