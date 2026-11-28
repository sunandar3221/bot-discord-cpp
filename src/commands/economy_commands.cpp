#include "commands/economy_commands.hpp"
#include "database.hpp"
#include <random>
#include <chrono>
#include <sstream>
#include <iomanip>

static int64_t current_time_ms() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()
    ).count();
}

static std::string format_currency(int64_t amount) {
    bool negative = amount < 0;
    uint64_t abs_val = negative ? static_cast<uint64_t>(-(amount + 1)) + 1ULL : static_cast<uint64_t>(amount);
    std::string s = std::to_string(abs_val);
    int n = static_cast<int>(s.length()) - 3;
    while (n > 0) {
        s.insert(n, ".");
        n -= 3;
    }
    return std::string(negative ? "-Rp " : "Rp ") + s;
}

namespace EconomyCommands {

std::vector<dpp::slashcommand> get_definitions(dpp::snowflake bot_id) {
    std::vector<dpp::slashcommand> cmds;

    // /eco
    dpp::slashcommand eco_cmd("eco", "Sistem Ekonomi Utama", bot_id);

    // sub: balance
    dpp::command_option sub_bal(dpp::co_sub_command, "balance", "Cek saldo dompet dan bank");
    sub_bal.add_option(dpp::command_option(dpp::co_user, "user", "Cek saldo orang lain", false));
    eco_cmd.add_option(sub_bal);

    // sub: daily
    eco_cmd.add_option(dpp::command_option(dpp::co_sub_command, "daily", "Ambil gaji harian (24 jam sekali)"));

    // sub: work
    eco_cmd.add_option(dpp::command_option(dpp::co_sub_command, "work", "Bekerja untuk dapat uang (1 jam sekali)"));

    // sub: deposit
    dpp::command_option sub_dep(dpp::co_sub_command, "deposit", "Simpan uang ke bank");
    sub_dep.add_option(dpp::command_option(dpp::co_integer, "jumlah", "Jumlah uang", true));
    eco_cmd.add_option(sub_dep);

    // sub: withdraw
    dpp::command_option sub_wd(dpp::co_sub_command, "withdraw", "Tarik uang dari bank");
    sub_wd.add_option(dpp::command_option(dpp::co_integer, "jumlah", "Jumlah uang", true));
    eco_cmd.add_option(sub_wd);

    // sub: transfer
    dpp::command_option sub_trf(dpp::co_sub_command, "transfer", "Kirim uang ke teman");
    sub_trf.add_option(dpp::command_option(dpp::co_user, "tujuan", "Kirim ke siapa?", true));
    sub_trf.add_option(dpp::command_option(dpp::co_integer, "jumlah", "Jumlah uang", true));
    eco_cmd.add_option(sub_trf);

    // sub: leaderboard
    eco_cmd.add_option(dpp::command_option(dpp::co_sub_command, "leaderboard", "Lihat orang terkaya di server"));

    cmds.push_back(eco_cmd);

    // /judi
    dpp::slashcommand judi_cmd("judi", "Game judi (Resiko Tanggung Sendiri)", bot_id);

    // sub: coinflip
    dpp::command_option judi_coin(dpp::co_sub_command, "coinflip", "Taruhan tebak koin (Menang = 2x Lipat)");
    dpp::command_option tebakan_opt(dpp::co_string, "tebakan", "Pilih sisi", true);
    tebakan_opt.add_choice(dpp::command_option_choice("Angka", std::string("Angka")));
    tebakan_opt.add_choice(dpp::command_option_choice("Gambar", std::string("Gambar")));
    judi_coin.add_option(tebakan_opt);
    judi_coin.add_option(dpp::command_option(dpp::co_integer, "taruhan", "Jumlah uang", true));
    judi_cmd.add_option(judi_coin);

    // sub: slots
    dpp::command_option judi_slots(dpp::co_sub_command, "slots", "Mesin Slot (Jackpot = 5x Lipat)");
    judi_slots.add_option(dpp::command_option(dpp::co_integer, "taruhan", "Jumlah uang", true));
    judi_cmd.add_option(judi_slots);

    cmds.push_back(judi_cmd);

    // /shop
    cmds.push_back(dpp::slashcommand("shop", "Melihat item toko server", bot_id));

    return cmds;
}

void handle_command(const dpp::slashcommand_t& event) {
    std::string name = event.command.get_command_name();
    dpp::snowflake user_id = event.command.usr.id;

    if (name == "eco") {
        dpp::command_interaction cmd = event.command.get_command_interaction();
        if (cmd.options.empty()) return;

        std::string sub = cmd.options[0].name;

        if (sub == "balance") {
            dpp::snowflake target_id = user_id;
            std::string target_name = event.command.usr.format_username();

            if (!cmd.options[0].options.empty()) {
                try {
                    target_id = cmd.options[0].get_value<dpp::snowflake>(0);
                    try {
                        target_name = event.command.get_resolved_user(target_id).format_username();
                    } catch (...) {
                        dpp::user* u = dpp::find_user(target_id);
                        if (u) target_name = u->format_username();
                        else target_name = "User " + std::to_string(target_id);
                    }
                } catch (...) {}
            }

            UserEconomy data = Database::get().get_economy(target_id);
            int64_t total = data.wallet + data.bank;

            dpp::embed embed = dpp::embed()
                .set_color(dpp::colors::green)
                .set_title("💳 Keuangan: " + target_name)
                .add_field("💵 Dompet", format_currency(data.wallet), true)
                .add_field("🏦 Bank", format_currency(data.bank), true)
                .add_field("💰 Total Kekayaan", format_currency(total), false);

            event.reply(dpp::message().add_embed(embed));
        }
        else if (sub == "daily") {
            const int64_t cooldown = 24LL * 60 * 60 * 1000; // 24 jam
            int64_t now = current_time_ms();
            UserEconomy user = Database::get().get_economy(user_id);

            if (now - user.last_daily < cooldown) {
                int64_t sisa_jam = (user.last_daily + cooldown - now + 3599999) / 3600000;
                event.reply(dpp::message("⏳ Kamu sudah ambil daily hari ini! Kembali lagi dalam **" + std::to_string(sisa_jam) + " jam**.").set_flags(dpp::m_ephemeral));
                return;
            }

            const int64_t reward = 5000;
            user.wallet += reward;
            user.last_daily = now;
            Database::get().save_economy(user_id, user);

            event.reply(dpp::message("💵 **DAILY REWARD!** Kamu mendapatkan **" + format_currency(reward) + "** hari ini!"));
        }
        else if (sub == "work") {
            const int64_t cooldown = 60LL * 60 * 1000; // 1 jam
            int64_t now = current_time_ms();
            UserEconomy user = Database::get().get_economy(user_id);

            if (now - user.last_work < cooldown) {
                int64_t sisa_menit = (user.last_work + cooldown - now + 59999) / 60000;
                event.reply(dpp::message("⏳ Kamu lelah bro! Istirahat dulu, kerja lagi dalam **" + std::to_string(sisa_menit) + " menit**.").set_flags(dpp::m_ephemeral));
                return;
            }

            static std::mt19937 rng(std::random_device{}());
            std::uniform_int_distribution<int64_t> dist(500, 2000);
            int64_t wage = dist(rng);

            user.wallet += wage;
            user.last_work = now;
            Database::get().save_economy(user_id, user);

            std::vector<std::string> jobs = {
                "jadi kurir paket kilat", "jaga konter pulsa", "ngoding bot C++ Discord",
                "cuci piring di warteg", "bantu tetangga angkat jemuran", "jadi kasir Indomaret"
            };
            std::uniform_int_distribution<size_t> job_dist(0, jobs.size() - 1);
            std::string job = jobs[job_dist(rng)];

            event.reply(dpp::message("🔨 Kamu bekerja **" + job + "** dan mendapatkan gaji **" + format_currency(wage) + "**!"));
        }
        else if (sub == "deposit") {
            int64_t amount = cmd.options[0].get_value<int64_t>(0);
            if (amount <= 0) {
                event.reply(dpp::message("Jumlah harus lebih dari 0!").set_flags(dpp::m_ephemeral));
                return;
            }

            UserEconomy user = Database::get().get_economy(user_id);
            if (user.wallet < amount) {
                event.reply(dpp::message("❌ Uang di dompet tidak cukup! Saldo dompet: " + format_currency(user.wallet)).set_flags(dpp::m_ephemeral));
                return;
            }

            user.wallet -= amount;
            user.bank += amount;
            Database::get().save_economy(user_id, user);

            event.reply(dpp::message("🏦 Berhasil menyimpan **" + format_currency(amount) + "** ke rekening bank!"));
        }
        else if (sub == "withdraw") {
            int64_t amount = cmd.options[0].get_value<int64_t>(0);
            if (amount <= 0) {
                event.reply(dpp::message("Jumlah harus lebih dari 0!").set_flags(dpp::m_ephemeral));
                return;
            }

            UserEconomy user = Database::get().get_economy(user_id);
            if (user.bank < amount) {
                event.reply(dpp::message("❌ Saldo di bank tidak cukup! Saldo bank: " + format_currency(user.bank)).set_flags(dpp::m_ephemeral));
                return;
            }

            user.bank -= amount;
            user.wallet += amount;
            Database::get().save_economy(user_id, user);

            event.reply(dpp::message("💵 Berhasil menarik **" + format_currency(amount) + "** dari bank ke dompet!"));
        }
        else if (sub == "transfer") {
            dpp::snowflake target_id = cmd.options[0].get_value<dpp::snowflake>(0);
            int64_t amount = cmd.options[0].get_value<int64_t>(1);

            if (target_id == user_id) {
                event.reply(dpp::message("❌ Tidak bisa transfer ke diri sendiri!").set_flags(dpp::m_ephemeral));
                return;
            }
            if (amount <= 0) {
                event.reply(dpp::message("❌ Jumlah transfer harus lebih dari 0!").set_flags(dpp::m_ephemeral));
                return;
            }

            UserEconomy sender = Database::get().get_economy(user_id);
            if (sender.wallet < amount) {
                event.reply(dpp::message("❌ Uang di dompet tidak mencukupi untuk transfer.").set_flags(dpp::m_ephemeral));
                return;
            }

            UserEconomy receiver = Database::get().get_economy(target_id);
            sender.wallet -= amount;
            receiver.wallet += amount;

            Database::get().save_economy(user_id, sender);
            Database::get().save_economy(target_id, receiver);

            event.reply(dpp::message("💸 Berhasil mengirim **" + format_currency(amount) + "** ke <@" + std::to_string(target_id) + ">!"));
        }
        else if (sub == "leaderboard") {
            auto top = Database::get().get_economy_leaderboard(10);
            if (top.empty()) {
                event.reply(dpp::message("Belum ada data kekayaan di server ini."));
                return;
            }

            dpp::embed embed = dpp::embed()
                .set_color(dpp::colors::gold)
                .set_title("🏆 Leaderboard Sultan Server")
                .set_description("10 Member paling kaya di server:");

            for (size_t i = 0; i < top.size(); ++i) {
                std::string medal = (i == 0) ? "🥇" : (i == 1) ? "🥈" : (i == 2) ? "🥉" : "🔹";
                embed.add_field(
                    medal + " Juara #" + std::to_string(i + 1),
                    "<@" + std::to_string(top[i].first) + "> — " + format_currency(top[i].second),
                    false
                );
            }

            event.reply(dpp::message().add_embed(embed));
        }
    }
    else if (name == "judi") {
        dpp::command_interaction cmd = event.command.get_command_interaction();
        if (cmd.options.empty()) return;

        std::string sub = cmd.options[0].name;
        UserEconomy user = Database::get().get_economy(user_id);

        if (sub == "coinflip") {
            std::string choice = cmd.options[0].get_value<std::string>(0);
            int64_t bet = cmd.options[0].get_value<int64_t>(1);

            if (bet <= 0) {
                event.reply(dpp::message("Taruhan harus lebih dari 0!").set_flags(dpp::m_ephemeral));
                return;
            }
            if (user.wallet < bet) {
                event.reply(dpp::message("❌ Dompetmu tidak cukup! Saldo: " + format_currency(user.wallet)).set_flags(dpp::m_ephemeral));
                return;
            }

            static std::mt19937 rng(std::random_device{}());
            std::uniform_int_distribution<int> dist(0, 1);
            std::string outcome = (dist(rng) == 0) ? "Angka" : "Gambar";

            if (choice == outcome) {
                user.wallet += bet; // Menang 2x lipat
                Database::get().save_economy(user_id, user);
                event.reply(dpp::message("🪙 **MENANG!** Koin menunjukkan **" + outcome + "**.\nKamu untung **" + format_currency(bet) + "**!"));
            } else {
                user.wallet -= bet;
                Database::get().save_economy(user_id, user);
                event.reply(dpp::message("🪙 **KALAH!** Koin menunjukkan **" + outcome + "**.\nUang sebesar **" + format_currency(bet) + "** melayang!"));
            }
        }
        else if (sub == "slots") {
            int64_t bet = cmd.options[0].get_value<int64_t>(0);
            if (bet <= 0) {
                event.reply(dpp::message("Taruhan harus lebih dari 0!").set_flags(dpp::m_ephemeral));
                return;
            }
            if (user.wallet < bet) {
                event.reply(dpp::message("❌ Dompetmu tidak cukup! Saldo: " + format_currency(user.wallet)).set_flags(dpp::m_ephemeral));
                return;
            }

            user.wallet -= bet;

            std::vector<std::string> symbols = { "🍇", "🍊", "🍒", "7️⃣", "💎" };
            static std::mt19937 rng(std::random_device{}());
            std::uniform_int_distribution<size_t> dist(0, symbols.size() - 1);

            std::string s1 = symbols[dist(rng)];
            std::string s2 = symbols[dist(rng)];
            std::string s3 = symbols[dist(rng)];

            std::string board = "🎰 | [ " + s1 + " | " + s2 + " | " + s3 + " ] |\n\n";

            if (s1 == s2 && s2 == s3) {
                int64_t win = bet * 5;
                user.wallet += win;
                Database::get().save_economy(user_id, user);
                event.reply(dpp::message(board + "🎉 **JACKPOT BESAR!** Semua simbol cocok! Kamu mendapatkan **" + format_currency(win) + "**!"));
            } else if (s1 == s2 || s2 == s3 || s1 == s3) {
                int64_t win = bet * 2;
                user.wallet += win;
                Database::get().save_economy(user_id, user);
                event.reply(dpp::message(board + "✨ **MENANG DUA KEMBAR!** Kamu mendapatkan **" + format_currency(win) + "**!"));
            } else {
                Database::get().save_economy(user_id, user);
                event.reply(dpp::message(board + "💀 **KALAH!** Tidak ada simbol yang cocok. Coba keberuntunganmu lagi!"));
            }
        }
    }
    else if (name == "shop") {
        dpp::embed embed = dpp::embed()
            .set_color(dpp::colors::violet)
            .set_title("🛒 Toko Server")
            .set_description("Gunakan uang ekonomimu untuk membeli item eksklusif!")
            .add_field("🌟 Role VIP", "Rp 50.000 — Role bergengsi dengan warna khusus", false)
            .add_field("👑 Role Sultan", "Rp 250.000 — Role tertinggi pecinta flexing", false)
            .add_field("🎟️ Tiket Lotre", "Rp 5.000 — Tiket undian jackpot mingguan", false)
            .set_footer(dpp::embed_footer().set_text("Hubungi admin untuk aktivasi role"));

        event.reply(dpp::message().add_embed(embed));
    }
}

} // namespace EconomyCommands
