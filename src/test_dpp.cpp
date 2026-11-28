#include <dpp/dpp.h>
#include <iostream>
#include "config.hpp"

int main() {
    Config::get().load("../.env");
    dpp::cluster bot(Config::get().token);
    bot.on_ready([&bot](const dpp::ready_t&) {
        dpp::snowflake gid = Config::get().guild_id;
        dpp::snowflake uid = 1379790728309244016ULL;
        bot.guild_get_member(gid, uid, [&bot, gid, uid](const dpp::confirmation_callback_t& cb) {
            if (cb.is_error()) {
                std::cout << "guild_get_member error: " << cb.get_error().message << std::endl;
                exit(1);
            }
            dpp::guild_member m = std::get<dpp::guild_member>(cb.value);
            std::cout << "Member guild_id: " << m.guild_id << std::endl;
            std::cout << "Member user_id: " << m.user_id << std::endl;
            std::cout << "Member roles count: " << m.get_roles().size() << std::endl;
            for (auto r : m.get_roles()) std::cout << " - Role: " << r << std::endl;
            std::cout << "member build_json before set_roles: " << m.build_json() << std::endl;
            m.set_roles({ Config::get().jail_role_id });
            std::cout << "member build_json after set_roles: " << m.build_json() << std::endl;
            exit(0);
        });
    });
    bot.start(dpp::st_wait);
    return 0;
}
