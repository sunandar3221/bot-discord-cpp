#include "database.hpp"
#include <fstream>
#include <iostream>
#include <chrono>
#include <algorithm>

static int64_t current_time_ms() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()
    ).count();
}

Database& Database::get() {
    static Database instance;
    return instance;
}

std::string Database::resolve_path(const std::string& filename) {
    std::vector<std::string> candidates = {
        filename,
        base_dir + "/" + filename,
        "../" + filename
    };
    for (const auto& c : candidates) {
        std::ifstream f(c);
        if (f.good()) return c;
    }
    return base_dir + "/" + filename;
}

void Database::init(const std::string& base_path) {
    base_dir = base_path;
}

// ----------------- ECONOMY -----------------
UserEconomy Database::get_economy(dpp::snowflake user_id) {
    std::lock_guard<std::mutex> lock(mtx_eco);
    std::string path = resolve_path("economy.json");
    std::ifstream file(path);
    json j;
    if (file.is_open()) {
        try { file >> j; } catch (...) { j = json::object(); }
    }
    std::string uid = std::to_string(user_id);
    UserEconomy eco;
    if (j.contains(uid)) {
        const auto& u = j[uid];
        eco.wallet = u.value("wallet", 0LL);
        eco.bank = u.value("bank", 0LL);
        eco.last_daily = u.value("lastDaily", 0LL);
        eco.last_work = u.value("lastWork", 0LL);
        if (u.contains("inventory") && u["inventory"].is_array()) {
            for (const auto& item : u["inventory"]) {
                if (item.is_string()) eco.inventory.push_back(item.get<std::string>());
            }
        }
    }
    return eco;
}

void Database::save_economy(dpp::snowflake user_id, const UserEconomy& data) {
    std::lock_guard<std::mutex> lock(mtx_eco);
    std::string path = resolve_path("economy.json");
    json j;
    {
        std::ifstream file(path);
        if (file.is_open()) {
            try { file >> j; } catch (...) { j = json::object(); }
        }
    }
    std::string uid = std::to_string(user_id);
    j[uid]["wallet"] = data.wallet;
    j[uid]["bank"] = data.bank;
    j[uid]["lastDaily"] = data.last_daily;
    j[uid]["lastWork"] = data.last_work;
    j[uid]["inventory"] = data.inventory;

    std::ofstream out(path);
    if (out.is_open()) {
        out << j.dump(2);
    }
}

std::vector<std::pair<dpp::snowflake, int64_t>> Database::get_economy_leaderboard(size_t limit) {
    std::lock_guard<std::mutex> lock(mtx_eco);
    std::string path = resolve_path("economy.json");
    std::ifstream file(path);
    json j;
    if (file.is_open()) {
        try { file >> j; } catch (...) { j = json::object(); }
    }
    std::vector<std::pair<dpp::snowflake, int64_t>> leaderboard;
    for (auto it = j.begin(); it != j.end(); ++it) {
        try {
            dpp::snowflake uid = std::stoull(it.key());
            int64_t wallet = it.value().value("wallet", 0LL);
            int64_t bank = it.value().value("bank", 0LL);
            leaderboard.emplace_back(uid, wallet + bank);
        } catch (...) {}
    }
    std::sort(leaderboard.begin(), leaderboard.end(), [](const auto& a, const auto& b) {
        return a.second > b.second;
    });
    if (leaderboard.size() > limit) {
        leaderboard.resize(limit);
    }
    return leaderboard;
}

// ----------------- LEVELING -----------------
UserLevel Database::get_level(dpp::snowflake user_id, const std::string& username) {
    std::lock_guard<std::mutex> lock(mtx_level);
    std::string path = resolve_path("levels.json");
    std::ifstream file(path);
    json j;
    if (file.is_open()) {
        try { file >> j; } catch (...) { j = json::object(); }
    }
    std::string uid = std::to_string(user_id);
    UserLevel lvl;
    lvl.username = username;
    if (j.contains(uid)) {
        lvl.xp = j[uid].value("xp", 0LL);
        lvl.level = j[uid].value("level", 1);
        lvl.username = j[uid].value("username", username);
    }
    return lvl;
}

bool Database::check_and_set_xp_cooldown(dpp::snowflake user_id, int cooldown_seconds) {
    std::lock_guard<std::mutex> lock(mtx_cd);
    int64_t now = current_time_ms();
    auto it = xp_cooldowns.find(user_id);
    if (it != xp_cooldowns.end()) {
        if (now - it->second < cooldown_seconds * 1000LL) {
            return false; // Still on cooldown
        }
    }
    xp_cooldowns[user_id] = now;
    return true; // Cooldown updated
}

