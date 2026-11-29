#include "mod/RejoinRewardMod.h"

#include "ll/api/mod/RegisterHelper.h"
#include "ll/api/service/Bedrock.h"

namespace rejoin {

RejoinRewardMod& RejoinRewardMod::getInstance() {
    static RejoinRewardMod instance;
    return instance;
}

RejoinRewardMod::RejoinRewardMod() : mSelf(*ll::mod::NativeMod::current()) {}

bool RejoinRewardMod::load() {
    mLog = std::make_unique<infra::Log>(getSelf().getLogger());

    // 目录随 LL 约定：config/config.json、data/lastseen.json，首次启动自动建。
    mService  = std::make_unique<domain::RejoinService>(getSelf().getConfigDir().parent_path(), mLog.get());
    mCommands = std::make_unique<entry::CommandEntry>(*mService, *mLog);
    mEvents   = std::make_unique<entry::EventEntry>(*mService, *mLog);

    mService->reload();
    return true;
}

bool RejoinRewardMod::enable() {
    if (!ll::service::getLevel()) {
        mLog->error("未检测到服务器世界，拒绝启用 RejoinReward");
        return false;
    }
    if (!mCommands->registerAll()) {
        mLog->error("命令注册失败，模组停止启用");
        return false;
    }
    if (!mEvents->subscribe()) {
        mLog->error("事件订阅失败，模组停止启用");
        return false;
    }
    mLog->info("RejoinReward 已启用");
    return true;
}

bool RejoinRewardMod::disable() {
    if (mEvents) mEvents->unsubscribe();
    if (mLog) mLog->info("RejoinReward 已停用");
    return true;
}

} // namespace rejoin

LL_REGISTER_MOD(rejoin::RejoinRewardMod, rejoin::RejoinRewardMod::getInstance());
