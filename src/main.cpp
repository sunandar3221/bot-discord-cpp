#include <dpp/dpp.h>
#include <iostream>
#include <vector>
#include <csignal>

#include "config.hpp"
#include "database.hpp"
#include "commands/utility_commands.hpp"
#include "commands/moderation_commands.hpp"
#include "commands/economy_commands.hpp"
#include "commands/game_commands.hpp"
#include "commands/verification_commands.hpp"
#include "events/message_events.hpp"
#include "events/guild_events.hpp"
#include "events/interaction_events.hpp"
#include "web/oauth_server.hpp"

int main() {
    std::signal(SIGPIPE, SIG_IGN);
    std::cout << "==========================================" << std::endl;
    std::cout << "🚀 Inisialisasi Bot Server Discord (C++)   " << std::endl;
    std::cout << "==========================================" << std::endl;

    // 1. Load Konfigurasi dari .env & Database
    Config::get().load(".env");
    Database::get().init(".");

    // Cek apakah ada override toggle verifikasi dari settings.json
    bool persisted_verif = Database::get().get_setting_bool("web_verification_enabled", Config::get().is_web_verification_enabled());
    Config::get().set_web_verification_enabled(persisted_verif);
    std::cout << "[Main] Verifikasi Web Status Akhir: " << (persisted_verif ? "🟢 AKTIF" : "🔴 NONAKTIF") << std::endl;

    bool persisted_captcha = Database::get().get_setting_bool("captcha_verification_enabled", Config::get().is_captcha_verification_enabled());
    Config::get().set_captcha_verification_enabled(persisted_captcha);
    std::cout << "[Main] Verifikasi Captcha Status Akhir: " << (persisted_captcha ? "🟢 AKTIF" : "🔴 NONAKTIF") << std::endl;

    std::string token = Config::get().token;
    if (token.empty() || token == "TOKEN_BOT_KAMU") {
        std::cerr << "⚠️ [PERINGATAN] TOKEN di .env belum diatur atau masih placeholder!" << std::endl;
        std::cerr << "👉 Buka file .env dan masukkan token bot Discord Anda pada baris TOKEN=..." << std::endl;
        std::cout << "Program bot siap dikompilasi dan dijalankan kapan saja setelah token diisi." << std::endl;
        return 0;
    }

    // 2. Tentukan Gateway Intents (Lengkap)
    uint32_t intents = dpp::i_default_intents |
                       dpp::i_guild_members |
                       dpp::i_message_content |
                       dpp::i_guild_messages |
                       dpp::i_direct_messages |
                       dpp::i_guild_message_reactions |
                       dpp::i_guild_invites |
                       dpp::i_guild_voice_states;

    dpp::cluster bot(token, intents);

    // 3. Logger bawaan DPP
    bot.on_log(dpp::utility::cout_logger());

    // 4. Event: on_ready
    bot.on_ready([&bot](const dpp::ready_t& event) {
        std::cout << "==========================================" << std::endl;
        std::cout << "✅ Bot ONLINE sebagai: " << bot.me.format_username() << std::endl;
        std::cout << "⚡ Library: D++ (DPP) " << dpp::utility::version() << std::endl;
        std::cout << "==========================================" << std::endl;

        // Kumpulkan semua Slash Command
        std::vector<dpp::slashcommand> all_commands;
        auto util_cmds = UtilityCommands::get_definitions(bot.me.id);
        auto mod_cmds = ModerationCommands::get_definitions(bot.me.id);
        auto eco_cmds = EconomyCommands::get_definitions(bot.me.id);
        auto game_cmds = GameCommands::get_definitions(bot.me.id);
        auto verif_cmds = VerificationCommands::get_definitions(bot.me.id);

        all_commands.insert(all_commands.end(), util_cmds.begin(), util_cmds.end());
        all_commands.insert(all_commands.end(), mod_cmds.begin(), mod_cmds.end());
        all_commands.insert(all_commands.end(), eco_cmds.begin(), eco_cmds.end());
        all_commands.insert(all_commands.end(), game_cmds.begin(), game_cmds.end());
        all_commands.insert(all_commands.end(), verif_cmds.begin(), verif_cmds.end());

        std::cout << "⏳ Mendaftarkan " << all_commands.size() << " slash commands ke Discord..." << std::endl;

        if (Config::get().guild_id != 0) {
            // Guild-specific registration (Instant refresh)
            bot.guild_bulk_command_create(all_commands, Config::get().guild_id, [](const dpp::confirmation_callback_t& cb) {
                if (cb.is_error()) {
                    std::cerr << "❌ Gagal deploy command ke guild: " << cb.get_error().message << std::endl;
                } else {
                    std::cout << "✅ Sukses mendaftarkan slash command ke Guild ID!" << std::endl;
                }
            });
        } else {
            // Global registration
            bot.global_bulk_command_create(all_commands, [](const dpp::confirmation_callback_t& cb) {
                if (cb.is_error()) {
                    std::cerr << "❌ Gagal deploy global command: " << cb.get_error().message << std::endl;
                } else {
                    std::cout << "✅ Sukses mendaftarkan slash command global!" << std::endl;
                }
            });
        }

        // Ticker Timer Unjail otomatis setiap 15 detik
        bot.start_timer([&bot](dpp::timer t) {
            GuildEvents::check_expired_jail_timer(&bot);
        }, 15);
    });

    // 5. Event: on_slashcommand
    bot.on_slashcommand([](const dpp::slashcommand_t& event) {
        InteractionEvents::handle_slashcommand(event);
    });

    // 6. Event: on_button_click
    bot.on_button_click([](const dpp::button_click_t& event) {
        InteractionEvents::handle_button_click(event);
    });

    // 7. Event: on_form_submit (Modal submission)
    bot.on_form_submit([](const dpp::form_submit_t& event) {
        InteractionEvents::handle_form_submit(event);
    });

    // 8. Event: on_message_create
    bot.on_message_create([](const dpp::message_create_t& event) {
        MessageEvents::handle_message(event);
    });

    // 9. Event: on_guild_member_add
    bot.on_guild_member_add([](const dpp::guild_member_add_t& event) {
        GuildEvents::handle_member_add(event);
    });

    // 10. Jalankan Web OAuth2 Server (Hanya jika web verification aktif)
    if (Config::get().is_web_verification_enabled()) {
        WebServer::start(Config::get().port);
    } else {
        std::cout << "[🌐 Web] Verifikasi Web NONAKTIF. Port " << Config::get().port << " tidak dibuka." << std::endl;
    }

    // 11. Start Gateway Cluster (Blocking wait)
    std::cout << "🚀 Menghubungkan bot ke Discord Gateway..." << std::endl;
    bot.start(dpp::st_wait);

    WebServer::stop();
    return 0;
}
