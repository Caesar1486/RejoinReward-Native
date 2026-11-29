#include "entry/CommandEntry.h"

#include "ll/api/command/CommandHandle.h"
#include "ll/api/command/CommandRegistrar.h"

#include "mc/server/commands/CommandOrigin.h"
#include "mc/server/commands/CommandOutput.h"
#include "mc/server/commands/CommandPermissionLevel.h"
#include "mc/world/actor/player/Player.h"

namespace rejoin::entry {

struct EmptyParams {};

struct NameParams {
    std::string name;
};

namespace {

::Player* originPlayer(CommandOrigin const& origin) {
    ::Actor* entity = origin.getEntity();
    if (entity == nullptr || !entity->isPlayer()) return nullptr;
    return static_cast<::Player*>(entity);
}

} // namespace

bool CommandEntry::registerAll() {
    if (mRegistered) return true;
    if (!registerPlayerCommands()) return false;
    if (!registerAdminCommands()) return false;
    mRegistered = true;
    mLog.info("命令 /rejoin 与 /rejoinadm 已注册");
    return true;
}

bool CommandEntry::registerPlayerCommands() {
    auto& command = ll::command::CommandRegistrar::getInstance(false).getOrCreateCommand(
        "rejoin",
        "回归奖励：查看与领取",
        CommandPermissionLevel::Any
    );

    command.overload<EmptyParams>().execute(
        [this](CommandOrigin const& origin, CommandOutput& output, EmptyParams const&) {
            auto* player = originPlayer(origin);
            if (player == nullptr) {
                output.error("该命令只能由玩家执行");
                return;
            }
            auto outcome = mService.claim(*player);
            if (!outcome.ok) {
                output.error("{}", outcome.message);
                return;
            }
            output.success("{}", outcome.message);
        }
    );

    command.overload<EmptyParams>().text("info").execute(
        [this](CommandOrigin const& origin, CommandOutput& output, EmptyParams const&) {
            auto* player = originPlayer(origin);
            if (player == nullptr) {
                output.error("该命令只能由玩家执行");
                return;
            }
            auto const& config = mService.config();
            output.success("回归奖励：{}", config.enabled ? "启用" : "关闭");
            output.success("自动发放：{}", config.autoClaim ? "开" : "关");
            output.success("最低档：{} 天，共 {} 档", config.minDays, mService.tierCount());
            output.success("台账人数：{}", mService.recordCount());
        }
    );

    command.overload<EmptyParams>().text("help").execute(
        [this](CommandOrigin const&, CommandOutput& output, EmptyParams const&) {
            output.success("/rejoin        领取本次回归奖励");
            output.success("/rejoin info   查看档位与台账概况");
            output.success("/rejoin help   显示本帮助");
            output.success("管理：/rejoinadm status|reload|reset <玩家>|resetall");
        }
    );

    return true;
}

bool CommandEntry::registerAdminCommands() {
    auto& command = ll::command::CommandRegistrar::getInstance(false).getOrCreateCommand(
        "rejoinadm",
        "回归奖励管理",
        CommandPermissionLevel::GameDirectors
    );

    command.overload<EmptyParams>().text("status").execute(
        [this](CommandOrigin const&, CommandOutput& output, EmptyParams const&) {
            output.success("{}", mService.status().message);
        }
    );

    command.overload<EmptyParams>().text("reload").execute(
        [this](CommandOrigin const&, CommandOutput& output, EmptyParams const&) {
            mService.reload();
            output.success("配置与台账已重新加载");
        }
    );

    command.overload<NameParams>().text("reset").required("name").execute(
        [this](CommandOrigin const&, CommandOutput& output, NameParams const& params) {
            auto outcome = mService.resetByName(params.name, false);
            outcome.ok ? output.success("{}", outcome.message) : output.error("{}", outcome.message);
        }
    );

    command.overload<EmptyParams>().text("resetall").execute(
        [this](CommandOrigin const&, CommandOutput& output, EmptyParams const&) {
            auto outcome = mService.resetByName("", true);
            outcome.ok ? output.success("{}", outcome.message) : output.error("{}", outcome.message);
        }
    );

    return true;
}

} // namespace rejoin::entry