bool Database::add_xp(dpp::snowflake user_id, const std::string& username, int xp_gained, int& new_level) {
    std::lock_guard<std::mutex> lock(mtx_level);
    std::string path = resolve_path("levels.json");
    json j;
    {
        std::ifstream file(path);
        if (file.is_open()) {
            try { file >> j; } catch (...) { j = json::object(); }
        }
    }
    std::string uid = std::to_string(user_id);
    int64_t xp = 0;
    int level = 1;
    if (j.contains(uid)) {
        xp = j[uid].value("xp", 0LL);
        level = j[uid].value("level", 1);
    }
    xp += xp_gained;
    bool leveled_up = false;
    int64_t xp_needed = level * 200LL;
    if (xp >= xp_needed) {
        level++;
        xp -= xp_needed;
        leveled_up = true;
    }
    j[uid]["xp"] = xp;
    j[uid]["level"] = level;
    j[uid]["username"] = username;
    new_level = level;

    std::ofstream out(path);
    if (out.is_open()) {
        out << j.dump(2);
    }
    return leveled_up;
}

// ----------------- JAIL -----------------
bool Database::is_jailed(dpp::snowflake user_id) {
    std::lock_guard<std::mutex> lock(mtx_jail);
    std::string path = resolve_path("jail.json");
    std::ifstream file(path);
    json j;
    if (file.is_open()) {
        try { file >> j; } catch (...) { return false; }
        return j.contains(std::to_string(user_id));
    }
    return false;
}

JailedUser Database::get_jailed_user(dpp::snowflake user_id) {
    std::lock_guard<std::mutex> lock(mtx_jail);
    std::string path = resolve_path("jail.json");
    std::ifstream file(path);
    json j;
    JailedUser data;
    data.user_id = user_id;
    if (file.is_open()) {
        try { file >> j; } catch (...) { return data; }
        std::string uid = std::to_string(user_id);
        if (j.contains(uid)) {
            const auto& node = j[uid];
            data.release_time = node.value("releaseTime", 0LL);
            data.reason = node.value("reason", "");
            if (node.contains("executorId")) {
                try { data.executor_id = std::stoull(node["executorId"].get<std::string>()); } catch (...) {}
            }
            if (node.contains("savedRoles") && node["savedRoles"].is_array()) {
                for (const auto& r : node["savedRoles"]) {
                    if (r.is_string()) {
                        try { data.saved_roles.push_back(std::stoull(r.get<std::string>())); } catch (...) {}
                    }
                }
            }
        }
    }
    return data;
}

void Database::set_jailed_user(dpp::snowflake user_id, const JailedUser& data) {
    std::lock_guard<std::mutex> lock(mtx_jail);
    std::string path = resolve_path("jail.json");
    json j;
    {
        std::ifstream file(path);
        if (file.is_open()) {
            try { file >> j; } catch (...) { j = json::object(); }
        }
    }
    std::string uid = std::to_string(user_id);
    j[uid]["releaseTime"] = data.release_time;
    j[uid]["reason"] = data.reason;
    j[uid]["executorId"] = std::to_string(data.executor_id);
    std::vector<std::string> role_strs;
    for (const auto& r : data.saved_roles) role_strs.push_back(std::to_string(r));
    j[uid]["savedRoles"] = role_strs;

    std::ofstream out(path);
    if (out.is_open()) out << j.dump(2);
}

void Database::remove_jailed_user(dpp::snowflake user_id) {
    std::lock_guard<std::mutex> lock(mtx_jail);
    std::string path = resolve_path("jail.json");
    json j;
    {
        std::ifstream file(path);
        if (file.is_open()) {
            try { file >> j; } catch (...) { return; }
        }
    }
    std::string uid = std::to_string(user_id);
    if (j.contains(uid)) {
        j.erase(uid);
        std::ofstream out(path);
        if (out.is_open()) out << j.dump(2);
    }
}

std::vector<JailedUser> Database::get_all_expired_jailed_users() {
    std::lock_guard<std::mutex> lock(mtx_jail);
    std::string path = resolve_path("jail.json");
    std::ifstream file(path);
    json j;
    std::vector<JailedUser> expired;
    if (file.is_open()) {
        try { file >> j; } catch (...) { return expired; }
        int64_t now = current_time_ms();
        for (auto it = j.begin(); it != j.end(); ++it) {
            try {
                dpp::snowflake uid = std::stoull(it.key());
                int64_t rel = it.value().value("releaseTime", 0LL);
                if (rel > 0 && now >= rel) {
                    JailedUser u;
                    u.user_id = uid;
                    u.release_time = rel;
                    u.reason = it.value().value("reason", "");
                    if (it.value().contains("savedRoles") && it.value()["savedRoles"].is_array()) {
                        for (const auto& r : it.value()["savedRoles"]) {
                            if (r.is_string()) {
                                try { u.saved_roles.push_back(std::stoull(r.get<std::string>())); } catch (...) {}
                            }
                        }
                    }
                    expired.push_back(u);
                }
            } catch (...) {}
        }
    }
    return expired;
}

