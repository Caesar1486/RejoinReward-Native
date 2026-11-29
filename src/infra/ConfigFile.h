#pragma once

#include <filesystem>

#include "core/Types.h"
#include "infra/Log.h"

namespace rejoin::infra {

class ConfigFile {
public:
    ConfigFile(std::filesystem::path path, Log* log) : mPath(std::move(path)), mLog(log) {}

    [[nodiscard]] core::NormalizedConfig load();
    void                             save(core::NormalizedConfig const& config);

private:
    std::filesystem::path mPath;
    Log*                  mLog;
};

} // namespace rejoin::infra
