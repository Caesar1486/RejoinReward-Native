#pragma once

#include <filesystem>
#include <string>
#include <unordered_map>

#include "core/Types.h"
#include "infra/Log.h"

namespace rejoin::infra {

// data/lastseen.json：XUID -> 上次在线时间 / 已领档位。tmp → bak → rename，断电不写半个文件。
class SeenStore {
public:
    SeenStore(std::filesystem::path path, Log* log) : mPath(std::move(path)), mLog(log) {}

    void load();
    [[nodiscard]] core::SeenRecord const* find(std::string const& xuid) const;
    bool upsert(std::string const& xuid, core::SeenRecord record); // 立即落盘
    [[nodiscard]] core::SeenRecord const* findByName(std::string const& name) const;
    bool                                  replaceByName(std::string const& name, core::SeenRecord record);
    void                                  clear(); // 清空台账并落盘
    [[nodiscard]] std::size_t size() const { return mRecords.size(); }

private:
    bool writeDoc();

    std::filesystem::path                             mPath;
    Log*                                              mLog;
    std::unordered_map<std::string, core::SeenRecord> mRecords;
};

} // namespace rejoin::infra
