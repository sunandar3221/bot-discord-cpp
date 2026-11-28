#pragma once

#include <dpp/dpp.h>
#include <dpp/nlohmann/json.hpp>
#include <mutex>
#include <string>
#include <vector>

using json = nlohmann::json;

struct UserEconomy {
    int64_t wallet{0};
    int64_t bank{0};
    int64_t last_daily{0};
    int64_t last_work{0};
    std::vector<std::string> inventory;
};

struct UserLevel {
    int64_t xp{0};
    int level{1};
    std::string username;
};

struct JailedUser {
    dpp::snowflake user_id{0};
    int64_t release_time{0};
    std::string reason;
    dpp::snowflake executor_id{0};
    std::vector<dpp::snowflake> saved_roles;
};

struct CountingData {
    int64_t current_number{0};
    std::string last_user_id;
    std::string last_message_id;
};

struct UserWarning {
    std::string reason;
    int64_t timestamp{0};
    std::string executor;
};

class Database {
public:
    static Database& get();

    void init(const std::string& base_path = ".");

    // Economy methods
    UserEconomy get_economy(dpp::snowflake user_id);
    void save_economy(dpp::snowflake user_id, const UserEconomy& data);
    std::vector<std::pair<dpp::snowflake, int64_t>> get_economy_leaderboard(size_t limit = 10);

    // Leveling methods
    UserLevel get_level(dpp::snowflake user_id, const std::string& username = "");
    bool add_xp(dpp::snowflake user_id, const std::string& username, int xp_gained, int& new_level);
    bool check_and_set_xp_cooldown(dpp::snowflake user_id, int cooldown_seconds = 60);

    // Jail methods
    bool is_jailed(dpp::snowflake user_id);
    JailedUser get_jailed_user(dpp::snowflake user_id);
    void set_jailed_user(dpp::snowflake user_id, const JailedUser& data);
    void remove_jailed_user(dpp::snowflake user_id);
    std::vector<JailedUser> get_all_expired_jailed_users();

    // Counting methods
    CountingData get_counting();
    void save_counting(const CountingData& data);

    // Warning methods
    std::vector<UserWarning> get_warnings(dpp::snowflake guild_id, dpp::snowflake user_id);
    void add_warning(dpp::snowflake guild_id, dpp::snowflake user_id, const UserWarning& warn);
    void clear_warnings(dpp::snowflake guild_id, dpp::snowflake user_id);

    // Persistent Settings (e.g. web verification toggle)
    bool get_setting_bool(const std::string& key, bool default_val = true);
    void set_setting_bool(const std::string& key, bool val);

private:
    Database() = default;
    std::string resolve_path(const std::string& filename);

    std::mutex mtx_eco;
    std::mutex mtx_level;
    std::mutex mtx_jail;
    std::mutex mtx_count;
    std::mutex mtx_warn;
    std::mutex mtx_cd;
    std::mutex mtx_settings;

    std::string base_dir{"."};
    std::unordered_map<dpp::snowflake, int64_t> xp_cooldowns;
};
