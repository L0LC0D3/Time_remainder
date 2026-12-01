#include "i18n.hpp"

#include "text.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <fstream>
#include <vector>

namespace tr_app::i18n
{
    namespace
    {
        constexpr std::size_t k_strings = static_cast<std::size_t>(str::count);
        constexpr std::size_t k_built_in = 7;
        // A menu holds 32 rows.
        constexpr std::size_t k_max_languages = 32;

        constexpr const char* k_keys[k_strings] = {
#define X(key, ...) #key,
#include "strings.inc"
#undef X
        };

        constexpr const char* k_table[k_strings][k_built_in] = {
#define X(key, en, ru, de, fr, es, zh, ja) {en, ru, de, fr, es, zh, ja},
#include "strings.inc"
#undef X
        };

        struct language
        {
            std::string code;
            std::string name;
            // The Windows locale for dates and times.
            std::wstring locale;
            std::array<std::string, k_strings> text;
        };

        [[nodiscard]] std::vector<language> built_in()
        {
            constexpr const char* codes[k_built_in] = {"en", "ru", "de", "fr", "es", "zh", "ja"};
            constexpr const char* names[k_built_in] = {"English", "Русский", "Deutsch", "Français", "Español", "简体中文", "日本語"};
            constexpr const wchar_t* locales[k_built_in] = {L"en-US", L"ru-RU", L"de-DE", L"fr-FR", L"es-ES", L"zh-CN", L"ja-JP"};
            std::vector<language> out(k_built_in);

            for (std::size_t i = 0; i < k_built_in; ++i)
            {
                out[i].code = codes[i];
                out[i].name = names[i];
                out[i].locale = locales[i];

                for (std::size_t s = 0; s < k_strings; ++s)
                    out[i].text[s] = k_table[s][i];
            }

            return out;
        }

        std::vector<language>& languages()
        {
            static std::vector<language> all = built_in();
            return all;
        }

        std::size_t g_current = 0;

        [[nodiscard]] std::string trim(const std::string& text)
        {
            const std::size_t begin = text.find_first_not_of(" \t\r");

            if (begin == std::string::npos)
                return {};

            return text.substr(begin, text.find_last_not_of(" \t\r") - begin + 1);
        }

        void load_file(const std::filesystem::path& file)
        {
            std::ifstream in(file, std::ios::binary);
            const std::string file_code = to_utf8(file.stem().wstring());

            if (!in || file_code.empty())
                return;

            auto& all = languages();
            const auto found = std::find_if(all.begin(), all.end(), [&](const language& l) { return l.code == file_code; });
            language entry;

            if (found != all.end())
            {
                entry = *found;
            }
            else
            {
                if (all.size() >= k_max_languages)
                    return;

                // A new language starts as English, so what the file leaves out still reads.
                entry = all.front();
                entry.code = file_code;
                entry.name = file_code;
                entry.locale = to_wide(file_code);
            }

            std::string line;

            while (std::getline(in, line))
            {
                if (line.starts_with("\xEF\xBB\xBF"))
                    line.erase(0, 3);

                line = trim(line);
                const std::size_t split = line.find('=');

                if (line.empty() || line[0] == '#' || split == std::string::npos)
                    continue;

                const std::string key = trim(line.substr(0, split));
                const std::string value = trim(line.substr(split + 1));

                if (value.empty())
                    continue;

                if (key == "_name")
                    entry.name = value;
                else if (key == "_locale")
                    entry.locale = to_wide(value);
                else
                {
                    for (std::size_t s = 0; s < k_strings; ++s)
                    {
                        if (key == k_keys[s])
                        {
                            entry.text[s] = value;
                            break;
                        }
                    }
                }
            }

            if (found != all.end())
                *found = std::move(entry);
            else
                all.push_back(std::move(entry));
        }

        [[nodiscard]] SYSTEMTIME system_time_of(std::int64_t moment)
        {
            const std::time_t value = static_cast<std::time_t>(moment);
            std::tm local{};
            localtime_s(&local, &value);
            SYSTEMTIME out{};
            out.wYear = static_cast<WORD>(local.tm_year + 1900);
            out.wMonth = static_cast<WORD>(local.tm_mon + 1);
            out.wDayOfWeek = static_cast<WORD>(local.tm_wday);
            out.wDay = static_cast<WORD>(local.tm_mday);
            out.wHour = static_cast<WORD>(local.tm_hour);
            out.wMinute = static_cast<WORD>(local.tm_min);
            out.wSecond = static_cast<WORD>(local.tm_sec);
            return out;
        }

