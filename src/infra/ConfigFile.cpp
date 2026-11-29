#include "infra/ConfigFile.h"

#include "core/TierRules.h"

#include <fstream>
#include <sstream>

#include <nlohmann/json.hpp>

namespace rejoin::infra {

namespace {

using nlohmann::json;

json toJson(core::RejoinConfig const& cfg) {
    json tiers = json::array();
    for (auto const& tier : cfg.tiers) {
        json items = json::array();
        for (auto const& item : tier.items) items.push_back({{"type", item.type}, {"count", item.count}});
        tiers.push_back({{"minDays", tier.minDays}, {"title", tier.title}, {"items", items}, {"coins", tier.coins}});
    }
    return json{{"enabled", cfg.enabled},
                {"autoClaim", cfg.autoClaim},
                {"minDays", cfg.minDays},
                {"economy", {{"enabled", cfg.economyEnabled}, {"payCommand", cfg.payCommand}}},
                {"tiers", tiers}};
}

} // namespace

core::NormalizedConfig ConfigFile::load() {
    core::RejoinConfig raw;

    if (!std::filesystem::exists(mPath)) {
        if (mLog) mLog->info("未找到 config.json，使用内置默认配置");
        auto normalized = core::normalize(raw);
        save(normalized);
        return normalized;
    }

    std::ifstream in(mPath, std::ios::binary);
    if (!in) {
        if (mLog) mLog->warn("配置读取失败，使用默认配置");
        return core::normalize(raw);
    }
    std::stringstream buf;
    buf << in.rdbuf();
    json doc = json::parse(buf.str(), nullptr, false);
    if (doc.is_discarded() || !doc.is_object()) {
        if (mLog) mLog->error("config.json 不是合法 JSON，使用默认配置（原文件未覆盖）");
        return core::normalize(raw);
    }

    if (doc.contains("enabled") && doc["enabled"].is_boolean()) raw.enabled = doc["enabled"].get<bool>();
    if (doc.contains("autoClaim") && doc["autoClaim"].is_boolean()) raw.autoClaim = doc["autoClaim"].get<bool>();
    if (doc.contains("minDays") && doc["minDays"].is_number_integer()) raw.minDays = doc["minDays"].get<int>();
    if (doc.contains("economy") && doc["economy"].is_object()) {
        auto const& eco = doc["economy"];
        if (eco.contains("enabled") && eco["enabled"].is_boolean()) raw.economyEnabled = eco["enabled"].get<bool>();
        if (eco.contains("payCommand") && eco["payCommand"].is_string()) raw.payCommand = eco["payCommand"].get<std::string>();
    }

    if (doc.contains("tiers") && doc["tiers"].is_array()) {
        for (auto const& item : doc["tiers"]) {
            if (!item.is_object()) continue;
            core::Tier tier;
            if (item.contains("minDays") && item["minDays"].is_number_integer()) tier.minDays = item["minDays"].get<int>();
            if (item.contains("title") && item["title"].is_string()) tier.title = item["title"].get<std::string>();
            if (item.contains("coins") && item["coins"].is_number_integer()) tier.coins = item["coins"].get<long long>();
            if (item.contains("items") && item["items"].is_array()) {
                for (auto const& it : item["items"]) {
                    if (!it.is_object()) continue;
                    core::ItemSpec spec;
                    if (it.contains("type") && it["type"].is_string()) spec.type = it["type"].get<std::string>();
                    if (it.contains("count") && it["count"].is_number_integer()) spec.count = it["count"].get<int>();
                    if (!spec.type.empty()) tier.items.push_back(spec);
                }
            }
            raw.tiers.push_back(std::move(tier));
        }
    }

    auto normalized = core::normalize(std::move(raw));
    for (auto const& warning : normalized.warnings) {
        if (mLog) mLog->warn(warning);
    }
    return normalized;
}

void ConfigFile::save(core::NormalizedConfig const& config) {
    std::filesystem::create_directories(mPath.parent_path());
    std::ofstream out(mPath, std::ios::binary | std::ios::trunc);
    if (!out) {
        if (mLog) mLog->error("无法写入默认配置：" + mPath.string());
        return;
    }
    out << toJson(config.config).dump(2);
}

} // namespace rejoin::infra
