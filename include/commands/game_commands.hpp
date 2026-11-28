#pragma once

#include <dpp/dpp.h>
#include <vector>

namespace GameCommands {
    std::vector<dpp::slashcommand> get_definitions(dpp::snowflake bot_id);
    void handle_command(const dpp::slashcommand_t& event);
    void handle_button(const dpp::button_click_t& event);
}
