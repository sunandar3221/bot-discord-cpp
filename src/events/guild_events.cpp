#include "events/guild_events.hpp"
#include "database.hpp"
#include "config.hpp"
#include <chrono>
#include <iostream>

static int64_t current_time_ms() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()
    ).count();
}

namespace GuildEvents {

void handle_member_add(const dpp::guild_member_add_t& event) {
    dpp::snowflake user_id = event.added.user_id;
    dpp::snowflake guild_id = event.added.guild_id;

    // 1. Check if user is currently jailed (Anti-Bypass)
    if (Database::get().is_jailed(user_id)) {
        std::cout << "🚨 [Anti-Bypass] User " << user_id << " mencoba bypass penjara dengan cara rejoin!" << std::endl;
        
        dpp::snowflake jail_role = Config::get().jail_role_id;
        if (jail_role != 0) {
            event.owner->guild_member_add_role(guild_id, user_id, jail_role, [user_id](const dpp::confirmation_callback_t& cb) {
                if (cb.is_error()) {
                    std::cerr << "❌ [Anti-Bypass] Gagal memasang kembali role jail ke " << user_id << ": " << cb.get_error().message << std::endl;
                }
            });
        }

        dpp::snowflake log_channel_id = Config::get().log_channel_id;
        if (log_channel_id != 0) {
            std::string alert_text = "🚨 **ANTI-BYPASS TRIGGERED!**\n<@" + std::to_string(user_id) +
                                     "> mencoba kabur (rejoin), tapi langsung ketangkep lagi! Hukuman penjara berlanjut.";
            event.owner->message_create(dpp::message(log_channel_id, alert_text));
        }
        return;
    }

    // 2. Assign role to new member (Unverified jika verifikasi aktif, atau Member biasa jika verifikasi mati)
    bool verification_active = Config::get().is_web_verification_enabled() || Config::get().is_captcha_verification_enabled();
    dpp::snowflake role_to_give = 0;
    std::string role_desc;

    if (verification_active && Config::get().unverified_role_id != 0) {
        role_to_give = Config::get().unverified_role_id;
        role_desc = "unverified (menunggu verifikasi)";
    } else {
        role_to_give = Config::get().normal_role_id;
        role_desc = "member / warga";
    }

    if (role_to_give != 0) {
        event.owner->guild_member_add_role(guild_id, user_id, role_to_give, [user_id, role_desc, role_to_give](const dpp::confirmation_callback_t& cb) {
            if (cb.is_error()) {
                std::cerr << "❌ [Auto Role] Gagal memberikan role (" << role_to_give << ") ke " << user_id << ": " << cb.get_error().message << std::endl;
            } else {
                std::cout << "✅ [Auto Role] Berhasil memberikan role " << role_desc << " ke member baru: " << user_id << std::endl;
            }
        });
    }
}

void check_expired_jail_timer(dpp::cluster* bot) {
    auto expired = Database::get().get_all_expired_jailed_users();
    dpp::snowflake default_guild_id = Config::get().guild_id;
    dpp::snowflake jail_role = Config::get().jail_role_id;
    dpp::snowflake log_channel_id = Config::get().log_channel_id;

    for (const auto& jailed : expired) {
        dpp::snowflake user_id = jailed.user_id;
        std::cout << "[Jail Timer] Masa tahanan selesai untuk user: " << user_id << ". Memproses pelepasan..." << std::endl;

        // Hapus dari data penjara
        Database::get().remove_jailed_user(user_id);

        if (default_guild_id == 0) continue;

        // 1. Cabut role penjara
        if (jail_role != 0) {
            bot->guild_member_delete_role(default_guild_id, user_id, jail_role, [user_id](const dpp::confirmation_callback_t& del_cb) {
                if (del_cb.is_error()) {
                    std::cerr << "⚠️ [Jail Timer] Gagal cabut role jail dari " << user_id << ": " << del_cb.get_error().message << std::endl;
                }
            });
        }

        // 2. Kembalikan role lama
        for (auto r : jailed.saved_roles) {
            if (r != jail_role && r != default_guild_id) {
                bot->guild_member_add_role(default_guild_id, user_id, r, [user_id, r](const dpp::confirmation_callback_t& add_cb) {
                    if (add_cb.is_error()) {
                        std::cerr << "⚠️ [Jail Timer] Gagal restore role " << r << " untuk " << user_id << ": " << add_cb.get_error().message << std::endl;
                    }
                });
            }
        }

        // 3. Kirim log bebas otomatis ke log_channel_id dengan preview foto profil (thumbnail)
        if (log_channel_id != 0) {
            auto send_log_with_avatar = [bot, log_channel_id, user_id](const std::string& avatar_url) {
                dpp::embed embed = dpp::embed()
                    .set_color(dpp::colors::green)
                    .set_title("🕊️ MEMBER BEBAS")
                    .set_description("<@" + std::to_string(user_id) + "> telah menyelesaikan masa hukumannya.")
                    .add_field("Waktu Keluar", "<t:" + std::to_string(current_time_ms() / 1000) + ":F>", false)
                    .set_footer(dpp::embed_footer().set_text("Jangan nakal lagi ya!"));

                if (!avatar_url.empty()) {
                    embed.set_thumbnail(avatar_url);
                }

                bot->message_create(dpp::message(log_channel_id, embed), [log_channel_id](const dpp::confirmation_callback_t& cb) {
                    if (cb.is_error()) {
                        std::cerr << "❌ [Jail Timer] Gagal kirim log bebas ke channel " << log_channel_id << ": " << cb.get_error().message << std::endl;
                    } else {
                        std::cout << "✅ [Jail Timer] Sukses kirim log pembebasan otomatis ke channel!" << std::endl;
                    }
                });
            };

            dpp::user* cached_u = dpp::find_user(user_id);
            if (cached_u) {
                std::string av = cached_u->get_avatar_url(512);
                if (av.empty()) av = cached_u->get_default_avatar_url();
                if (av.empty()) {
                    av = "https://cdn.discordapp.com/embed/avatars/" + std::to_string((uint64_t(user_id) >> 22) % 6) + ".png";
                }
                send_log_with_avatar(av);
            } else {
                bot->user_get(user_id, [send_log_with_avatar, user_id](const dpp::confirmation_callback_t& ucb) {
                    std::string av;
                    if (!ucb.is_error()) {
                        try {
                            dpp::user_identified u = std::get<dpp::user_identified>(ucb.value);
                            av = u.get_avatar_url(512);
                            if (av.empty()) av = u.get_default_avatar_url();
                        } catch (...) {}
                    }
                    if (av.empty()) {
                        av = "https://cdn.discordapp.com/embed/avatars/" + std::to_string((uint64_t(user_id) >> 22) % 6) + ".png";
                    }
                    send_log_with_avatar(av);
                });
            }
        }
    }
}

} // namespace GuildEvents
