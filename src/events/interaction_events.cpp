#include "events/interaction_events.hpp"
#include "commands/utility_commands.hpp"
#include "commands/moderation_commands.hpp"
#include "commands/economy_commands.hpp"
#include "commands/game_commands.hpp"
#include "commands/verification_commands.hpp"
#include <random>
#include <vector>
#include <iostream>

namespace InteractionEvents {

void handle_slashcommand(const dpp::slashcommand_t& event) {
    std::string name = event.command.get_command_name();

    try {
        if (name == "ping" || name == "say" || name == "avatar" || name == "bot" ||
            name == "serverinfo" || name == "userinfo" || name == "coinflip" ||
            name == "dadu" || name == "help") {
            UtilityCommands::handle_command(event);
        }
        else if (name == "clear" || name == "kick" || name == "ban" ||
                 name == "jail" || name == "unjail" || name == "warn") {
            ModerationCommands::handle_command(event);
        }
        else if (name == "eco" || name == "judi" || name == "shop") {
            EconomyCommands::handle_command(event);
        }
        else if (name == "suit" || name == "tebakangka" || name == "tebak_angka" ||
                 name == "mathquiz" || name == "math_quiz" || name == "slots" ||
                 name == "slotmachine" || name == "minesweeper" || name == "tod" ||
                 name == "tictactoe" || name == "roulette" || name == "russian" ||
                 name == "8ball") {
            GameCommands::handle_command(event);
        }
        else if (name == "setup-verify" || name == "toggle-verify" || name == "verify") {
            VerificationCommands::handle_command(event);
        }
        else {
            event.reply(dpp::message("⚠️ Perintah tidak dikenali.").set_flags(dpp::m_ephemeral));
        }
    } catch (const std::exception& ex) {
        std::cerr << "[Error] Exception while executing command " << name << ": " << ex.what() << std::endl;
        try {
            event.edit_original_response(dpp::message("❌ Terjadi kesalahan saat memproses perintah!"));
        } catch (...) {
            try {
                event.reply(dpp::message("❌ Terjadi kesalahan saat memproses perintah!").set_flags(dpp::m_ephemeral));
            } catch (...) {}
        }
    }
}

void handle_button_click(const dpp::button_click_t& event) {
    std::string custom_id = event.custom_id;

    if (custom_id == "btn_start_captcha" || custom_id == "btn_open_captcha_modal") {
        VerificationCommands::handle_button(event);
        return;
    }

    GameCommands::handle_button(event);
}

void handle_form_submit(const dpp::form_submit_t& event) {
    try {
        VerificationCommands::handle_modal_submit(event);
    } catch (const std::exception& ex) {
        std::cerr << "[Error] Exception while handling form submit: " << ex.what() << std::endl;
        try {
            event.reply(dpp::message("❌ Terjadi kesalahan saat memproses formulir!").set_flags(dpp::m_ephemeral));
        } catch (...) {}
    }
}

} // namespace InteractionEvents