// ----------------- COUNTING -----------------
CountingData Database::get_counting() {
    std::lock_guard<std::mutex> lock(mtx_count);
    std::string path = resolve_path("counting.json");
    std::ifstream file(path);
    json j;
    CountingData data;
    if (file.is_open()) {
        try { file >> j; } catch (...) { return data; }
        data.current_number = j.value("currentNumber", 0LL);
        data.last_user_id = j.value("lastUser", "");
        data.last_message_id = j.value("lastMessageId", "");
    }
    return data;
}

void Database::save_counting(const CountingData& data) {
    std::lock_guard<std::mutex> lock(mtx_count);
    std::string path = resolve_path("counting.json");
    json j;
    j["currentNumber"] = data.current_number;
    j["lastUser"] = data.last_user_id;
    j["lastMessageId"] = data.last_message_id;

    std::ofstream out(path);
    if (out.is_open()) out << j.dump(2);
}

// ----------------- WARNINGS -----------------
std::vector<UserWarning> Database::get_warnings(dpp::snowflake guild_id, dpp::snowflake user_id) {
    std::lock_guard<std::mutex> lock(mtx_warn);
    std::string path = resolve_path("warnings.json");
    std::ifstream file(path);
    json j;
    std::vector<UserWarning> res;
    if (file.is_open()) {
        try { file >> j; } catch (...) { return res; }
        std::string gid = std::to_string(guild_id);
        std::string uid = std::to_string(user_id);
        if (j.contains(gid) && j[gid].contains(uid) && j[gid][uid].is_array()) {
            for (const auto& w : j[gid][uid]) {
                UserWarning uw;
                uw.reason = w.value("reason", "");
                uw.timestamp = w.value("timestamp", 0LL);
                uw.executor = w.value("executor", "");
                res.push_back(uw);
            }
        }
    }
    return res;
}

void Database::add_warning(dpp::snowflake guild_id, dpp::snowflake user_id, const UserWarning& warn) {
    std::lock_guard<std::mutex> lock(mtx_warn);
    std::string path = resolve_path("warnings.json");
    json j;
    {
        std::ifstream file(path);
        if (file.is_open()) {
            try { file >> j; } catch (...) { j = json::object(); }
        }
    }
    std::string gid = std::to_string(guild_id);
    std::string uid = std::to_string(user_id);
    json entry = {
        {"reason", warn.reason},
        {"timestamp", warn.timestamp},
        {"executor", warn.executor}
    };
    if (!j.contains(gid)) j[gid] = json::object();
    if (!j[gid].contains(uid)) j[gid][uid] = json::array();
    j[gid][uid].push_back(entry);

    std::ofstream out(path);
    if (out.is_open()) out << j.dump(2);
}

void Database::clear_warnings(dpp::snowflake guild_id, dpp::snowflake user_id) {
    std::lock_guard<std::mutex> lock(mtx_warn);
    std::string path = resolve_path("warnings.json");
    json j;
    {
        std::ifstream file(path);
        if (file.is_open()) {
            try { file >> j; } catch (...) { return; }
        }
    }
    std::string gid = std::to_string(guild_id);
    std::string uid = std::to_string(user_id);
    if (j.contains(gid) && j[gid].contains(uid)) {
        j[gid].erase(uid);
        std::ofstream out(path);
        if (out.is_open()) out << j.dump(2);
    }
}

// ----------------- SETTINGS -----------------
bool Database::get_setting_bool(const std::string& key, bool default_val) {
    std::lock_guard<std::mutex> lock(mtx_settings);
    std::string path = resolve_path("settings.json");
    std::ifstream file(path);
    if (file.is_open()) {
        try {
            json j;
            file >> j;
            if (j.contains(key) && j[key].is_boolean()) {
                return j[key].get<bool>();
            }
        } catch (...) {}
    }
    return default_val;
}

void Database::set_setting_bool(const std::string& key, bool val) {
    std::lock_guard<std::mutex> lock(mtx_settings);
    std::string path = resolve_path("settings.json");
    json j;
    {
        std::ifstream file(path);
        if (file.is_open()) {
            try { file >> j; } catch (...) { j = json::object(); }
        }
    }
    j[key] = val;
    std::ofstream out(path);
    if (out.is_open()) out << j.dump(2);
}
