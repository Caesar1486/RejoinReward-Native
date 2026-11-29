#pragma once

#include <memory>

#include "ll/api/mod/NativeMod.h"

#include "domain/RejoinService.h"
#include "entry/CommandEntry.h"
#include "entry/EventEntry.h"
#include "infra/Log.h"

namespace rejoin {

class RejoinRewardMod {
public:
    static RejoinRewardMod& getInstance();

    RejoinRewardMod();

    [[nodiscard]] ll::mod::NativeMod& getSelf() const { return mSelf; }

    bool load();
    bool enable();
    bool disable();

private:
    ll::mod::NativeMod&                          mSelf;
    std::unique_ptr<infra::Log>                  mLog;
    std::unique_ptr<domain::RejoinService>       mService;
    std::unique_ptr<entry::CommandEntry>         mCommands;
    std::unique_ptr<entry::EventEntry>           mEvents;
};

} // namespace rejoin
