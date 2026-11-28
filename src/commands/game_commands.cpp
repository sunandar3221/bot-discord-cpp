#include "commands/game_commands.hpp"
#include <random>
#include <sstream>
#include <vector>
#include <algorithm>
#include <unordered_map>
#include <mutex>
#include <iostream>

namespace GameCommands {

static thread_local std::mt19937 rng(std::random_device{}());

// State Minesweeper (Message ID -> Board)
struct MSGame {
    dpp::snowflake player{0};
    bool started{false};
    bool over{false};
    bool bombs[5][5]{{false}};
    bool revealed[5][5]{{false}};
    int count[5][5]{{0}};
};
static std::mutex mtx_ms;
static std::unordered_map<dpp::snowflake, MSGame> ms_games;

// State Suit Multiplayer
struct SuitMultiGame {
    dpp::snowflake p1{0};
    dpp::snowflake p2{0};
    std::string p1_choice;
    std::string p2_choice;
};
static std::mutex mtx_suit;
static std::unordered_map<dpp::snowflake, SuitMultiGame> suit_multi_games;

// State Tebak Angka
static std::mutex mtx_tebak;
static std::unordered_map<dpp::snowflake, int> tebak_secrets;

std::vector<dpp::slashcommand> get_definitions(dpp::snowflake bot_id) {
    std::vector<dpp::slashcommand> cmds;

    // 1. /suit [lawan] [pilihan]
    dpp::slashcommand suit_cmd("suit", "Bermain Batu Gunting Kertas (Suit) interaktif", bot_id);
    suit_cmd.add_option(dpp::command_option(dpp::co_user, "lawan", "Pilih user untuk main multiplayer (Kosongkan untuk lawan Bot)", false));
    dpp::command_option opt_pilihan(dpp::co_string, "pilihan", "Pilihan langkah instan (opsional)", false);
    opt_pilihan.add_choice(dpp::command_option_choice("Batu 🪨", std::string("batu")));
    opt_pilihan.add_choice(dpp::command_option_choice("Gunting ✂️", std::string("gunting")));
    opt_pilihan.add_choice(dpp::command_option_choice("Kertas 📄", std::string("kertas")));
    suit_cmd.add_option(opt_pilihan);
    cmds.push_back(suit_cmd);

    // 2. /tictactoe <lawan>
    dpp::slashcommand ttt_cmd("tictactoe", "Main Tic Tac Toe (XOXO) lawan teman dengan tombol interaktif", bot_id);
    ttt_cmd.add_option(dpp::command_option(dpp::co_user, "lawan", "Pilih lawan main", true));
    cmds.push_back(ttt_cmd);

    // 3. /tod
    cmds.push_back(dpp::slashcommand("tod", "Main Truth or Dare dengan tombol interaktif", bot_id));

    // 4. /minesweeper
    cmds.push_back(dpp::slashcommand("minesweeper", "Minesweeper interaktif dengan tombol papan 5x5", bot_id));

    // 5. /tebakangka & /tebak_angka
    dpp::slashcommand tebak_cmd("tebakangka", "Game tebak angka 1-100", bot_id);
    tebak_cmd.add_option(dpp::command_option(dpp::co_integer, "tebakan", "Tebakan angkamu (1-100)", false));
    cmds.push_back(tebak_cmd);

    dpp::slashcommand tebak_cmd2("tebak_angka", "Game tebak angka 1-100 (alias)", bot_id);
    tebak_cmd2.add_option(dpp::command_option(dpp::co_integer, "tebakan", "Tebakan angkamu (1-100)", false));
    cmds.push_back(tebak_cmd2);

    // 6. /slots & /slotmachine
    cmds.push_back(dpp::slashcommand("slots", "Putar mesin slot untuk dapat jackpot!", bot_id));
    cmds.push_back(dpp::slashcommand("slotmachine", "Putar mesin slot untuk dapat jackpot! (alias)", bot_id));

    // 7. /mathquiz & /math_quiz
    cmds.push_back(dpp::slashcommand("mathquiz", "Asah otak dengan kuis matematika cepat", bot_id));
    cmds.push_back(dpp::slashcommand("math_quiz", "Asah otak dengan kuis matematika cepat (alias)", bot_id));

    // 8. /roulette & /russian
    dpp::slashcommand roulette_cmd("roulette", "Main Russian Roulette gaya tongkrongan", bot_id);
    roulette_cmd.add_option(dpp::command_option(dpp::co_sub_command, "lobby", "Buka tongkrongan buat main game roulette"));
    roulette_cmd.add_option(dpp::command_option(dpp::co_sub_command, "help", "Cek aturan main Roulette Tongkrongan"));
    cmds.push_back(roulette_cmd);

    cmds.push_back(dpp::slashcommand("russian", "Russian Roulette revolver chamber game", bot_id));

    // 9. /8ball <pertanyaan>
    dpp::slashcommand ball_cmd("8ball", "Bertanya pada bola ajaib (Ya/Tidak)", bot_id);
    ball_cmd.add_option(dpp::command_option(dpp::co_string, "pertanyaan", "Pertanyaan kamu", true));
    cmds.push_back(ball_cmd);

    return cmds;
}

static std::string get_suit_emoji(const std::string& choice) {
    if (choice == "batu") return "🪨 Batu";
    if (choice == "gunting") return "✂️ Gunting";
    return "📄 Kertas";
}

static int determine_suit_winner(const std::string& p1, const std::string& p2) {
    if (p1 == p2) return 0; // Seri
    if ((p1 == "batu" && p2 == "gunting") ||
        (p1 == "kertas" && p2 == "batu") ||
        (p1 == "gunting" && p2 == "kertas")) {
        return 1; // P1 menang
    }
    return 2; // P2 menang
}

void handle_command(const dpp::slashcommand_t& event) {
    std::string name = event.command.get_command_name();
    dpp::snowflake caller_id = event.command.usr.id;

    if (name == "suit") {
        dpp::snowflake opponent_id = 0;
        try {
            opponent_id = std::get<dpp::snowflake>(event.get_parameter("lawan"));
        } catch (...) {}

        std::string instant_choice;
        try {
            instant_choice = std::get<std::string>(event.get_parameter("pilihan"));
        } catch (...) {}

        // Jika opsi pilihan langsung diisi dan tanpa lawan (lawan bot)
        if (!instant_choice.empty() && (opponent_id == 0 || opponent_id == event.owner->me.id)) {
            std::vector<std::string> bot_options = { "batu", "gunting", "kertas" };
            std::string bot_choice = bot_options[rng() % 3];
            int win = determine_suit_winner(instant_choice, bot_choice);

            std::string result_text;
            if (win == 0) result_text = "Hasilnya **SERI!** 🤝";
            else if (win == 1) result_text = "**<@" + std::to_string(caller_id) + ">** Menang! 🎉";
            else result_text = "**Bot** Menang! 🤖";

            event.reply(dpp::message(
                "**<@" + std::to_string(caller_id) + ">** memilih " + get_suit_emoji(instant_choice) +
                " vs **Bot** memilih " + get_suit_emoji(bot_choice) + "\n\n" + result_text
            ));
            return;
        }

        // Tampilkan 3 tombol interaktif (Batu, Kertas, Gunting)
        std::string target_tag = (opponent_id != 0 && opponent_id != event.owner->me.id)
            ? "<@" + std::to_string(opponent_id) + ">" : "Bot";

        dpp::component row;
        row.add_component(
            dpp::component().set_type(dpp::cot_button).set_style(dpp::cos_primary)
                .set_label("Batu").set_id("suit_batu_" + std::to_string(caller_id) + "_" + std::to_string(opponent_id)).set_emoji("🪨")
        );
        row.add_component(
            dpp::component().set_type(dpp::cot_button).set_style(dpp::cos_primary)
                .set_label("Kertas").set_id("suit_kertas_" + std::to_string(caller_id) + "_" + std::to_string(opponent_id)).set_emoji("📄")
        );
        row.add_component(
            dpp::component().set_type(dpp::cot_button).set_style(dpp::cos_primary)
                .set_label("Gunting").set_id("suit_gunting_" + std::to_string(caller_id) + "_" + std::to_string(opponent_id)).set_emoji("✂️")
        );

        dpp::message msg(
            "🎮 **SUIT: BATU GUNTING KERTAS**\n"
            "**<@" + std::to_string(caller_id) + ">** vs **" + target_tag + "**\n"
            "Silakan klik salah satu tombol di bawah untuk memilih langkahmu!"
        );
        msg.add_component(row);
        event.reply(msg);
    }
    else if (name == "tictactoe") {
        dpp::snowflake opponent_id = 0;
        try {
            opponent_id = std::get<dpp::snowflake>(event.get_parameter("lawan"));
        } catch (...) {}

        if (opponent_id == caller_id) {
            event.reply(dpp::message("Gak bisa main lawan diri sendiri, cari teman dong! 🗿").set_flags(dpp::m_ephemeral));
            return;
        }
        if (opponent_id == event.owner->me.id) {
            event.reply(dpp::message("Bot gak bisa diajak main TicTacToe (mereka terlalu jago).").set_flags(dpp::m_ephemeral));
            return;
        }

        dpp::message msg(
            "❌ **<@" + std::to_string(caller_id) + ">** vs ⭕ **<@" + std::to_string(opponent_id) + ">**\n"
            "Giliran: **<@" + std::to_string(caller_id) + ">** (Pilih kotak!)"
        );

        for (int r = 0; r < 3; ++r) {
            dpp::component row;
            for (int c = 0; c < 3; ++c) {
                int idx = r * 3 + c;
                row.add_component(
                    dpp::component()
                        .set_type(dpp::cot_button)
                        .set_style(dpp::cos_secondary)
                        .set_label("➖")
                        .set_id("ttt_" + std::to_string(idx) + "_" + std::to_string(caller_id) + "_" + std::to_string(opponent_id))
                );
            }
            msg.add_component(row);
        }

        event.reply(msg);
    }
    else if (name == "tod") {
        dpp::component action_row;
        action_row.add_component(
            dpp::component()
                .set_type(dpp::cot_button)
                .set_style(dpp::cos_success)
                .set_label("Truth")
                .set_id("btn_tod_truth")
                .set_emoji("🧐")
        );
        action_row.add_component(
            dpp::component()
                .set_type(dpp::cot_button)
                .set_style(dpp::cos_danger)
                .set_label("Dare")
                .set_id("btn_tod_dare")
                .set_emoji("😈")
        );

        dpp::message msg("🎲 **Truth or Dare!**\nPilih **Truth** atau **Dare** dengan tombol di bawah:");
        msg.add_component(action_row);
        event.reply(msg);
    }
    else if (name == "minesweeper") {
        dpp::message msg("💣 **MINESWEEPER**\nCari **5** bom! Klik di mana saja untuk mulai.");

        for (int r = 0; r < 5; ++r) {
            dpp::component row;
            for (int c = 0; c < 5; ++c) {
                row.add_component(
                    dpp::component()
                        .set_type(dpp::cot_button)
                        .set_style(dpp::cos_secondary)
                        .set_label("⬛")
                        .set_id("ms_" + std::to_string(r) + "_" + std::to_string(c) + "_" + std::to_string(caller_id))
                );
            }
            msg.add_component(row);
        }

        event.reply(msg);
    }
    else if (name == "tebakangka" || name == "tebak_angka") {
        int64_t guess = -1;
        try {
            guess = std::get<int64_t>(event.get_parameter("tebakan"));
        } catch (...) {}

        std::lock_guard<std::mutex> lk(mtx_tebak);
        if (guess <= 0) {
            std::uniform_int_distribution<int> dist(1, 100);
            int secret = dist(rng);
            tebak_secrets[caller_id] = secret;

            event.reply(dpp::message(
                "🔢 **Game Tebak Angka Dimulai!**\n"
                "Aku sudah memikirkan angka **1 sampai 100**.\n"
                "Ketik `/tebakangka tebakan:<angka>` untuk menebak angkamu!"
            ));
        } else {
            if (tebak_secrets.find(caller_id) == tebak_secrets.end()) {
                std::uniform_int_distribution<int> dist(1, 100);
                tebak_secrets[caller_id] = dist(rng);
            }

            int secret = tebak_secrets[caller_id];
            if (guess == secret) {
                event.reply(dpp::message("🎉 **BENAR!** Angkanya adalah **" + std::to_string(secret) + "**!\nKamu berhasil menebaknya dengan tepat."));
                tebak_secrets.erase(caller_id);
            } else if (guess < secret) {
                event.reply(dpp::message("⬆️ Lebih **BESAR** lagi! (Tebakanmu: " + std::to_string(guess) + ")"));
            } else {
                event.reply(dpp::message("⬇️ Lebih **KECIL** lagi! (Tebakanmu: " + std::to_string(guess) + ")"));
            }
        }
    }
    else if (name == "slots" || name == "slotmachine") {
        std::vector<std::string> slots = { "🍇", "🍊", "🍋", "🍌", "🍒", "💎", "7️⃣" };
        std::string s1 = slots[rng() % slots.size()];
        std::string s2 = slots[rng() % slots.size()];
        std::string s3 = slots[rng() % slots.size()];

        bool jackpot = (s1 == s2 && s2 == s3);
        bool pair = (s1 == s2 || s2 == s3 || s1 == s3);

        std::string message;
        uint32_t color = 0xFF0000;

        if (jackpot) {
            message = "JACKPOT!!! 🎉🎉🎉";
            color = 0xFFD700;
        } else if (pair) {
            message = "Nyaris bro, dapet 2 sama!";
            color = 0xF59E0B;
        } else {
            message = "Coba lagi bro...";
            color = 0xEF4444;
        }

        dpp::embed embed = dpp::embed()
            .set_title("🎰 SLOT MACHINE 🎰")
            .set_description("\n> **[ " + s1 + " | " + s2 + " | " + s3 + " ]**\n\n" + message)
            .set_color(color);

        event.reply(dpp::message().add_embed(embed));
    }
    else if (name == "mathquiz" || name == "math_quiz") {
        std::vector<std::string> ops = { "+", "-", "*" };
        std::string op = ops[rng() % ops.size()];
        int num1 = (rng() % 20) + 1;
        int num2 = (rng() % 20) + 1;

        int answer = 0;
        std::string question;
        if (op == "+") { answer = num1 + num2; question = std::to_string(num1) + " + " + std::to_string(num2); }
        else if (op == "-") { answer = num1 - num2; question = std::to_string(num1) + " - " + std::to_string(num2); }
        else { answer = num1 * num2; question = std::to_string(num1) + " × " + std::to_string(num2); }

        event.reply(dpp::message(
            "🧠 **QUICK MATH!**\nBerapa hasil dari: **" + question + "**?\n*(Kunci Jawaban Spoiler: ||**" + std::to_string(answer) + "**||)*"
        ));
    }
    else if (name == "roulette" || name == "russian") {
        std::string subcommand;
        try {
            subcommand = event.command.get_command_interaction().options[0].name;
        } catch (...) {}

        if (subcommand == "help") {
            dpp::embed helpEmbed = dpp::embed()
                .set_title("🔫 Aturan Main Roulette Tongkrongan")
                .set_color(0xFF0000)
                .set_description(
                    "Yo bro! Di sini lu **harus bunuh** temen lu buat menang!\n\n"
                    "🔥 **RULES:**\n"
                    "1. Maksimal 6 player. Darah awal: **100**, Damage: **30**.\n"
                    "2. Bandar ngacak peluru di awal. Semua aksi ditampilin di satu layar monitor aja.\n"
                    "3. Lu milih: **Nembak Kawan** (buat ngebunuh) atau **Nembak Diri Sendiri** (kalau yakin peluru kosong buat skip giliran).\n"
                    "4. Sisa 1 orang yang idup, dia juaranya!"
                )
                .set_footer(dpp::embed_footer().set_text("Gunakan /roulette lobby untuk mulai!"));
            event.reply(dpp::message().add_embed(helpEmbed));
            return;
        }

        std::uniform_int_distribution<int> chamber_dist(1, 6);
        int bullet = chamber_dist(rng);
        int fired = chamber_dist(rng);

        if (bullet == fired) {
            event.reply(dpp::message("💥 **DOOOORRRR!** Peluru meledak di kepalamu! Kamu **TEWAS** di ruang permainan!"));
        } else {
            event.reply(dpp::message("💨 *KLIK!* Ruang peluru kosong. Nafas lega, kamu masih **SELAMAT** putaran ini!"));
        }
    }
    else if (name == "8ball") {
        std::string question;
        try {
            question = std::get<std::string>(event.get_parameter("pertanyaan"));
        } catch (...) {}

        std::vector<std::string> answers = {
            "Pasti iya!", "Tentu saja.", "Tanpa keraguan.", "Ya - jelas.",
            "Mungkin saja.", "Coba tanya lagi nanti.", "Saya tidak yakin sekarang.",
            "Jangan berharap.", "Jawaban saya tidak.", "Sumber saya bilang tidak."
        };
        std::string ans = answers[rng() % answers.size()];
        event.reply(dpp::message("🎱 **Tanya:** " + question + "\n**Jawab:** " + ans));
    }
}

// Check Win Helper untuk TicTacToe
static char check_ttt_win(const std::vector<char>& b) {
    const int wins[8][3] = {
        {0,1,2}, {3,4,5}, {6,7,8}, // Horizontal
        {0,3,6}, {1,4,7}, {2,5,8}, // Vertikal
        {0,4,8}, {2,4,6}           // Diagonal
    };
    for (int i = 0; i < 8; ++i) {
        int c0 = wins[i][0], c1 = wins[i][1], c2 = wins[i][2];
        if (b[c0] != ' ' && b[c0] == b[c1] && b[c0] == b[c2]) {
            return b[c0];
        }
    }
    return ' ';
}

void handle_button(const dpp::button_click_t& event) {
    std::string id = event.custom_id;
    dpp::snowflake clicker = event.command.usr.id;

    // 1. Truth or Dare
    if (id == "btn_tod_truth" || id == "truth") {
        std::vector<std::string> truths = {
            "Siapa orang yang terakhir kamu search di Instagram?",
            "Apa kebohongan terbesar yang pernah kamu buat ke orang tua?",
            "Siapa member di server ini yang diam-diam kamu kagumi?",
            "Hal paling memalukan apa yang pernah terjadi di sekolah atau tongkrongan?",
            "Kapan terakhir kali kamu menangis dan karena apa?",
            "Pernahkah kamu pura-pura sakit demi bolos tugas atau acara?",
            "Sebutkan 1 rahasia yang belum pernah kamu ceritakan ke siapa pun!"
        };
        std::string chosen = truths[rng() % truths.size()];
        event.reply(dpp::ir_update_message, dpp::message("🧐 **TRUTH untuk <@" + std::to_string(clicker) + ">:**\n> " + chosen));
        return;
    }
    else if (id == "btn_tod_dare" || id == "dare") {
        std::vector<std::string> dares = {
            "Ganti foto profil Discord kamu jadi foto monyet selama 10 menit.",
            "Chat orang random di DM bilang 'Aku sayang kamu'.",
            "Tulis pantun 4 baris tentang bot Discord ini di general chat sekarang.",
            "Ketik di chat dengan mata tertutup: 'Aku wibu bau bawang'.",
            "Kirim meme paling absurd yang ada di galeri handphone/PC kamu.",
            "Kirim Voice Note nyanyi lagu anak-anak di server ini sekarang!"
        };
        std::string chosen = dares[rng() % dares.size()];
        event.reply(dpp::ir_update_message, dpp::message("😈 **DARE untuk <@" + std::to_string(clicker) + ">:**\n> " + chosen));
        return;
    }

    // 2. Suit (Batu Gunting Kertas)
    if (id.rfind("suit_", 0) == 0) {
        // Format: suit_{choice}_{p1}_{p2}
        std::vector<std::string> parts;
        std::stringstream ss(id);
        std::string item;
        while (std::getline(ss, item, '_')) {
            parts.push_back(item);
        }

        if (parts.size() >= 4) {
            std::string user_choice = parts[1];
            dpp::snowflake p1 = 0;
            dpp::snowflake p2 = 0;
            try { p1 = std::stoull(parts[2]); } catch (...) {}
            try { p2 = std::stoull(parts[3]); } catch (...) {}

            // Lawan Bot
            if (p2 == 0 || p2 == event.owner->me.id) {
                if (clicker != p1) {
                    event.reply(dpp::message("Ini bukan giliranmu!").set_flags(dpp::m_ephemeral));
                    return;
                }

                std::vector<std::string> bot_options = { "batu", "gunting", "kertas" };
                std::string bot_choice = bot_options[rng() % 3];
                int win = determine_suit_winner(user_choice, bot_choice);

                std::string result_text;
                if (win == 0) result_text = "Hasilnya **SERI!** 🤝";
                else if (win == 1) result_text = "**<@" + std::to_string(p1) + ">** Menang! 🎉";
                else result_text = "**Bot** Menang! 🤖";

                dpp::component disabled_row;
                disabled_row.add_component(dpp::component().set_type(dpp::cot_button).set_style(dpp::cos_secondary).set_label("Batu").set_id("dis_batu").set_emoji("🪨").set_disabled(true));
                disabled_row.add_component(dpp::component().set_type(dpp::cot_button).set_style(dpp::cos_secondary).set_label("Kertas").set_id("dis_kertas").set_emoji("📄").set_disabled(true));
                disabled_row.add_component(dpp::component().set_type(dpp::cot_button).set_style(dpp::cos_secondary).set_label("Gunting").set_id("dis_gunting").set_emoji("✂️").set_disabled(true));

                dpp::message update_msg(
                    "**<@" + std::to_string(p1) + ">** memilih " + get_suit_emoji(user_choice) +
                    " vs **Bot** memilih " + get_suit_emoji(bot_choice) + "\n\n" + result_text
                );
                update_msg.add_component(disabled_row);
                event.reply(dpp::ir_update_message, update_msg);
                return;
            }

            // Lawan Player Multiplayer
            if (clicker != p1 && clicker != p2) {
                event.reply(dpp::message("Kamu penonton, buat game sendiri dong! 😤").set_flags(dpp::m_ephemeral));
                return;
            }

            dpp::snowflake msg_id = event.command.msg.id;
            std::lock_guard<std::mutex> lk(mtx_suit);
            auto& game = suit_multi_games[msg_id];
            game.p1 = p1;
            game.p2 = p2;

            if (clicker == p1) {
                game.p1_choice = user_choice;
            } else {
                game.p2_choice = user_choice;
            }

            if (!game.p1_choice.empty() && !game.p2_choice.empty()) {
                // Keduanya sudah memilih!
                int win = determine_suit_winner(game.p1_choice, game.p2_choice);
                std::string res;
                if (win == 0) res = "Hasilnya **SERI!** 🤝";
                else if (win == 1) res = "**<@" + std::to_string(p1) + ">** Menang! 🎉";
                else res = "**<@" + std::to_string(p2) + ">** Menang! 🎉";

                dpp::message update_msg(
                    "**<@" + std::to_string(p1) + ">** memilih " + get_suit_emoji(game.p1_choice) +
                    " vs **<@" + std::to_string(p2) + ">** memilih " + get_suit_emoji(game.p2_choice) +
                    "\n\n" + res
                );
                suit_multi_games.erase(msg_id);
                event.reply(dpp::ir_update_message, update_msg);
            } else {
                dpp::snowflake waiting_for = game.p1_choice.empty() ? p1 : p2;

                dpp::component row;
                row.add_component(
                    dpp::component().set_type(dpp::cot_button).set_style(dpp::cos_primary)
                        .set_label("Batu").set_id("suit_batu_" + std::to_string(p1) + "_" + std::to_string(p2)).set_emoji("🪨")
                );
                row.add_component(
                    dpp::component().set_type(dpp::cot_button).set_style(dpp::cos_primary)
                        .set_label("Kertas").set_id("suit_kertas_" + std::to_string(p1) + "_" + std::to_string(p2)).set_emoji("📄")
                );
                row.add_component(
                    dpp::component().set_type(dpp::cot_button).set_style(dpp::cos_primary)
                        .set_label("Gunting").set_id("suit_gunting_" + std::to_string(p1) + "_" + std::to_string(p2)).set_emoji("✂️")
                );

                dpp::message wait_msg(
                    "🎮 **SUIT: BATU GUNTING KERTAS**\n"
                    "<@" + std::to_string(clicker) + "> sudah memilih!\n"
                    "Menunggu giliran **<@" + std::to_string(waiting_for) + ">** untuk memilih langkah..."
                );
                wait_msg.add_component(row);
                event.reply(dpp::ir_update_message, wait_msg);
            }
            return;
        }
    }

    // 3. TicTacToe
    if (id.rfind("ttt_", 0) == 0) {
        // Format: ttt_{idx}_{p1}_{p2}
        std::vector<std::string> parts;
        std::stringstream ss(id);
        std::string item;
        while (std::getline(ss, item, '_')) {
            parts.push_back(item);
        }

        if (parts.size() >= 4) {
            int clicked_idx = -1;
            dpp::snowflake p1 = 0;
            dpp::snowflake p2 = 0;
            try {
                clicked_idx = std::stoi(parts[1]);
                p1 = std::stoull(parts[2]);
                p2 = std::stoull(parts[3]);
            } catch (...) {
                return;
            }
            if (clicked_idx < 0 || clicked_idx >= 9) return;

            // Baca board saat ini dari komponen pesan
            std::vector<char> board(9, ' ');
            const auto& rows = event.command.msg.components;
            for (size_t r = 0; r < rows.size() && r < 3; ++r) {
                for (size_t c = 0; c < rows[r].components.size() && c < 3; ++c) {
                    int idx = static_cast<int>(r * 3 + c);
                    const auto& comp = rows[r].components[c];
                    if (comp.label == "X") board[idx] = 'X';
                    else if (comp.label == "O") board[idx] = 'O';
                }
            }

            int count_x = 0, count_o = 0;
            for (char b : board) {
                if (b == 'X') count_x++;
                if (b == 'O') count_o++;
            }

            dpp::snowflake current_turn = (count_x == count_o) ? p1 : p2;
            char current_symbol = (count_x == count_o) ? 'X' : 'O';

            if (clicker != current_turn) {
                if (clicker != p1 && clicker != p2) {
                    event.reply(dpp::message("Kamu penonton, jangan ikut campur! 😤").set_flags(dpp::m_ephemeral));
                } else {
                    event.reply(dpp::message("Sabar bro, ini giliran **<@" + std::to_string(current_turn) + ">**!").set_flags(dpp::m_ephemeral));
                }
                return;
            }

            if (board[clicked_idx] != ' ') {
                event.reply(dpp::message("Kotak ini sudah terisi!").set_flags(dpp::m_ephemeral));
                return;
            }

            board[clicked_idx] = current_symbol;

            char winner = check_ttt_win(board);
            bool draw = true;
            for (char b : board) {
                if (b == ' ') { draw = false; break; }
            }

            bool over = (winner != ' ' || draw);
            std::string content_text;
            if (winner != ' ') {
                dpp::snowflake win_user = (winner == 'X') ? p1 : p2;
                content_text = "👑 **GAME OVER!**\nPemenangnya adalah **<@" + std::to_string(win_user) + ">**! 🎉";
            } else if (draw) {
                content_text = "🤝 **SERI!**\nTidak ada yang menang, sama kuat.";
            } else {
                dpp::snowflake next_turn = (current_symbol == 'X') ? p2 : p1;
                content_text = "❌ **<@" + std::to_string(p1) + ">** vs ⭕ **<@" + std::to_string(p2) + ">**\nGiliran: **<@" + std::to_string(next_turn) + ">**";
            }

            dpp::message update_msg(content_text);
            for (int r = 0; r < 3; ++r) {
                dpp::component row;
                for (int c = 0; c < 3; ++c) {
                    int idx = r * 3 + c;
                    dpp::component btn;
                    btn.set_type(dpp::cot_button);
                    btn.set_id("ttt_" + std::to_string(idx) + "_" + std::to_string(p1) + "_" + std::to_string(p2));

                    if (board[idx] == 'X') {
                        btn.set_style(dpp::cos_danger).set_label("X").set_disabled(true);
                    } else if (board[idx] == 'O') {
                        btn.set_style(dpp::cos_primary).set_label("O").set_disabled(true);
                    } else {
                        btn.set_style(dpp::cos_secondary).set_label("➖").set_disabled(over);
                    }
                    row.add_component(btn);
                }
                update_msg.add_component(row);
            }

            event.reply(dpp::ir_update_message, update_msg);
            return;
        }
    }

    // 4. Minesweeper
    if (id.rfind("ms_", 0) == 0) {
        // Format: ms_{r}_{c}_{player_id}
        std::vector<std::string> parts;
        std::stringstream ss(id);
        std::string item;
        while (std::getline(ss, item, '_')) {
            parts.push_back(item);
        }

        if (parts.size() >= 4) {
            int click_r = -1;
            int click_c = -1;
            dpp::snowflake player_id = 0;
            try {
                click_r = std::stoi(parts[1]);
                click_c = std::stoi(parts[2]);
                player_id = std::stoull(parts[3]);
            } catch (...) {
                return;
            }
            if (click_r < 0 || click_r >= 5 || click_c < 0 || click_c >= 5) return;

            if (clicker != player_id) {
                event.reply(dpp::message("Bikin game sendiri gih! 😤").set_flags(dpp::m_ephemeral));
                return;
            }

            dpp::snowflake msg_id = event.command.msg.id;
            std::lock_guard<std::mutex> lk(mtx_ms);
            auto& game = ms_games[msg_id];
            game.player = player_id;

            if (game.over) {
                event.reply(dpp::message("Game ini sudah selesai!").set_flags(dpp::m_ephemeral));
                return;
            }

            // Inisialisasi bom saat klik pertama (Safe zone 3x3)
            if (!game.started) {
                int placed = 0;
                while (placed < 5) {
                    int br = rng() % 5;
                    int bc = rng() % 5;
                    bool safe_zone = std::abs(br - click_r) <= 1 && std::abs(bc - click_c) <= 1;
                    if (!game.bombs[br][bc] && !safe_zone) {
                        game.bombs[br][bc] = true;
                        placed++;
                    }
                }
                // Hitung tetangga
                for (int r = 0; r < 5; ++r) {
                    for (int c = 0; c < 5; ++c) {
                        if (game.bombs[r][c]) continue;
                        int cnt = 0;
                        for (int dr = -1; dr <= 1; ++dr) {
                            for (int dc = -1; dc <= 1; ++dc) {
                                int nr = r + dr, nc = c + dc;
                                if (nr >= 0 && nr < 5 && nc >= 0 && nc < 5 && game.bombs[nr][nc]) {
                                    cnt++;
                                }
                            }
                        }
                        game.count[r][c] = cnt;
                    }
                }
                game.started = true;
            }

            if (game.bombs[click_r][click_c]) {
                // Injak Bom! KALAH
                game.over = true;
                std::string content = "💥 **DUAR!!** Kamu kalah bro!\nBom meledak di baris " + std::to_string(click_r + 1) + " kolom " + std::to_string(click_c + 1) + ".";

                dpp::message update_msg(content);
                for (int r = 0; r < 5; ++r) {
                    dpp::component row;
                    for (int c = 0; c < 5; ++c) {
                        dpp::component btn;
                        btn.set_type(dpp::cot_button);
                        btn.set_id("ms_dis_" + std::to_string(r) + "_" + std::to_string(c)).set_disabled(true);

                        if (game.bombs[r][c]) {
                            btn.set_style(dpp::cos_danger).set_label("💣");
                        } else {
                            std::string lbl = (game.count[r][c] == 0) ? "⬜" : std::to_string(game.count[r][c]);
                            btn.set_style(dpp::cos_secondary).set_label(lbl);
                        }
                        row.add_component(btn);
                    }
                    update_msg.add_component(row);
                }
                ms_games.erase(msg_id);
                event.reply(dpp::ir_update_message, update_msg);
                return;
            }

            // Kotak Aman -> Flood Fill jika count 0
            auto reveal_cell = [&](auto& self, int r, int c) -> void {
                if (r < 0 || r >= 5 || c < 0 || c >= 5) return;
                if (game.revealed[r][c] || game.bombs[r][c]) return;
                game.revealed[r][c] = true;
                if (game.count[r][c] == 0) {
                    for (int dr = -1; dr <= 1; ++dr) {
                        for (int dc = -1; dc <= 1; ++dc) {
                            if (dr != 0 || dc != 0) self(self, r + dr, c + dc);
                        }
                    }
                }
            };

            reveal_cell(reveal_cell, click_r, click_c);

            // Cek sisa kotak aman yang belum terbuka
            int safe_closed = 0;
            for (int r = 0; r < 5; ++r) {
                for (int c = 0; c < 5; ++c) {
                    if (!game.bombs[r][c] && !game.revealed[r][c]) safe_closed++;
                }
            }

            if (safe_closed == 0) {
                // MENANG!
                game.over = true;
                dpp::message update_msg("🎉 **SELAMAT!** Semua area aman sudah bersih!");
                for (int r = 0; r < 5; ++r) {
                    dpp::component row;
                    for (int c = 0; c < 5; ++c) {
                        dpp::component btn;
                        btn.set_type(dpp::cot_button).set_disabled(true);
                        btn.set_id("ms_dis_" + std::to_string(r) + "_" + std::to_string(c));
                        if (game.bombs[r][c]) {
                            btn.set_style(dpp::cos_danger).set_label("💣");
                        } else {
                            std::string lbl = (game.count[r][c] == 0) ? "⬜" : std::to_string(game.count[r][c]);
                            btn.set_style(dpp::cos_success).set_label(lbl);
                        }
                        row.add_component(btn);
                    }
                    update_msg.add_component(row);
                }
                ms_games.erase(msg_id);
                event.reply(dpp::ir_update_message, update_msg);
            } else {
                dpp::message update_msg("💣 **Minesweeper** | Sisa kotak aman: **" + std::to_string(safe_closed) + "**");
                for (int r = 0; r < 5; ++r) {
                    dpp::component row;
                    for (int c = 0; c < 5; ++c) {
                        dpp::component btn;
                        btn.set_type(dpp::cot_button);
                        btn.set_id("ms_" + std::to_string(r) + "_" + std::to_string(c) + "_" + std::to_string(player_id));
                        if (game.revealed[r][c]) {
                            std::string lbl = (game.count[r][c] == 0) ? "⬜" : std::to_string(game.count[r][c]);
                            btn.set_style(dpp::cos_success).set_label(lbl).set_disabled(true);
                        } else {
                            btn.set_style(dpp::cos_secondary).set_label("⬛");
                        }
                        row.add_component(btn);
                    }
                    update_msg.add_component(row);
                }
                event.reply(dpp::ir_update_message, update_msg);
            }
            return;
        }
    }
}

} // namespace GameCommands
