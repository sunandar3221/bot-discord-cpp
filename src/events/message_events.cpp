#include "events/message_events.hpp"
#include "database.hpp"
#include "config.hpp"
#include <algorithm>
#include <cctype>
#include <random>
#include <sstream>
#include <unordered_map>
#include <iostream>

namespace MessageEvents {

static const std::unordered_map<char, char> leet_map = {
    {'4', 'a'}, {'@', 'a'},
    {'3', 'e'},
    {'1', 'i'}, {'!', 'i'},
    {'0', 'o'},
    {'5', 's'}, {'$', 's'},
    {'7', 't'},
    {'6', 'g'}, {'9', 'g'}, {'q', 'g'}
};

static const std::vector<std::string> bad_words = {
    "anjing", "kontol", "memek", "bangsat", "goblok", "tolol",
    "bajingan", "asu", "jancok", "ngentot", "ngewe", "jembut", "pantek"
};

static std::string normalize_text(const std::string& input) {
    std::string result;
    for (char c : input) {
        char lower = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        auto it = leet_map.find(lower);
        char replaced = (it != leet_map.end()) ? it->second : lower;
        if (std::isalpha(static_cast<unsigned char>(replaced))) {
            result += replaced;
        }
    }
    return result;
}

static bool check_bad_words(const std::string& raw) {
    std::string normalized = normalize_text(raw);

    std::istringstream iss(raw);
    std::string token;
    std::vector<std::string> tokens;
    while (iss >> token) {
        tokens.push_back(normalize_text(token));
    }

    for (const auto& bad : bad_words) {
        if (bad.length() <= 3) {
            for (const auto& t : tokens) {
                if (t == bad) return true;
            }
        } else {
            if (normalized.find(bad) != std::string::npos) {
                return true;
            }
        }
    }
    return false;
}

static void handle_greetings(const dpp::message_create_t& event) {
    std::string content = event.msg.content;
    std::transform(content.begin(), content.end(), content.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });

    std::vector<std::string> indo_greetings = {
        "halo", "hai", "pagi", "siang", "sore", "malam", "malem",
        "woy", "tes", "p", "assalamualaikum", "mekum", "bang", "kak", "mas"
    };

    std::vector<std::string> indo_replies = {
        "Halo bang jago, sehat? 😎",
        "Woy juga! Tumben nongol 😂",
        "Hadir boskuu! 🫡",
        "Gas terus pantang mundur! 🔥",
        "Waalaikumsalam, eh.. Halo! 🙏",
        "Yoi, apa kabar? 👋"
    };

    std::vector<std::string> en_greetings = {
        "hello", "hi", "hey", "heyo", "yo", "sup", "howdy",
        "morning", "good morning", "gm", "afternoon", "evening",
        "whats up", "greetings"
    };

    std::vector<std::string> en_replies = {
        "Yo what's up buddy! 🤙",
        "Hey there! Hope you're doing great 😎",
        "Sup! Welcome back 👊",
        "Hi! Keep the vibe going 🔥",
        "Greetings! How's it going? 🫡",
        "Hello! Good to see you 😄"
    };

    auto matches = [](const std::string& text, const std::vector<std::string>& list) -> bool {
        for (const auto& w : list) {
            if (text == w || text.rfind(w + " ", 0) == 0 || text.rfind(w + ",", 0) == 0 || text.rfind(w + "!", 0) == 0) {
                return true;
            }
        }
        return false;
    };

    bool is_indo = matches(content, indo_greetings);
    bool is_en = matches(content, en_greetings);

    static thread_local std::mt19937 rng(std::random_device{}());

    if (event.msg.channel_id == Config::get().english_channel_id) {
        if (is_en) {
            std::uniform_int_distribution<size_t> dist(0, en_replies.size() - 1);
            event.owner->message_add_reaction(event.msg.id, event.msg.channel_id, "👋");
            event.reply(dpp::message(en_replies[dist(rng)]));
        }
    } else {
        if (is_en) {
            std::uniform_int_distribution<size_t> dist(0, en_replies.size() - 1);
            event.owner->message_add_reaction(event.msg.id, event.msg.channel_id, "👋");
            event.reply(dpp::message(en_replies[dist(rng)]));
        } else if (is_indo) {
            std::uniform_int_distribution<size_t> dist(0, indo_replies.size() - 1);
            event.owner->message_add_reaction(event.msg.id, event.msg.channel_id, "👋");
            event.reply(dpp::message(indo_replies[dist(rng)]));
        }
    }
}

