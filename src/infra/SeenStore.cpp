#include "infra/SeenStore.h"

#include <fstream>
#include <sstream>

#include <nlohmann/json.hpp>

namespace rejoin::infra {

namespace {
using nlohmann::json;
constexpr int kSchema = 1;
}

void SeenStore::load() {
    mRecords.clear();
    if (!std::filesystem::exists(mPath)) return;

    std::ifstream in(mPath, std::ios::binary);
    if (!in) {
        if (mLog) mLog->warn("无法读取 lastseen.json，按空表启动");
        return;
    }
    std::stringstream buf;
    buf << in.rdbuf();
    json doc = json::parse(buf.str(), nullptr, false);
    if (doc.is_discarded() || !doc.is_object()) {
        if (mLog) mLog->error("lastseen.json 损坏，按空表启动（玩家会重新算离开天数）");
        return;
    }
    if (!doc.contains("players") || !doc["players"].is_object()) return;

    for (auto it = doc["players"].begin(); it != doc["players"].end(); ++it) {
        if (!it.value().is_object()) continue;
        core::SeenRecord rec;
        if (it.value().contains("name") && it.value()["name"].is_string()) rec.name = it.value()["name"].get<std::string>();
        if (it.value().contains("lastSeen") && it.value()["lastSeen"].is_number_integer()) rec.lastSeen = it.value()["lastSeen"].get<long long>();
        if (it.value().contains("lastClaimDays") && it.value()["lastClaimDays"].is_number_integer()) rec.lastClaimDays = it.value()["lastClaimDays"].get<int>();
        if (it.value().contains("lastClaimAt") && it.value()["lastClaimAt"].is_number_integer()) rec.lastClaimAt = it.value()["lastClaimAt"].get<long long>();
        if (it.value().contains("pendingDays") && it.value()["pendingDays"].is_number_integer()) rec.pendingDays = it.value()["pendingDays"].get<int>();
        if (it.value().contains("pendingCoins") && it.value()["pendingCoins"].is_number_integer()) rec.pendingCoins = it.value()["pendingCoins"].get<long long>();
        if (it.value().contains("returns") && it.value()["returns"].is_number_integer()) rec.returns = it.value()["returns"].get<int>();
        mRecords.emplace(it.key(), rec);
    }
}

core::SeenRecord const* SeenStore::find(std::string const& xuid) const {
    auto it = mRecords.find(xuid);
    return it == mRecords.end() ? nullptr : &it->second;
}

bool SeenStore::upsert(std::string const& xuid, core::SeenRecord record) {
    mRecords[xuid] = std::move(record);
    return writeDoc();
}

core::SeenRecord const* SeenStore::findByName(std::string const& name) const {
    for (auto const& [key, value] : mRecords) {
        if (value.name == name) return &value;
    }
    return nullptr;
}

bool SeenStore::replaceByName(std::string const& name, core::SeenRecord record) {
    for (auto& [key, value] : mRecords) {
        if (value.name == name) {
            value = std::move(record);
            return writeDoc();
        }
    }
    return false;
}

void SeenStore::clear() {
    mRecords.clear();
    (void)writeDoc();
}

bool SeenStore::writeDoc() {
    json players = json::object();
    for (auto const& [key, value] : mRecords) {
        players[key] = {
            {"name", value.name},
            {"lastSeen", value.lastSeen},
            {"lastClaimDays", value.lastClaimDays},
            {"lastClaimAt", value.lastClaimAt},
            {"pendingDays", value.pendingDays},
            {"pendingCoins", value.pendingCoins},
            {"returns", value.returns},
        };
    }
    json doc{{"schema", kSchema}, {"players", players}};

    std::filesystem::create_directories(mPath.parent_path());
    std::string const text = doc.dump(2);
    auto const tmp = std::filesystem::path(mPath.string() + ".tmp");
    auto const bak = std::filesystem::path(mPath.string() + ".bak");

    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) {
            if (mLog) mLog->error("写入 lastseen.json 失败（临时文件）");
            return false;
        }
        out.write(text.data(), static_cast<std::streamsize>(text.size()));
        out.flush();
        if (!out) {
            if (mLog) mLog->error("写入 lastseen.json 失败（磁盘中断）");
            return false;
        }
    }

    std::error_code ec;
    if (std::filesystem::exists(mPath)) {
        std::filesystem::copy_file(mPath, bak, std::filesystem::copy_options::overwrite_existing, ec);
        ec.clear();
    }
    std::filesystem::rename(tmp, mPath, ec);
    if (ec) {
        if (mLog) mLog->error("替换 lastseen.json 失败：" + ec.message());
        return false;
    }
    return true;
}

} // namespace rejoin::infra
