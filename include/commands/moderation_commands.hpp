#pragma once

#include <dpp/dpp.h>
#include <vector>

namespace ModerationCommands {
    std::vector<dpp::slashcommand> get_definitions(dpp::snowflake bot_id);
    void handle_command(const dpp::slashcommand_t& event);
}
