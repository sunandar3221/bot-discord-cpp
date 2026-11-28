#pragma once

#include <dpp/dpp.h>

namespace InteractionEvents {
    void handle_slashcommand(const dpp::slashcommand_t& event);
    void handle_button_click(const dpp::button_click_t& event);
    void handle_form_submit(const dpp::form_submit_t& event);
}
