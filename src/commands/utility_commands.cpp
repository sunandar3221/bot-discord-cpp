#include "commands/utility_commands.hpp"
#include <random>
#include <sstream>
#include <chrono>
#include <iomanip>

namespace UtilityCommands {

std::vector<dpp::slashcommand> get_definitions(dpp::snowflake bot_id) {
    std::vector<dpp::slashcommand> cmds;

    // /ping
    cmds.push_back(dpp::slashcommand("ping", "Cek respon bot (ms)", bot_id));

    // /say <teks>
    dpp::slashcommand say_cmd("say", "Bot akan mengulangi pesanmu", bot_id);
    say_cmd.add_option(dpp::command_option(dpp::co_string, "teks", "Pesan yang akan dikirim bot", true));
    cmds.push_back(say_cmd);

    // /avatar [target]
    dpp::slashcommand avatar_cmd("avatar", "Mengambil foto profil user", bot_id);
    avatar_cmd.add_option(dpp::command_option(dpp::co_user, "target", "User target", false));
    cmds.push_back(avatar_cmd);

    // /bot
    cmds.push_back(dpp::slashcommand("bot", "Menampilkan status dan info bot C++", bot_id));

    // /serverinfo
    cmds.push_back(dpp::slashcommand("serverinfo", "Menampilkan informasi server ini", bot_id));

    // /userinfo [target]
    dpp::slashcommand userinfo_cmd("userinfo", "Menampilkan informasi user", bot_id);
    userinfo_cmd.add_option(dpp::command_option(dpp::co_user, "target", "User yang ingin dilihat", false));
    cmds.push_back(userinfo_cmd);

    // /coinflip
    cmds.push_back(dpp::slashcommand("coinflip", "Lempar koin (Angka/Gambar)", bot_id));

    // /dadu [sisi]
    dpp::slashcommand dadu_cmd("dadu", "Lempar dadu", bot_id);
    dpp::command_option sisi_opt(dpp::co_integer, "sisi", "Jumlah sisi dadu (Default: 6)", false);
    sisi_opt.set_min_value(int64_t(2));
    sisi_opt.set_max_value(int64_t(100));
    dadu_cmd.add_option(sisi_opt);
    cmds.push_back(dadu_cmd);

    // /help
    cmds.push_back(dpp::slashcommand("help", "Menampilkan daftar bantuan dan perintah bot", bot_id));

    return cmds;
}

void handle_command(const dpp::slashcommand_t& event) {
    std::string name = event.command.get_command_name();

    if (name == "ping") {
        auto* shard = event.owner->get_shard(0);
        double ws_ping = shard ? (shard->websocket_ping * 1000.0) : 0.0;
        event.reply(dpp::message(
            "🏓 Pong! Latensi Bot API: **" + std::to_string(static_cast<int>(ws_ping)) + "ms** (Powered by C++ D++)"
        ));
    }
    else if (name == "say") {
        std::string text = std::get<std::string>(event.get_parameter("teks"));
        event.reply(dpp::message(text));
    }
    else if (name == "avatar") {
        dpp::snowflake target_id = event.command.usr.id;
        try {
            target_id = std::get<dpp::snowflake>(event.get_parameter("target"));
        } catch (...) {}

        dpp::user target_user = event.command.usr;
        if (target_id != event.command.usr.id) {
            try {
                target_user = event.command.get_resolved_user(target_id);
            } catch (...) {
                dpp::user* u = dpp::find_user(target_id);
                if (u) target_user = *u;
            }
        }

        std::string avatar_url = target_user.get_avatar_url(1024, dpp::i_png, true);
        dpp::embed embed = dpp::embed()
            .set_color(dpp::colors::blurple)
            .set_title("Avatar " + target_user.format_username())
            .set_image(avatar_url);

        event.reply(dpp::message().add_embed(embed));
    }
    else if (name == "bot") {
        dpp::embed embed = dpp::embed()
            .set_color(dpp::colors::sea_green)
            .set_title("🤖 Bot Server Discord (C++ Edition)")
            .set_description("Bot performa tinggi ditulis ulang dalam **C++20** menggunakan pustaka **D++ (DPP)**.")
            .add_field("⚡ Library", "D++ (DPP) " + dpp::utility::version(), true)
            .add_field("🧠 Language", "C++ (GCC)", true)
            .add_field("🚀 Platform", "Linux (x86_64)", true)
            .set_footer(dpp::embed_footer().set_text("Ultra-low latency & Memory Efficient"));

        event.reply(dpp::message().add_embed(embed));
    }
    else if (name == "serverinfo") {
        dpp::guild* g = dpp::find_guild(event.command.guild_id);
        if (!g) {
            event.reply(dpp::message("❌ Informasi server tidak dapat dimuat.").set_flags(dpp::m_ephemeral));
            return;
        }

        std::string icon = g->get_icon_url();
        dpp::embed embed = dpp::embed()
            .set_color(dpp::colors::royal_blue)
            .set_title(g->name)
            .add_field("👑 Owner", "<@" + std::to_string(g->owner_id) + ">", true)
            .add_field("👥 Total Member", std::to_string(g->member_count), true)
            .add_field("📅 Dibuat Pada", "<t:" + std::to_string(static_cast<uint64_t>(g->get_creation_time())) + ":D>", false)
            .set_footer(dpp::embed_footer().set_text("ID Server: " + std::to_string(g->id)));

        if (!icon.empty()) embed.set_thumbnail(icon);
        event.reply(dpp::message().add_embed(embed));
    }
    else if (name == "userinfo") {
        dpp::snowflake target_id = event.command.usr.id;
        try {
            target_id = std::get<dpp::snowflake>(event.get_parameter("target"));
        } catch (...) {}

        dpp::user target_user = event.command.usr;
        if (target_id != event.command.usr.id) {
            try {
                target_user = event.command.get_resolved_user(target_id);
            } catch (...) {
                dpp::user* u = dpp::find_user(target_id);
                if (u) target_user = *u;
            }
        }

        dpp::embed embed = dpp::embed()
            .set_color(dpp::colors::green)
            .set_author(target_user.format_username(), "", target_user.get_avatar_url())
            .set_thumbnail(target_user.get_avatar_url())
            .add_field("🆔 ID", std::to_string(target_user.id), true)
            .add_field("📅 Akun Dibuat", "<t:" + std::to_string(static_cast<uint64_t>(target_user.get_creation_time())) + ":D>", false);

        event.reply(dpp::message().add_embed(embed));
    }
    else if (name == "coinflip") {
        static std::mt19937 rng(std::random_device{}());
        std::uniform_int_distribution<int> dist(0, 1);
        std::string result = (dist(rng) == 0) ? "Angka" : "Gambar";
        event.reply(dpp::message("🪙 Koin dilempar... Hasilnya: **" + result + "**!"));
    }
    else if (name == "dadu") {
        int64_t sides = 6;
        try {
            sides = std::get<int64_t>(event.get_parameter("sisi"));
        } catch (...) {}

        static std::mt19937 rng(std::random_device{}());
        std::uniform_int_distribution<int64_t> dist(1, sides);
        int64_t roll = dist(rng);

        event.reply(dpp::message("🎲 Kamu melempar dadu **D" + std::to_string(sides) + "** dan mendapat angka: **" + std::to_string(roll) + "**"));
    }
    else if (name == "help") {
        dpp::embed embed = dpp::embed()
            .set_color(dpp::colors::blue)
            .set_title("📖 Panduan Perintah Bot Discord (C++)")
            .set_description("Berikut adalah daftar perintah yang tersedia:")
            .add_field("🛠️ Utilitas", "`/ping`, `/say`, `/avatar`, `/bot`, `/serverinfo`, `/userinfo`, `/coinflip`, `/dadu`, `/help`", false)
            .add_field("🛡️ Moderasi", "`/clear`, `/kick`, `/ban`, `/jail`, `/unjail`, `/warn`", false)
            .add_field("💰 Ekonomi", "`/eco balance`, `/eco daily`, `/eco work`, `/eco deposit`, `/eco withdraw`, `/eco transfer`, `/eco leaderboard`", false)
            .add_field("🎰 Game & Hiburan", "`/suit`, `/tebak_angka`, `/math_quiz`, `/slotmachine`, `/minesweeper`, `/tod`, `/russian`, `/judi`", false)
            .set_footer(dpp::embed_footer().set_text("Gunakan slash command (/) di chat"));

        event.reply(dpp::message().add_embed(embed));
    }
}

} // namespace UtilityCommands
