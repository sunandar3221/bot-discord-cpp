#pragma once

#include <dpp/dpp.h>
#include <vector>

namespace VerificationCommands {
    std::vector<dpp::slashcommand> get_definitions(dpp::snowflake bot_id);
    void handle_command(const dpp::slashcommand_t& event);
    void handle_button(const dpp::button_click_t& event);
    void handle_modal_submit(const dpp::form_submit_t& event);
}
