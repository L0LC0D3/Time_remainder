#pragma once

#include <cstdint>
#include <ctime>
#include <filesystem>
#include <initializer_list>
#include <string>

// The interface text. The built-in languages are compiled in; *.lang files in a folder can add more or replace strings.
namespace tr_app::i18n
{
    enum class str : std::uint16_t
    {
#define X(key, ...) key,
#include "strings.inc"
#undef X
        count
    };

    // Reads every *.lang file in the folder. Call once, at start, before any text is asked for: the pointers tr returns
    // stay valid because the languages do not change afterwards.
    void load_folder(const std::filesystem::path& folder);

    [[nodiscard]] std::size_t language_count();
    // The code such as "en", and the name of a language in that language.
    [[nodiscard]] const char* code(std::size_t index);
    [[nodiscard]] const char* native_name(std::size_t index);
    [[nodiscard]] std::size_t current();
    // Chooses by code. false, with nothing changed, when there is no such language.
    bool set_language(const std::string& language_code);
    // The code of the language Windows shows, or "en" when there is none of ours for it.
    [[nodiscard]] std::string system_language();

    // The text in the current language, UTF-8.
    [[nodiscard]] const char* tr(str key);
    [[nodiscard]] const char* tr_in(std::size_t language, str key);
    [[nodiscard]] const char* key_name(str key);
    // The text with {0}, {1}... replaced.
    [[nodiscard]] std::string format(str key, std::initializer_list<std::string> values);
    [[nodiscard]] std::string fill(const char* pattern, std::initializer_list<std::string> values);

    // Dates, times and day names the way the current language writes them.
    [[nodiscard]] std::string date_text(std::int64_t moment);
    [[nodiscard]] std::string time_text(std::int64_t moment);
    [[nodiscard]] std::string time_of_day(int hour, int minute, int second);
    [[nodiscard]] std::string date_time_text(std::int64_t moment);
    // 0 is Monday.
    [[nodiscard]] std::string weekday_short(int day);
    // A length of time such as "2d 03:04:05".
    [[nodiscard]] std::string span_text(std::int64_t seconds);
}
