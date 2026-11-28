#pragma once

#include <string>
#include <unordered_map>
#include <atomic>
#include <dpp/snowflake.h>

class Config {
public:
    static Config& get();

    void load(const std::string& env_path = ".env");

    std::string token;
    std::string client_id;
    std::string client_secret;
    std::string redirect_uri{"http://localhost:3000/callback"};
    dpp::snowflake guild_id{0};
    dpp::snowflake normal_role_id{1247424846695235594ULL};
    dpp::snowflake verified_role_id{1247424846695235594ULL};
    dpp::snowflake unverified_role_id{1249295746935689246ULL};
    dpp::snowflake jail_role_id{1247432852396703754ULL};
    dpp::snowflake log_channel_id{1250738108647866411ULL};
    dpp::snowflake verification_log_channel_id{1574388340302684231ULL};
    dpp::snowflake english_channel_id{1359509550239055985ULL};
    dpp::snowflake counting_channel_id{1367014167688777728ULL};
    dpp::snowflake level_log_channel_id{1251080883889377310ULL};
    uint16_t port{3000};

    std::string recaptcha_site_key;
    std::string recaptcha_secret_key;

    // Toggle Verifikasi Web
    bool is_web_verification_enabled() const;
    void set_web_verification_enabled(bool enabled);

    // Toggle Verifikasi Captcha In-Discord
    bool is_captcha_verification_enabled() const;
    void set_captcha_verification_enabled(bool enabled);

    // Helper URL OAuth2
    std::string get_oauth2_url() const;

private:
    Config();
    std::unordered_map<std::string, std::string> env_vars;
    std::atomic<bool> web_verification_active{true};
    std::atomic<bool> captcha_verification_active{true};
};
