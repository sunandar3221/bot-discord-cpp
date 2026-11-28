#include "config.hpp"
#include <fstream>
#include <sstream>
#include <iostream>
#include <algorithm>
#include <cstdlib>
#include <vector>
#include <iomanip>

static std::string trim(const std::string& str) {
    size_t first = str.find_first_not_of(" \t\r\n\"'");
    if (first == std::string::npos) return "";
    size_t last = str.find_last_not_of(" \t\r\n\"'");
    return str.substr(first, (last - first + 1));
}

static std::string url_encode(const std::string& value) {
    std::ostringstream escaped;
    escaped.fill('0');
    escaped << std::hex;
    for (char c : value) {
        if (isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_' || c == '.' || c == '~') {
            escaped << c;
        } else {
            escaped << '%' << std::uppercase << std::setw(2) << int(static_cast<unsigned char>(c));
        }
    }
    return escaped.str();
}

Config::Config() : web_verification_active(true), captcha_verification_active(true) {}

Config& Config::get() {
    static Config instance;
    return instance;
}

void Config::load(const std::string& env_path) {
    std::vector<std::string> paths_to_try = { env_path, "../" + env_path, ".env", "../.env" };

    for (const auto& path : paths_to_try) {
        std::ifstream file(path);
        if (file.is_open()) {
            std::string line;
            while (std::getline(file, line)) {
                if (line.empty() || line[0] == '#') continue;
                size_t eq = line.find('=');
                if (eq != std::string::npos) {
                    std::string key = trim(line.substr(0, eq));
                    std::string val = trim(line.substr(eq + 1));
                    if (!key.empty()) {
                        env_vars[key] = val;
                    }
                }
            }
            std::cout << "[Config] Loaded configuration from " << path << std::endl;
            break;
        }
    }

    auto get_val = [this](const std::string& key, const std::string& def) -> std::string {
        if (const char* env_p = std::getenv(key.c_str())) {
            return std::string(env_p);
        }
        auto it = env_vars.find(key);
        if (it != env_vars.end() && !it->second.empty()) {
            return it->second;
        }
        return def;
    };

    token = get_val("TOKEN", get_val("DISCORD_TOKEN", ""));
    client_id = get_val("CLIENT_ID", "1247419562601873521");
    if (client_id == "CLIENT_ID_KAMU" || client_id.empty()) client_id = "1247419562601873521";

    client_secret = get_val("CLIENT_SECRET", "CLIENT_SECRET_KAMU");
    redirect_uri = get_val("REDIRECT_URI", "https://wellkops.dpdns.org/callback");
    if (redirect_uri == "DOMAIN_WEBSITE" || redirect_uri.empty()) redirect_uri = "https://wellkops.dpdns.org/callback";

    std::string gid = get_val("GUILD_ID", "1234449485929648189");
    if (gid != "GUILD_ID_KALIAN" && !gid.empty()) {
        try { guild_id = std::stoull(gid); } catch (...) { guild_id = 1234449485929648189ULL; }
    } else {
        guild_id = 1234449485929648189ULL;
    }

    std::string n_role = get_val("NORMAL_ROLE_ID", "1247424846695235594");
    if (n_role == "ROLE_ID" || n_role.empty()) {
        normal_role_id = 1247424846695235594ULL;
    } else {
        try { normal_role_id = std::stoull(n_role); } catch (...) { normal_role_id = 1247424846695235594ULL; }
    }

    std::string v_role = get_val("VERIFIED_ROLE_ID", "1247424846695235594");
    if (v_role == "ROLE_ID_VERIFIED" || v_role == "ROLE_ID" || v_role.empty()) {
        verified_role_id = 1247424846695235594ULL;
    } else {
        try { verified_role_id = std::stoull(v_role); } catch (...) { verified_role_id = 1247424846695235594ULL; }
    }

    std::string uv_role = get_val("UNVERIFIED_ROLE_ID", "1249295746935689246");
    if (uv_role == "ROLE_ID_UNVERIFIED" || uv_role == "ROLE_ID" || uv_role.empty()) {
        unverified_role_id = 1249295746935689246ULL;
    } else {
        try { unverified_role_id = std::stoull(uv_role); } catch (...) { unverified_role_id = 1249295746935689246ULL; }
    }

    std::string j_role = get_val("JAIL_ROLE_ID", "1247432852396703754");
    try { jail_role_id = std::stoull(j_role); } catch (...) {}

    std::string l_chan = get_val("LOG_CHANNEL_ID", "1250738108647866411");
    try { log_channel_id = std::stoull(l_chan); } catch (...) {}

    std::string vl_chan = get_val("VERIFICATION_LOG_CHANNEL_ID", "1574388340302684231");
    if (vl_chan == "CHANNEL_ID" || vl_chan.empty()) {
        verification_log_channel_id = 1574388340302684231ULL;
    } else {
        try { verification_log_channel_id = std::stoull(vl_chan); } catch (...) { verification_log_channel_id = 1574388340302684231ULL; }
    }

    std::string en_chan = get_val("ENGLISH_CHANNEL_ID", "1359509550239055985");
    try { english_channel_id = std::stoull(en_chan); } catch (...) {}

    std::string c_chan = get_val("COUNTING_CHANNEL_ID", "1367014167688777728");
    try { counting_channel_id = std::stoull(c_chan); } catch (...) {}

    std::string lvl_chan = get_val("LEVEL_LOG_CHANNEL_ID", "1251080883889377310");
    try { level_log_channel_id = std::stoull(lvl_chan); } catch (...) {}

    std::string p_str = get_val("PORT", "3000");
    try { port = static_cast<uint16_t>(std::stoi(p_str)); } catch (...) {}

    recaptcha_site_key = get_val("RECAPTCHA_SITE_KEY", "");
    recaptcha_secret_key = get_val("RECAPTCHA_SECRET_KEY", "");

    // Toggle Verifikasi Web dari .env (default: true)
    std::string enable_verif = get_val("ENABLE_WEB_VERIFICATION", "true");
    std::transform(enable_verif.begin(), enable_verif.end(), enable_verif.begin(), ::tolower);
    if (enable_verif == "false" || enable_verif == "0" || enable_verif == "off" || enable_verif == "no") {
        web_verification_active = false;
    } else {
        web_verification_active = true;
    }

    // Toggle Verifikasi Captcha dari .env (default: true)
    std::string enable_captcha = get_val("ENABLE_CAPTCHA_VERIFICATION", "true");
    std::transform(enable_captcha.begin(), enable_captcha.end(), enable_captcha.begin(), ::tolower);
    if (enable_captcha == "false" || enable_captcha == "0" || enable_captcha == "off" || enable_captcha == "no") {
        captcha_verification_active = false;
    } else {
        captcha_verification_active = true;
    }

    std::cout << "[Config] Verifikasi Web Status: " << (web_verification_active ? "🟢 AKTIF" : "🔴 NONAKTIF") << std::endl;
    std::cout << "[Config] Verifikasi Captcha Status: " << (captcha_verification_active ? "🟢 AKTIF" : "🔴 NONAKTIF") << std::endl;
}

bool Config::is_web_verification_enabled() const {
    return web_verification_active.load();
}

void Config::set_web_verification_enabled(bool enabled) {
    web_verification_active.store(enabled);
}

bool Config::is_captcha_verification_enabled() const {
    return captcha_verification_active.load();
}

void Config::set_captcha_verification_enabled(bool enabled) {
    captcha_verification_active.store(enabled);
}

std::string Config::get_oauth2_url() const {
    if (client_id.empty() || client_id == "CLIENT_ID_KAMU") {
        return "https://discord.com";
    }
    return "https://discord.com/oauth2/authorize?client_id=" + client_id +
           "&response_type=code&redirect_uri=" + url_encode(redirect_uri) +
           "&scope=identify+guilds";
}
