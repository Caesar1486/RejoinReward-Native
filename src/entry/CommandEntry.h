#pragma once

#include "domain/RejoinService.h"
#include "infra/Log.h"

namespace rejoin::entry {

class CommandEntry {
public:
    CommandEntry(domain::RejoinService& service, infra::Log& log) : mService(service), mLog(log) {}

    bool registerAll();

private:
    bool registerPlayerCommands();
    bool registerAdminCommands();

    domain::RejoinService& mService;
    infra::Log&            mLog;
    bool                   mRegistered{false};
};

} // namespace rejoin::entry
