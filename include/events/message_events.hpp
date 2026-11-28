#pragma once

#include <dpp/dpp.h>

namespace MessageEvents {
    void handle_message(const dpp::message_create_t& event);
}