        [[nodiscard]] std::string clock_of(const SYSTEMTIME& time, DWORD flags = 0)
        {
            wchar_t out[80]{};

            if (GetTimeFormatEx(languages()[g_current].locale.c_str(), flags, &time, nullptr, out, 80) == 0)
                GetTimeFormatEx(LOCALE_NAME_USER_DEFAULT, flags, &time, nullptr, out, 80);

            return to_utf8(out);
        }
    }

    void load_folder(const std::filesystem::path& folder)
    {
        std::error_code error;
        std::vector<std::filesystem::path> files;

        for (std::filesystem::directory_iterator it(folder, error), end; !error && it != end; it.increment(error))
        {
            if (it->path().extension() == L".lang")
                files.push_back(it->path());
        }

        std::sort(files.begin(), files.end());

        for (const auto& file : files)
            load_file(file);
    }

    std::size_t language_count() { return languages().size(); }
    const char* code(std::size_t index) { return languages()[index].code.c_str(); }
    const char* native_name(std::size_t index) { return languages()[index].name.c_str(); }
    std::size_t current() { return g_current; }

    bool set_language(const std::string& language_code)
    {
        for (std::size_t i = 0; i < languages().size(); ++i)
        {
            if (languages()[i].code == language_code)
            {
                g_current = i;
                return true;
            }
        }

        return false;
    }

    std::string system_language()
    {
        wchar_t name[LOCALE_NAME_MAX_LENGTH]{};
        const LCID lcid = MAKELCID(GetUserDefaultUILanguage(), SORT_DEFAULT);

        if (LCIDToLocaleName(lcid, name, LOCALE_NAME_MAX_LENGTH, 0) == 0)
            return "en";

        const std::string full = to_utf8(name);
        const std::string primary = full.substr(0, full.find('-'));

        for (const std::string& wanted : {full, primary})
        {
            for (const language& l : languages())
            {
                if (l.code == wanted)
                    return wanted;
            }
        }

        return "en";
    }

    const char* tr(str key) { return tr_in(g_current, key); }
    const char* tr_in(std::size_t language, str key) { return languages()[language].text[static_cast<std::size_t>(key)].c_str(); }
    const char* key_name(str key) { return k_keys[static_cast<std::size_t>(key)]; }

    std::string fill(const char* pattern, std::initializer_list<std::string> values)
    {
        std::string out;

        for (const char* c = pattern; *c != 0; ++c)
        {
            if (c[0] == '{' && c[1] >= '0' && c[1] <= '9' && c[2] == '}')
            {
                const std::size_t index = static_cast<std::size_t>(c[1] - '0');

                if (index < values.size())
                    out += values.begin()[index];

                c += 2;
                continue;
            }

            out += *c;
        }

        return out;
    }

    std::string format(str key, std::initializer_list<std::string> values) { return fill(tr(key), values); }

    std::string date_text(std::int64_t moment)
    {
        const SYSTEMTIME time = system_time_of(moment);
        wchar_t out[80]{};

        if (GetDateFormatEx(languages()[g_current].locale.c_str(), DATE_SHORTDATE, &time, nullptr, out, 80, nullptr) == 0)
            GetDateFormatEx(LOCALE_NAME_USER_DEFAULT, DATE_SHORTDATE, &time, nullptr, out, 80, nullptr);

        return to_utf8(out);
    }

    std::string time_text(std::int64_t moment) { return clock_of(system_time_of(moment)); }

    std::string time_of_day(int hour, int minute, int second)
    {
        SYSTEMTIME time{};
        time.wYear = 2000;
        time.wMonth = 1;
        time.wDay = 1;
        time.wHour = static_cast<WORD>(hour);
        time.wMinute = static_cast<WORD>(minute);
        time.wSecond = static_cast<WORD>(second);
        // Whole minutes are written without the seconds.
        return clock_of(time, second == 0 ? TIME_NOSECONDS : 0);
    }

    std::string date_time_text(std::int64_t moment) { return date_text(moment) + " " + time_text(moment); }

    std::string weekday_short(int day)
    {
        wchar_t out[40]{};
        const LCTYPE type = LOCALE_SABBREVDAYNAME1 + static_cast<LCTYPE>(day % 7);

        if (GetLocaleInfoEx(languages()[g_current].locale.c_str(), type, out, 40) == 0)
            GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, type, out, 40);

        return to_utf8(out);
    }

    std::string span_text(std::int64_t seconds)
    {
        seconds = std::max<std::int64_t>(seconds, 0);
        const std::int64_t days = seconds / 86400;
        char clock[32]{};
        std::snprintf(clock, sizeof(clock), "%02d:%02d:%02d", static_cast<int>(seconds / 3600 % 24),
            static_cast<int>(seconds / 60 % 60), static_cast<int>(seconds % 60));

        if (days == 0)
            return clock;

        return std::to_string(days) + tr(str::unit_day) + " " + clock;
    }
}
