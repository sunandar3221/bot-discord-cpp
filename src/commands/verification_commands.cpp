#include "commands/verification_commands.hpp"
#include "web/oauth_server.hpp"
#include "config.hpp"
#include "database.hpp"
#include <random>
#include <algorithm>
#include <cctype>
#include <mutex>
#include <unordered_map>
#include <chrono>
#include <iostream>

static int64_t current_time_ms() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()
    ).count();
}

namespace VerificationCommands {

struct CaptchaSession {
    std::string code;
    int64_t expires_at;
};

static std::mutex mtx_captcha;
static std::unordered_map<dpp::snowflake, CaptchaSession> active_captchas;

static std::string generate_captcha_code(size_t len = 5) {
    // Karakter yang jelas dan tidak membingungkan (hindari 0, O, 1, I)
    static const char chars[] = "23456789ABCDEFGHJKLMNPQRSTUVWXYZ";
    static std::mt19937 rng(std::random_device{}());
    std::uniform_int_distribution<size_t> dist(0, sizeof(chars) - 2);
    std::string result;
    for (size_t i = 0; i < len; ++i) {
        result += chars[dist(rng)];
    }
    return result;
}

static std::string format_spaced_code(const std::string& code) {
    std::string spaced;
    for (size_t i = 0; i < code.size(); ++i) {
        spaced += code[i];
        if (i + 1 < code.size()) spaced += " ";
    }
    return spaced;
}

static bool check_verification_eligibility(dpp::snowflake user_id, const dpp::guild_member& member, std::string& error_message) {
    // 1. Cek Anti-Bypass Penjara (database & role jail)
    if (Database::get().is_jailed(user_id)) {
        error_message = "🚫 **Kamu sedang berada di dalam penjara!**\nKamu tidak diizinkan melakukan verifikasi selama masa tahanan berlangsung.";
        return false;
    }

    dpp::snowflake jail_role = Config::get().jail_role_id;
    dpp::snowflake unverified_role = Config::get().unverified_role_id;
    dpp::snowflake verified_role = Config::get().verified_role_id;
    if (verified_role == 0) verified_role = Config::get().normal_role_id;

    auto roles = member.get_roles();
    bool has_unverified = false;
    bool has_verified = false;
    bool has_jail = false;

    for (auto r : roles) {
        if (jail_role != 0 && r == jail_role) has_jail = true;
        if (unverified_role != 0 && r == unverified_role) has_unverified = true;
        if (verified_role != 0 && r == verified_role) has_verified = true;
    }

    if (has_jail) {
        error_message = "🚫 **Kamu sedang berada di dalam penjara!**\nKamu tidak diizinkan melakukan verifikasi selama masih memiliki role tahanan.";
        return false;
    }

    // 2. Syarat utama: Harus memiliki role Non-Verified!
    if (unverified_role != 0 && !has_unverified) {
        if (has_verified) {
            error_message = "✅ **Akun kamu sudah terverifikasi sebelumnya!**\nKamu sudah memiliki role Member dan tidak memiliki role Non-Verified.";
        } else {
            error_message = "❌ **Verifikasi ditolak!**\nKamu tidak memiliki role Non-Verified. Verifikasi hanya diizinkan untuk member yang memiliki role Non-Verified.";
        }
        return false;
    }

    return true;
}

static void apply_verification_roles(dpp::cluster* bot, dpp::snowflake guild_id, dpp::snowflake user_id) {
    if (Database::get().is_jailed(user_id)) {
        std::cerr << "🚫 [Verification] DITOLAK! User " << user_id << " berstatus napi di database penjara." << std::endl;
        return;
    }

    dpp::snowflake verified_role = Config::get().verified_role_id;
    if (verified_role == 0) verified_role = Config::get().normal_role_id;
    dpp::snowflake unverified_role = Config::get().unverified_role_id;

    if (verified_role != 0) {
        bot->guild_member_add_role(guild_id, user_id, verified_role, [user_id, verified_role](const dpp::confirmation_callback_t& cb) {
            if (cb.is_error()) {
                std::cerr << "❌ [Captcha] Gagal memberikan role verified (" << verified_role << ") ke " << user_id << ": " << cb.get_error().message << std::endl;
            } else {
                std::cout << "✅ [Captcha] Sukses memberikan role verified ke user: " << user_id << std::endl;
            }
        });
    }

    if (unverified_role != 0) {
        bot->guild_member_delete_role(guild_id, user_id, unverified_role, [user_id, unverified_role](const dpp::confirmation_callback_t& cb) {
            if (cb.is_error()) {
                std::cerr << "⚠️ [Captcha] Gagal mencabut role unverified (" << unverified_role << ") dari " << user_id << ": " << cb.get_error().message << std::endl;
            }
        });
    }
}

static void send_verification_log(dpp::cluster* bot, const dpp::user& usr, dpp::snowflake user_id, const std::string& method_name) {
    dpp::snowflake log_channel_id = Config::get().verification_log_channel_id;
    if (log_channel_id == 0) log_channel_id = Config::get().log_channel_id;
    if (log_channel_id == 0) return;

    std::string av = usr.get_avatar_url(512);
    if (av.empty()) av = usr.get_default_avatar_url();
    if (av.empty()) {
        av = "https://cdn.discordapp.com/embed/avatars/" + std::to_string((uint64_t(user_id) >> 22) % 6) + ".png";
    }

    dpp::embed log_embed = dpp::embed()
        .set_color(dpp::colors::green)
        .set_title("✅ MEMBER TERVERIFIKASI")
        .set_thumbnail(av)
        .add_field("Member", "<@" + std::to_string(user_id) + "> (" + usr.format_username() + ")", true)
        .add_field("Metode", method_name, true)
        .add_field("Waktu", "<t:" + std::to_string(current_time_ms() / 1000) + ":F>", false)
        .set_footer(dpp::embed_footer().set_text("Sistem Verifikasi Otomatis Bot C++"));

    bot->message_create(dpp::message(log_channel_id, log_embed), [log_channel_id](const dpp::confirmation_callback_t& cb) {
        if (cb.is_error()) {
            std::cerr << "❌ Gagal kirim log verifikasi ke channel " << log_channel_id << ": " << cb.get_error().message << std::endl;
        } else {
            std::cout << "✅ Log verifikasi berhasil terkirim ke channel log!" << std::endl;
        }
    });
}

std::vector<dpp::slashcommand> get_definitions(dpp::snowflake bot_id) {
    std::vector<dpp::slashcommand> cmds;

    // 1. /setup-verify [channel] [tipe]
    dpp::slashcommand setup_cmd("setup-verify", "Kirim panel verifikasi warga/member ke server", bot_id);
    setup_cmd.add_option(dpp::command_option(dpp::co_channel, "channel", "Channel tempat panel verifikasi dikirim", false));

    dpp::command_option opt_tipe(dpp::co_string, "tipe", "Pilihan tombol verifikasi yang ditampilkan", false);
    opt_tipe.add_choice(dpp::command_option_choice("⚙️ Otomatis (Sesuai Pengaturan Aktif)", std::string("otomatis")));
    opt_tipe.add_choice(dpp::command_option_choice("🧩 Khusus Captcha Discord (Tanpa Web)", std::string("captcha")));
    opt_tipe.add_choice(dpp::command_option_choice("🌐 Khusus Web OAuth2", std::string("web")));
    opt_tipe.add_choice(dpp::command_option_choice("✨ Keduanya (Captcha + Web)", std::string("keduanya")));
    setup_cmd.add_option(opt_tipe);

    setup_cmd.set_default_permissions(dpp::p_administrator);
    cmds.push_back(setup_cmd);

    // 2. /toggle-verify <metode> <status>
    dpp::slashcommand toggle_cmd("toggle-verify", "Aktifkan atau nonaktifkan sistem verifikasi web / captcha", bot_id);

    dpp::command_option opt_metode(dpp::co_string, "metode", "Pilih sistem verifikasi yang mau diatur", true);
    opt_metode.add_choice(dpp::command_option_choice("🌐 Verifikasi Web (OAuth2)", std::string("web")));
    opt_metode.add_choice(dpp::command_option_choice("🧩 Verifikasi Captcha Discord (In-App)", std::string("captcha")));
    toggle_cmd.add_option(opt_metode);

    dpp::command_option opt_status(dpp::co_string, "status", "Status yang diinginkan", true);
    opt_status.add_choice(dpp::command_option_choice("🟢 Aktif (ON)", std::string("on")));
    opt_status.add_choice(dpp::command_option_choice("🔴 Nonaktif (OFF)", std::string("off")));
    toggle_cmd.add_option(opt_status);

    toggle_cmd.set_default_permissions(dpp::p_administrator);
    cmds.push_back(toggle_cmd);

    // 3. /verify [kode]
    dpp::slashcommand verify_cmd("verify", "Verifikasi mandiri langsung di Discord dengan kode captcha", bot_id);
    verify_cmd.add_option(dpp::command_option(dpp::co_string, "kode", "Kode captcha 5 karakter (Opsional)", false));
    cmds.push_back(verify_cmd);

    return cmds;
}

void handle_command(const dpp::slashcommand_t& event) {
    std::string name = event.command.get_command_name();

    if (name == "setup-verify") {
        event.thinking(true);

        dpp::snowflake target_channel_id = event.command.channel_id;
        try {
            target_channel_id = std::get<dpp::snowflake>(event.get_parameter("channel"));
        } catch (...) {}

        std::string tipe = "otomatis";
        try {
            tipe = std::get<std::string>(event.get_parameter("tipe"));
        } catch (...) {}

        bool is_web = Config::get().is_web_verification_enabled();
        bool is_captcha = Config::get().is_captcha_verification_enabled();

        bool show_captcha = false;
        bool show_web = false;

        if (tipe == "captcha") {
            show_captcha = true;
        } else if (tipe == "web") {
            show_web = true;
        } else if (tipe == "keduanya") {
            show_captcha = true;
            show_web = true;
        } else {
            // Otomatis sesuai sistem yang aktif
            show_captcha = is_captcha;
            show_web = is_web;
            // Jika dua-duanya nonaktif, tampilkan captcha sebagai default
            if (!show_captcha && !show_web) show_captcha = true;
        }

        dpp::guild* g = dpp::find_guild(event.command.guild_id);
        std::string server_icon = g ? g->get_icon_url() : "";

        std::string desc = "Halo! Untuk menjaga keamanan dan kenyamanan komunitas server dari bot otomatis dan spammer, "
                           "setiap member baru diwajibkan untuk melakukan verifikasi terlebih dahulu.\n\n";

        if (show_captcha && show_web) {
            desc += "**Pilihan Metode Verifikasi:**\n"
                    "• **🧩 Verifikasi Captcha**: Cukup klik tombol captcha di bawah dan masukkan kode keamanan langsung di Discord tanpa membuka browser!\n"
                    "• **🌐 Verifikasi Web (OAuth2)**: Klik tautan untuk verifikasi cepat melalui portal otorisasi web resmi Discord.\n\n";
        } else if (show_captcha) {
            desc += "**Cara Verifikasi (Mudah & Cepat):**\n"
                    "1. Klik tombol **🧩 Verifikasi Captcha** di bawah ini.\n"
                    "2. Kode verifikasi keamanan 5 karakter akan muncul secara pribadi untuk Anda.\n"
                    "3. Klik **Ketik Kode** dan masukkan kode tersebut.\n"
                    "4. Role member akan diberikan otomatis tanpa perlu membuka browser luar!\n\n";
        } else {
            desc += "**Cara Verifikasi Web:**\n"
                    "1. Klik tombol **🌐 Verifikasi Web** di bawah ini.\n"
                    "2. Halaman resmi Discord akan terbuka untuk otorisasi akun.\n"
                    "3. Klik tombol **Authorize** dan role member akan langsung diberikan!\n\n";
        }
        desc += "*Privasi & Keamanan Terjamin: Sistem hanya memberikan role member terverifikasi.*";

        dpp::embed embed = dpp::embed()
            .set_color(dpp::colors::blurple)
            .set_title("🛡️ Portal Verifikasi Warga Server")
            .set_description(desc)
            .set_footer(dpp::embed_footer().set_text("Sistem Keamanan Server (C++ Edition)"));

        if (!server_icon.empty()) {
            embed.set_thumbnail(server_icon);
        }

        dpp::component action_row;
        if (show_captcha) {
            action_row.add_component(
                dpp::component()
                    .set_type(dpp::cot_button)
                    .set_style(dpp::cos_success)
                    .set_label("Verifikasi Captcha")
                    .set_id("btn_start_captcha")
                    .set_emoji("🧩")
            );
        }
        if (show_web) {
            std::string oauth2_url = Config::get().get_oauth2_url();
            action_row.add_component(
                dpp::component()
                    .set_type(dpp::cot_button)
                    .set_style(dpp::cos_link)
                    .set_label("Verifikasi Web")
                    .set_url(oauth2_url)
                    .set_emoji("🌐")
            );
        }

        dpp::message panel_msg(target_channel_id, embed);
        panel_msg.add_component(action_row);

        event.owner->message_create(panel_msg, [event, is_web, is_captcha](const dpp::confirmation_callback_t& cb) {
            if (cb.is_error()) {
                event.edit_original_response(dpp::message("❌ Gagal mengirim panel verifikasi: " + cb.get_error().message));
            } else {
                std::string status_info = "Status Sistem:\n"
                                          "• Verifikasi Captcha: " + std::string(is_captcha ? "🟢 AKTIF" : "🔴 NONAKTIF") + "\n"
                                          "• Verifikasi Web: " + std::string(is_web ? "🟢 AKTIF" : "🔴 NONAKTIF");

                event.edit_original_response(dpp::message("✅ **Panel verifikasi berhasil dikirim!**\n" + status_info));
            }
        });
    }
    else if (name == "toggle-verify") {
        std::string metode = std::get<std::string>(event.get_parameter("metode"));
        std::string status_choice = std::get<std::string>(event.get_parameter("status"));
        bool enable = (status_choice == "on");

        dpp::embed embed = dpp::embed();

        if (metode == "web") {
            Config::get().set_web_verification_enabled(enable);
            Database::get().set_setting_bool("web_verification_enabled", enable);

            if (enable) {
                WebServer::start(Config::get().port);
                embed.set_color(dpp::colors::green)
                    .set_title("🟢 Verifikasi Web Diaktifkan (ON)")
                    .set_description(
                        "Sistem verifikasi web OAuth2 sekarang telah **AKTIF**.\n\n"
                        "• Web Server HTTP telah dijalankan dan mendengarkan di port **" + std::to_string(Config::get().port) + "**.\n"
                        "• Member dapat memverifikasi diri melalui portal web browser."
                    );
            } else {
                WebServer::stop();
                embed.set_color(dpp::colors::red)
                    .set_title("🔴 Verifikasi Web Dinonaktifkan (OFF)")
                    .set_description(
                        "Sistem verifikasi web OAuth2 sekarang telah **NONAKTIF SEPENUHNYA**.\n\n"
                        "• Web Server HTTP telah dimatikan dan socket port **" + std::to_string(Config::get().port) + "** telah ditutup total.\n"
                        "• Bot tidak lagi membuka port web sama sekali."
                    );
            }
        } else if (metode == "captcha") {
            Config::get().set_captcha_verification_enabled(enable);
            Database::get().set_setting_bool("captcha_verification_enabled", enable);

            if (enable) {
                embed.set_color(dpp::colors::green)
                    .set_title("🟢 Verifikasi Captcha Discord Diaktifkan (ON)")
                    .set_description(
                        "Sistem verifikasi captcha in-Discord sekarang telah **AKTIF**.\n\n"
                        "• Member dapat memverifikasi diri secara mandiri langsung di Discord via tombol modal atau command `/verify`.\n"
                        "• Tidak membutuhkan browser luar."
                    );
            } else {
                embed.set_color(dpp::colors::red)
                    .set_title("🔴 Verifikasi Captcha Discord Dinonaktifkan (OFF)")
                    .set_description(
                        "Sistem verifikasi captcha in-Discord sekarang telah **NONAKTIF**.\n\n"
                        "• Tombol verifikasi captcha dan perintah `/verify` akan ditolak sementara sampai diaktifkan kembali."
                    );
            }
        }

        embed.set_footer(dpp::embed_footer().set_text("Pengaturan disimpan otomatis ke settings.json"));
        event.reply(dpp::message().add_embed(embed));
    }
    else if (name == "verify") {
        dpp::snowflake user_id = event.command.usr.id;
        dpp::snowflake guild_id = event.command.guild_id;

        if (!Config::get().is_captcha_verification_enabled()) {
            event.reply(dpp::message("⚠️ Sistem verifikasi captcha sedang dinonaktifkan oleh Administrator server.").set_flags(dpp::m_ephemeral));
            return;
        }

        std::string err_msg;
        if (!check_verification_eligibility(user_id, event.command.member, err_msg)) {
            event.reply(dpp::message(err_msg).set_flags(dpp::m_ephemeral));
            return;
        }

        std::string input_code;
        try {
            input_code = std::get<std::string>(event.get_parameter("kode"));
        } catch (...) {}

        if (input_code.empty()) {
            // Pengguna minta kode baru
            std::string code = generate_captcha_code(5);
            int64_t exp = current_time_ms() + (5 * 60 * 1000LL);

            {
                std::lock_guard<std::mutex> lock(mtx_captcha);
                active_captchas[user_id] = { code, exp };
            }

            dpp::embed embed = dpp::embed()
                .set_color(dpp::colors::blurple)
                .set_title("🧩 KODE VERIFIKASI CAPTCHA")
                .set_description(
                    "Halo <@" + std::to_string(user_id) + ">!\n"
                    "Ketik kode verifikasi berikut untuk memverifikasi akun Anda:\n\n"
                    "# ` " + format_spaced_code(code) + " `\n\n"
                    "⏱️ *Kode berlaku selama 5 menit.*\n"
                    "Klik tombol **📝 Ketik Kode** di bawah atau jalankan `/verify kode:" + code + "`!"
                )
                .set_footer(dpp::embed_footer().set_text("Verifikasi mandiri langsung tanpa browser"));

            dpp::component row;
            row.add_component(
                dpp::component()
                    .set_type(dpp::cot_button)
                    .set_style(dpp::cos_success)
                    .set_label("Ketik Kode")
                    .set_id("btn_open_captcha_modal")
                    .set_emoji("📝")
            );
            row.add_component(
                dpp::component()
                    .set_type(dpp::cot_button)
                    .set_style(dpp::cos_secondary)
                    .set_label("Ganti Kode Baru")
                    .set_id("btn_start_captcha")
                    .set_emoji("🔄")
            );

            dpp::message msg;
            msg.add_embed(embed);
            msg.add_component(row);
            msg.set_flags(dpp::m_ephemeral);
            event.reply(msg);
        } else {
            // Pengguna memasukkan kode via parameter
            std::string cleaned = input_code;
            cleaned.erase(cleaned.begin(), std::find_if(cleaned.begin(), cleaned.end(), [](unsigned char ch) { return !std::isspace(ch); }));
            cleaned.erase(std::find_if(cleaned.rbegin(), cleaned.rend(), [](unsigned char ch) { return !std::isspace(ch); }).base(), cleaned.end());
            std::transform(cleaned.begin(), cleaned.end(), cleaned.begin(), ::toupper);

            std::string expected;
            int64_t exp = 0;
            {
                std::lock_guard<std::mutex> lock(mtx_captcha);
                auto it = active_captchas.find(user_id);
                if (it != active_captchas.end()) {
                    expected = it->second.code;
                    exp = it->second.expires_at;
                }
            }

            if (expected.empty() || current_time_ms() > exp) {
                event.reply(dpp::message("❌ **Kode captcha kedaluwarsa atau belum diminta.**\nJalankan `/verify` tanpa kode atau klik tombol 'Verifikasi Captcha' untuk meminta kode baru.").set_flags(dpp::m_ephemeral));
                return;
            }

            if (cleaned != expected) {
                event.reply(dpp::message("❌ **Kode captcha salah!**\nKode yang kamu masukkan: `" + cleaned + "`. Silakan coba lagi atau minta kode baru via `/verify`.").set_flags(dpp::m_ephemeral));
                return;
            }

            // Sukses!
            {
                std::lock_guard<std::mutex> lock(mtx_captcha);
                active_captchas.erase(user_id);
            }

            apply_verification_roles(event.owner, guild_id, user_id);

            dpp::embed success_embed = dpp::embed()
                .set_color(dpp::colors::green)
                .set_title("🎉 VERIFIKASI BERHASIL!")
                .set_description("Selamat <@" + std::to_string(user_id) + ">! Kode captcha benar.\nRole member telah diberikan ke akun kamu.")
                .set_footer(dpp::embed_footer().set_text("Selamat bergabung di server!"));

            event.reply(dpp::message().add_embed(success_embed).set_flags(dpp::m_ephemeral));
            send_verification_log(event.owner, event.command.usr, user_id, "🧩 In-Discord Captcha (/verify)");
        }
    }
}

void handle_button(const dpp::button_click_t& event) {
    std::string id = event.custom_id;
    dpp::snowflake user_id = event.command.usr.id;

    if (id == "btn_start_captcha") {
        if (!Config::get().is_captcha_verification_enabled()) {
            event.reply(dpp::message("⚠️ Sistem verifikasi captcha sedang dinonaktifkan oleh Administrator server.").set_flags(dpp::m_ephemeral));
            return;
        }

        std::string err_msg;
        if (!check_verification_eligibility(user_id, event.command.member, err_msg)) {
            event.reply(dpp::message(err_msg).set_flags(dpp::m_ephemeral));
            return;
        }

        std::string code = generate_captcha_code(5);
        int64_t exp = current_time_ms() + (5 * 60 * 1000LL);

        {
            std::lock_guard<std::mutex> lock(mtx_captcha);
            active_captchas[user_id] = { code, exp };
        }

        dpp::embed embed = dpp::embed()
            .set_color(dpp::colors::blurple)
            .set_title("🧩 VERIFIKASI KEAMANAN (CAPTCHA)")
            .set_description(
                "Halo <@" + std::to_string(user_id) + ">!\n"
                "Untuk memastikan kamu bukan bot, silakan masukkan kode verifikasi berikut:\n\n"
                "# ` " + format_spaced_code(code) + " `\n\n"
                "⏱️ *Kode berlaku selama 5 menit.*\n"
                "Klik tombol **📝 Ketik Kode** di bawah untuk memasukkan kode Anda ke formulir Discord!"
            )
            .set_footer(dpp::embed_footer().set_text("Verifikasi mandiri langsung tanpa browser"));

        dpp::component row;
        row.add_component(
            dpp::component()
                .set_type(dpp::cot_button)
                .set_style(dpp::cos_success)
                .set_label("Ketik Kode")
                .set_id("btn_open_captcha_modal")
                .set_emoji("📝")
        );
        row.add_component(
            dpp::component()
                .set_type(dpp::cot_button)
                .set_style(dpp::cos_secondary)
                .set_label("Ganti Kode Baru")
                .set_id("btn_start_captcha")
                .set_emoji("🔄")
        );

        dpp::message msg;
        msg.add_embed(embed);
        msg.add_component(row);
        msg.set_flags(dpp::m_ephemeral);

        event.reply(msg);
    }
    else if (id == "btn_open_captcha_modal") {
        if (!Config::get().is_captcha_verification_enabled()) {
            event.reply(dpp::message("⚠️ Sistem verifikasi captcha sedang dinonaktifkan.").set_flags(dpp::m_ephemeral));
            return;
        }

        std::string err_msg;
        if (!check_verification_eligibility(user_id, event.command.member, err_msg)) {
            event.reply(dpp::message(err_msg).set_flags(dpp::m_ephemeral));
            return;
        }

        dpp::interaction_modal_response modal("modal_captcha_submit", "Verifikasi Kode Captcha");

        dpp::component text_input;
        text_input.set_type(dpp::cot_text);
        text_input.set_label("Ketik 5 Karakter Kode Captcha");
        text_input.set_id("captcha_input_value");
        text_input.set_text_style(dpp::text_short);
        text_input.set_min_length(5);
        text_input.set_max_length(5);
        text_input.set_placeholder("Contoh: 7K9B2");
        text_input.set_required(true);

        modal.add_component(text_input);
        event.dialog(modal);
    }
}

void handle_modal_submit(const dpp::form_submit_t& event) {
    if (event.custom_id != "modal_captcha_submit") return;

    dpp::snowflake user_id = event.command.usr.id;
    dpp::snowflake guild_id = event.command.guild_id;

    std::string err_msg;
    if (!check_verification_eligibility(user_id, event.command.member, err_msg)) {
        event.reply(dpp::message(err_msg).set_flags(dpp::m_ephemeral));
        return;
    }

    std::string user_input;
    for (const auto& row : event.components) {
        if (row.custom_id == "captcha_input_value") {
            if (std::holds_alternative<std::string>(row.value)) {
                user_input = std::get<std::string>(row.value);
                break;
            }
        }
        for (const auto& sub : row.components) {
            if (sub.custom_id == "captcha_input_value") {
                if (std::holds_alternative<std::string>(sub.value)) {
                    user_input = std::get<std::string>(sub.value);
                    break;
                }
            }
        }
    }

    // Trim & Uppercase
    user_input.erase(user_input.begin(), std::find_if(user_input.begin(), user_input.end(), [](unsigned char ch) { return !std::isspace(ch); }));
    user_input.erase(std::find_if(user_input.rbegin(), user_input.rend(), [](unsigned char ch) { return !std::isspace(ch); }).base(), user_input.end());
    std::transform(user_input.begin(), user_input.end(), user_input.begin(), ::toupper);

    std::string expected_code;
    int64_t expires_at = 0;
    {
        std::lock_guard<std::mutex> lock(mtx_captcha);
        auto it = active_captchas.find(user_id);
        if (it != active_captchas.end()) {
            expected_code = it->second.code;
            expires_at = it->second.expires_at;
        }
    }

    if (expected_code.empty() || current_time_ms() > expires_at) {
        event.reply(dpp::message("❌ **Kode captcha sudah kedaluwarsa atau belum diminta.**\nSilakan klik tombol 'Verifikasi Captcha' lagi untuk mendapatkan kode baru.").set_flags(dpp::m_ephemeral));
        return;
    }

    if (user_input != expected_code) {
        event.reply(dpp::message("❌ **Kode captcha salah!**\nKode yang kamu masukkan: `" + user_input + "`.\nSilakan klik tombol 'Verifikasi Captcha' lagi untuk mengulang.").set_flags(dpp::m_ephemeral));
        return;
    }

    // Sukses! Hapus sesi captcha
    {
        std::lock_guard<std::mutex> lock(mtx_captcha);
        active_captchas.erase(user_id);
    }

    apply_verification_roles(event.owner, guild_id, user_id);

    dpp::embed success_embed = dpp::embed()
        .set_color(dpp::colors::green)
        .set_title("🎉 VERIFIKASI BERHASIL!")
        .set_description("Selamat <@" + std::to_string(user_id) + ">! Kode captcha kamu benar.\nRole member telah berhasil diberikan ke akun kamu.")
        .set_footer(dpp::embed_footer().set_text("Selamat bergabung di server!"));

    event.reply(dpp::message().add_embed(success_embed).set_flags(dpp::m_ephemeral));
    send_verification_log(event.owner, event.command.usr, user_id, "🧩 In-Discord Captcha (Modal)");
}

} // namespace VerificationCommands
