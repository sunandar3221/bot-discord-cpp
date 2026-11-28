#include "commands/moderation_commands.hpp"
#include "database.hpp"
#include "config.hpp"
#include <chrono>
#include <iostream>

static int64_t current_time_ms() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()
    ).count();
}

namespace ModerationCommands {

std::vector<dpp::slashcommand> get_definitions(dpp::snowflake bot_id) {
    std::vector<dpp::slashcommand> cmds;

    // /clear <jumlah>
    dpp::slashcommand clear_cmd("clear", "Menghapus pesan (1-100)", bot_id);
    dpp::command_option jumlah_opt(dpp::co_integer, "jumlah", "Jumlah pesan", true);
    jumlah_opt.set_min_value(int64_t(1));
    jumlah_opt.set_max_value(int64_t(100));
    clear_cmd.add_option(jumlah_opt);
    clear_cmd.set_default_permissions(dpp::p_manage_messages);
    cmds.push_back(clear_cmd);

    // /kick <target>
    dpp::slashcommand kick_cmd("kick", "Kick member dari server", bot_id);
    kick_cmd.add_option(dpp::command_option(dpp::co_user, "target", "Member yang akan dikick", true));
    kick_cmd.set_default_permissions(dpp::p_kick_members);
    cmds.push_back(kick_cmd);

    // /ban <target>
    dpp::slashcommand ban_cmd("ban", "Ban member dari server", bot_id);
    ban_cmd.add_option(dpp::command_option(dpp::co_user, "target", "Member yang akan diban", true));
    ban_cmd.set_default_permissions(dpp::p_ban_members);
    cmds.push_back(ban_cmd);

    // /jail <target> <durasi> <alasan>
    dpp::slashcommand jail_cmd("jail", "Penjarakan member nakal (Mod/Admin Only)", bot_id);
    jail_cmd.add_option(dpp::command_option(dpp::co_user, "target", "Terdakwa", true));
    jail_cmd.add_option(dpp::command_option(dpp::co_integer, "durasi", "Durasi dalam MENIT", true));
    jail_cmd.add_option(dpp::command_option(dpp::co_string, "alasan", "Kenapa dia dipenjara?", true));
    jail_cmd.set_default_permissions(dpp::p_manage_messages);
    cmds.push_back(jail_cmd);

    // /unjail <target>
    dpp::slashcommand unjail_cmd("unjail", "Bebasin member dari penjara secara paksa (Manual Release)", bot_id);
    unjail_cmd.add_option(dpp::command_option(dpp::co_user, "target", "Napi yang mau dibebasin", true));
    unjail_cmd.set_default_permissions(dpp::p_manage_messages);
    cmds.push_back(unjail_cmd);

    // /warn
    dpp::slashcommand warn_cmd("warn", "Sistem Peringatan (Warn) untuk member nakal", bot_id);
    warn_cmd.set_default_permissions(dpp::p_kick_members);

    dpp::command_option sub_tambah(dpp::co_sub_command, "tambah", "Beri peringatan ke member");
    sub_tambah.add_option(dpp::command_option(dpp::co_user, "target", "Siapa yang mau diwarn?", true));
    sub_tambah.add_option(dpp::command_option(dpp::co_string, "alasan", "Kenapa dia diwarn?", true));
    warn_cmd.add_option(sub_tambah);

    dpp::command_option sub_lihat(dpp::co_sub_command, "lihat", "Lihat history warn member");
    sub_lihat.add_option(dpp::command_option(dpp::co_user, "target", "Cek warn siapa?", true));
    warn_cmd.add_option(sub_lihat);

    dpp::command_option sub_hapus(dpp::co_sub_command, "hapus", "Hapus semua warn member (Reset)");
    sub_hapus.add_option(dpp::command_option(dpp::co_user, "target", "Siapa yang mau direset warn-nya?", true));
    warn_cmd.add_option(sub_hapus);

    cmds.push_back(warn_cmd);

    return cmds;
}

void handle_command(const dpp::slashcommand_t& event) {
    std::string name = event.command.get_command_name();
    dpp::cluster* bot = event.owner;

    if (name == "clear") {
        int64_t amount = std::get<int64_t>(event.get_parameter("jumlah"));
        if (amount < 1 || amount > 100) {
            event.reply(dpp::message("Jumlah harus antara 1 sampai 100!").set_flags(dpp::m_ephemeral));
            return;
        }

        event.thinking(true);

        dpp::snowflake channel_id = event.command.channel_id;
        bot->messages_get(channel_id, 0, 0, 0, amount, [event, bot, channel_id, amount](const dpp::confirmation_callback_t& cb) {
            if (cb.is_error()) {
                event.edit_original_response(dpp::message("❌ Gagal mengambil pesan: " + cb.get_error().message));
                return;
            }
            dpp::message_map msg_map = std::get<dpp::message_map>(cb.value);
            std::vector<dpp::snowflake> message_ids;
            for (const auto& pair : msg_map) {
                message_ids.push_back(pair.first);
            }

            if (message_ids.empty()) {
                event.edit_original_response(dpp::message("Tidak ada pesan untuk dihapus."));
                return;
            }

            if (message_ids.size() == 1) {
                bot->message_delete(message_ids[0], channel_id, [event](const dpp::confirmation_callback_t& del_cb) {
                    if (del_cb.is_error()) {
                        event.edit_original_response(dpp::message("❌ Gagal menghapus pesan: " + del_cb.get_error().message));
                    } else {
                        event.edit_original_response(dpp::message("🧹 Berhasil menghapus **1** pesan."));
                    }
                });
            } else {
                bot->message_delete_bulk(message_ids, channel_id, [event, message_ids](const dpp::confirmation_callback_t& del_cb) {
                    if (del_cb.is_error()) {
                        event.edit_original_response(dpp::message("❌ Gagal menghapus pesan (mungkin lebih tua dari 14 hari)."));
                    } else {
                        event.edit_original_response(dpp::message("🧹 Berhasil menghapus **" + std::to_string(message_ids.size()) + "** pesan."));
                    }
                });
            }
        });
    }
    else if (name == "kick") {
        dpp::snowflake target_id = std::get<dpp::snowflake>(event.get_parameter("target"));
        dpp::snowflake guild_id = event.command.guild_id;

        event.thinking(false);

        bot->guild_member_delete(guild_id, target_id, [event, target_id](const dpp::confirmation_callback_t& cb) {
            if (cb.is_error()) {
                event.edit_original_response(dpp::message("❌ Gagal kick user: " + cb.get_error().message));
            } else {
                event.edit_original_response(dpp::message("👋 <@" + std::to_string(target_id) + "> telah berhasil di-kick dari server."));
            }
        });
    }
    else if (name == "ban") {
        dpp::snowflake target_id = std::get<dpp::snowflake>(event.get_parameter("target"));
        dpp::snowflake guild_id = event.command.guild_id;

        event.thinking(false);

        bot->guild_ban_add(guild_id, target_id, 0, [event, target_id](const dpp::confirmation_callback_t& cb) {
            if (cb.is_error()) {
                event.edit_original_response(dpp::message("❌ Gagal ban user: " + cb.get_error().message));
            } else {
                event.edit_original_response(dpp::message("🔨 <@" + std::to_string(target_id) + "> telah berhasil di-ban dari server."));
            }
        });
    }
    else if (name == "jail") {
        dpp::snowflake target_id = std::get<dpp::snowflake>(event.get_parameter("target"));
        int64_t duration = std::get<int64_t>(event.get_parameter("durasi"));
        std::string reason = std::get<std::string>(event.get_parameter("alasan"));
        dpp::snowflake guild_id = event.command.guild_id;

        // Defer reply immediately so Discord interaction doesn't time out (> 3 seconds)
        event.thinking(false);

        if (duration <= 0) {
            event.edit_original_response(dpp::message("❌ Durasi penjara minimal **1 menit**!"));
            return;
        }

        if (Database::get().is_jailed(target_id)) {
            event.edit_original_response(dpp::message("❌ Member ini sudah di dalam penjara bro."));
            return;
        }

        if (target_id == event.command.usr.id) {
            event.edit_original_response(dpp::message("❌ Mau menjarain diri sendiri bro?"));
            return;
        }

        bot->guild_get_member(guild_id, target_id, [event, bot, guild_id, target_id, duration, reason](const dpp::confirmation_callback_t& cb) {
            if (cb.is_error()) {
                event.edit_original_response(dpp::message("❌ Member tidak ditemukan di server: " + cb.get_error().message));
                return;
            }

            dpp::guild_member member = std::get<dpp::guild_member>(cb.value);
            dpp::snowflake jail_role = Config::get().jail_role_id;
            dpp::snowflake log_channel_id = Config::get().log_channel_id;

            std::vector<dpp::snowflake> member_roles = member.get_roles();
            std::vector<dpp::snowflake> roles_to_save;
            for (auto r : member_roles) {
                if (r != guild_id && r != jail_role) {
                    roles_to_save.push_back(r);
                }
            }

            JailedUser jailed;
            jailed.user_id = target_id;
            jailed.release_time = current_time_ms() + (duration * 60 * 1000LL);
            jailed.reason = reason;
            jailed.executor_id = event.command.usr.id;
            jailed.saved_roles = roles_to_save;

            // Simpan status penjara ke database
            Database::get().set_jailed_user(target_id, jailed);

            // 1. Berikan role Jail langsung ke target user
            if (jail_role != 0) {
                bot->guild_member_add_role(guild_id, target_id, jail_role, [target_id, jail_role](const dpp::confirmation_callback_t& add_cb) {
                    if (add_cb.is_error()) {
                        std::cerr << "❌ [Jail] Gagal memberi role jail (" << jail_role << ") ke " << target_id << ": " << add_cb.get_error().message << std::endl;
                    } else {
                        std::cout << "✅ [Jail] Berhasil memberi role jail ke " << target_id << std::endl;
                    }
                });
            }

            // 2. Lepas semua role lama target
            for (auto r : roles_to_save) {
                bot->guild_member_delete_role(guild_id, target_id, r, [target_id, r](const dpp::confirmation_callback_t& del_cb) {
                    if (del_cb.is_error()) {
                        std::cerr << "⚠️ [Jail] Gagal melepas role " << r << " dari " << target_id << ": " << del_cb.get_error().message << std::endl;
                    }
                });
            }

            // 3. Kirim Log Embed ke Channel Log
            if (log_channel_id != 0) {
                dpp::user target_user;
                try {
                    target_user = event.command.get_resolved_user(target_id);
                } catch (...) {
                    dpp::user* u = dpp::find_user(target_id);
                    if (u) target_user = *u;
                }

                std::string avatar_url = target_user.get_avatar_url(512);
                if (avatar_url.empty()) avatar_url = target_user.get_default_avatar_url();
                if (avatar_url.empty()) {
                    avatar_url = "https://cdn.discordapp.com/embed/avatars/" + std::to_string((uint64_t(target_id) >> 22) % 6) + ".png";
                }

                dpp::embed log_embed = dpp::embed()
                    .set_color(dpp::colors::red)
                    .set_title("🚔 MEMBER DIPENJARA")
                    .set_thumbnail(avatar_url)
                    .add_field("Terdakwa", "<@" + std::to_string(target_id) + ">", true)
                    .add_field("Hakim", "<@" + std::to_string(jailed.executor_id) + ">", true)
                    .add_field("Durasi", std::to_string(duration) + " Menit", true)
                    .add_field("Alasan", reason, false)
                    .add_field("Keluar Pada", "<t:" + std::to_string(jailed.release_time / 1000) + ":F> (<t:" + std::to_string(jailed.release_time / 1000) + ":R>)", false);

                bot->message_create(dpp::message(log_channel_id, log_embed), [log_channel_id](const dpp::confirmation_callback_t& lcb) {
                    if (lcb.is_error()) {
                        std::cerr << "❌ [Jail] Gagal kirim log ke channel " << log_channel_id << ": " << lcb.get_error().message << std::endl;
                    } else {
                        std::cout << "✅ [Jail] Sukses kirim log penjara ke channel!" << std::endl;
                    }
                });
            }

            // 4. Balas interaksi slash command dengan sukses embed
            dpp::embed success_embed = dpp::embed()
                .set_color(dpp::colors::dark_red)
                .set_description("🔒 **SUKSES!** <@" + std::to_string(target_id) + "> dijebloskan ke penjara selama **" +
                    std::to_string(duration) + " menit**.\nBakal bebas otomatis pada: <t:" +
                    std::to_string(jailed.release_time / 1000) + ":F> (<t:" +
                    std::to_string(jailed.release_time / 1000) + ":R>).");

            event.edit_original_response(dpp::message().add_embed(success_embed));
        });
    }
    else if (name == "unjail") {
        dpp::snowflake target_id = std::get<dpp::snowflake>(event.get_parameter("target"));
        dpp::snowflake guild_id = event.command.guild_id;

        // Defer reply immediately so Discord interaction doesn't time out
        event.thinking(false);

        if (!Database::get().is_jailed(target_id)) {
            event.edit_original_response(dpp::message("❌ Orang ini gak ada di data penjara bro. Salah orang kali?"));
            return;
        }

        JailedUser jailed = Database::get().get_jailed_user(target_id);
        Database::get().remove_jailed_user(target_id);

        dpp::snowflake jail_role = Config::get().jail_role_id;
        dpp::snowflake log_channel_id = Config::get().log_channel_id;

        // 1. Cabut role jail
        if (jail_role != 0) {
            bot->guild_member_delete_role(guild_id, target_id, jail_role, [target_id, jail_role](const dpp::confirmation_callback_t& del_cb) {
                if (del_cb.is_error()) {
                    std::cerr << "⚠️ [Unjail] Gagal cabut role jail dari " << target_id << ": " << del_cb.get_error().message << std::endl;
                }
            });
        }

        // 2. Kembalikan semua role lama
        for (auto r : jailed.saved_roles) {
            if (r != jail_role && r != guild_id) {
                bot->guild_member_add_role(guild_id, target_id, r, [target_id, r](const dpp::confirmation_callback_t& add_cb) {
                    if (add_cb.is_error()) {
                        std::cerr << "⚠️ [Unjail] Gagal kembalikan role " << r << " ke " << target_id << ": " << add_cb.get_error().message << std::endl;
                    }
                });
            }
        }

        // 3. Kirim Log Embed ke Channel Log
        if (log_channel_id != 0) {
            dpp::user target_user;
            try {
                target_user = event.command.get_resolved_user(target_id);
            } catch (...) {
                dpp::user* u = dpp::find_user(target_id);
                if (u) target_user = *u;
            }

            std::string avatar_url = target_user.get_avatar_url(512);
            if (avatar_url.empty()) avatar_url = target_user.get_default_avatar_url();
            if (avatar_url.empty()) {
                avatar_url = "https://cdn.discordapp.com/embed/avatars/" + std::to_string((uint64_t(target_id) >> 22) % 6) + ".png";
            }

            dpp::embed unjail_log = dpp::embed()
                .set_color(dpp::colors::green)
                .set_title("🔓 MEMBER DIBEBASKAN (MANUAL)")
                .set_thumbnail(avatar_url)
                .add_field("Mantan Napi", "<@" + std::to_string(target_id) + ">", true)
                .add_field("Dibebaskan Oleh", "<@" + std::to_string(event.command.usr.id) + ">", true)
                .add_field("Waktu Bebas", "<t:" + std::to_string(current_time_ms() / 1000) + ":F>", false)
                .set_footer(dpp::embed_footer().set_text("Bebas jalur ordal nih bos senggol dong"));

            bot->message_create(dpp::message(log_channel_id, unjail_log), [log_channel_id](const dpp::confirmation_callback_t& lcb) {
                if (lcb.is_error()) {
                    std::cerr << "❌ [Unjail] Gagal kirim log ke channel " << log_channel_id << ": " << lcb.get_error().message << std::endl;
                }
            });
        }

        // 4. Balas interaksi
        dpp::embed success_embed = dpp::embed()
            .set_color(dpp::colors::green)
            .set_description("✅ **BERHASIL!** <@" + std::to_string(target_id) + "> udah dibebasin dari penjara.\nSemua role lama udah dibalikin.");

        event.edit_original_response(dpp::message().add_embed(success_embed));
    }
    else if (name == "warn") {
        dpp::command_interaction cmd = event.command.get_command_interaction();
        if (cmd.options.empty()) return;

        std::string sub = cmd.options[0].name;
        dpp::snowflake guild_id = event.command.guild_id;

        if (sub == "tambah") {
            dpp::snowflake target_id = cmd.options[0].get_value<dpp::snowflake>(0);
            std::string reason = "Tidak ada alasan";
            try {
                reason = cmd.options[0].get_value<std::string>(1);
            } catch (...) {}

            UserWarning w;
            w.reason = reason;
            w.timestamp = current_time_ms();
            w.executor = event.command.usr.format_username();

            Database::get().add_warning(guild_id, target_id, w);
            auto all_w = Database::get().get_warnings(guild_id, target_id);

            dpp::embed embed = dpp::embed()
                .set_color(dpp::colors::orange)
                .set_title("⚠️ PERINGATAN (WARN)")
                .set_description("<@" + std::to_string(target_id) + "> telah diberi peringatan!")
                .add_field("📜 Alasan", reason, false)
                .add_field("👮 Oleh", event.command.usr.format_username(), true)
                .add_field("🔢 Total Warning", std::to_string(all_w.size()), true);

            event.reply(dpp::message().add_embed(embed));
        }
        else if (sub == "lihat") {
            dpp::snowflake target_id = cmd.options[0].get_value<dpp::snowflake>(0);
            auto all_w = Database::get().get_warnings(guild_id, target_id);

            if (all_w.empty()) {
                event.reply(dpp::message("✅ Member <@" + std::to_string(target_id) + "> bersih dan tidak memiliki peringatan!"));
                return;
            }

            dpp::embed embed = dpp::embed()
                .set_color(dpp::colors::yellow)
                .set_title("📋 Daftar Warning: <@" + std::to_string(target_id) + ">")
                .set_description("Total: **" + std::to_string(all_w.size()) + "** peringatan.");

            for (size_t i = 0; i < all_w.size() && i < 10; ++i) {
                embed.add_field(
                    "#" + std::to_string(i + 1) + " | Oleh: " + all_w[i].executor,
                    all_w[i].reason + " (<t:" + std::to_string(all_w[i].timestamp / 1000) + ":R>)",
                    false
                );
            }

            event.reply(dpp::message().add_embed(embed));
        }
        else if (sub == "hapus") {
            dpp::snowflake target_id = cmd.options[0].get_value<dpp::snowflake>(0);
            Database::get().clear_warnings(guild_id, target_id);
            event.reply(dpp::message("🧹 Semua data peringatan untuk <@" + std::to_string(target_id) + "> telah dibersihkan."));
        }
    }
}

} // namespace ModerationCommands
