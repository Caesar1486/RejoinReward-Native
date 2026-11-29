#pragma once

#include "ll/api/event/EventBus.h"

#include "domain/RejoinService.h"
#include "infra/Log.h"

namespace rejoin::entry {

class EventEntry {
public:
    EventEntry(domain::RejoinService& service, infra::Log& log) : mService(service), mLog(log) {}

    bool subscribe();
    void unsubscribe();

private:
    domain::RejoinService& mService;
    infra::Log&            mLog;
    ll::event::ListenerPtr mJoinListener;
    ll::event::ListenerPtr mLeaveListener;
};

} // namespace rejoin::entry