static void handle_counting(const dpp::message_create_t& event) {
    if (event.msg.channel_id != Config::get().counting_channel_id) return;

    std::string trimmed = event.msg.content;
    size_t first = trimmed.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return;
    size_t last = trimmed.find_last_not_of(" \t\r\n");
    trimmed = trimmed.substr(first, last - first + 1);

    int64_t input_num = 0;
    try {
        size_t pos = 0;
        input_num = std::stoll(trimmed, &pos);
        if (pos != trimmed.size()) return; // Not a pure number
    } catch (...) {
        return; // Not a number
    }

    CountingData db = Database::get().get_counting();
    int64_t next_num = db.current_number + 1;
    std::string sender_id = std::to_string(event.msg.author.id);

    // Rule A: Cannot count twice in a row
    if (sender_id == db.last_user_id) {
        event.owner->message_add_reaction(event.msg.id, event.msg.channel_id, "🤡");
        event.reply(dpp::message("🚫 **GABOLEH MARUK!** Woi <@" + sender_id + ">, gantian dong!\n🔄 **Reset ke 0.**"));
        db.current_number = 0;
        db.last_user_id = "";
        db.last_message_id = "";
        Database::get().save_counting(db);
        return;
    }

    // Rule B: Correct sequential number
    if (input_num == next_num) {
        event.owner->message_add_reaction(event.msg.id, event.msg.channel_id, "✅");
        db.current_number = next_num;
        db.last_user_id = sender_id;
        db.last_message_id = std::to_string(event.msg.id);
        Database::get().save_counting(db);
    } else {
        event.owner->message_add_reaction(event.msg.id, event.msg.channel_id, "❌");
        event.reply(dpp::message("💀 **SALAH WOI!** <@" + sender_id + "> malah ngetik " + std::to_string(input_num) +
            ", harusnya **" + std::to_string(next_num) + "**.\n🔄 **Reset ke 0.**"));
        db.current_number = 0;
        db.last_user_id = "";
        db.last_message_id = "";
        Database::get().save_counting(db);
    }
}

static void handle_leveling(const dpp::message_create_t& event) {
    dpp::snowflake user_id = event.msg.author.id;
    if (!Database::get().check_and_set_xp_cooldown(user_id, 60)) {
        return; // Cooldown active
    }

    static thread_local std::mt19937 rng(std::random_device{}());
    std::uniform_int_distribution<int> xp_dist(10, 25);
    int xp_gain = xp_dist(rng);

    int new_level = 0;
    bool leveled_up = Database::get().add_xp(user_id, event.msg.author.format_username(), xp_gain, new_level);

    if (leveled_up) {
        std::string av = event.msg.author.get_avatar_url(512);
        if (av.empty()) av = event.msg.author.get_default_avatar_url();

        dpp::embed embed = dpp::embed()
            .set_color(dpp::colors::gold)
            .set_title("🚀 LEVEL UP!")
            .set_thumbnail(av)
            .set_description("Wih mantap! <@" + std::to_string(user_id) + "> baru saja naik ke **Level " + std::to_string(new_level) + "**!")
            .set_footer(dpp::embed_footer().set_text("Makin rajin chat makin gacor bro!"));

        dpp::snowflake notify_chan = Config::get().level_log_channel_id;
        if (notify_chan != 0) {
            event.owner->message_create(dpp::message(notify_chan, embed));
        } else {
            event.reply(dpp::message().add_embed(embed));
        }
    }
}

void handle_message(const dpp::message_create_t& event) {
    if (event.msg.author.is_bot()) return;
    if (event.msg.guild_id == 0) return; // Ignore DMs for server automod

    // 1. Auto-Moderation: Kata Kasar Filter
    if (check_bad_words(event.msg.content)) {
        event.owner->message_delete(event.msg.id, event.msg.channel_id);
        dpp::message warn_msg(event.msg.channel_id,
            "⚠️ <@" + std::to_string(event.msg.author.id) + ">, jaga bahasamu! Kata kasar terdeteksi dan telah dihapus otomatis oleh sistem keamanan.");
        event.owner->message_create(warn_msg);
        return;
    }

    // 2. Counting Channel Logic
    handle_counting(event);

    // 3. Chat Leveling System
    handle_leveling(event);

    // 4. Friendly Greetings (Bot Baik)
    handle_greetings(event);
}

} // namespace MessageEvents
