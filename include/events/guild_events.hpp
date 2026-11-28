#pragma once

#include <dpp/dpp.h>

namespace GuildEvents {
    void handle_member_add(const dpp::guild_member_add_t& event);
    void check_expired_jail_timer(dpp::cluster* bot);
}
