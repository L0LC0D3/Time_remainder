#include "store.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <algorithm>
#include <charconv>
#include <fstream>
#include <sstream>

namespace tr_app::store
{
    namespace
    {
        // Values stay on one line: a backslash and line breaks are written as escapes.
        [[nodiscard]] std::string escape(const std::string& text)
        {
            std::string out;
            out.reserve(text.size());

            for (const char c : text)
            {
                if (c == '\\')
                    out += "\\\\";
                else if (c == '\n')
                    out += "\\n";
                else if (c == '\r')
                    out += "\\r";
                else
                    out += c;
            }

            return out;
        }

        [[nodiscard]] std::string unescape(const std::string& text)
        {
            std::string out;
            out.reserve(text.size());

            for (std::size_t i = 0; i < text.size(); ++i)
            {
                if (text[i] != '\\' || i + 1 == text.size())
                {
                    out += text[i];
                    continue;
                }

                const char next = text[++i];
                out += next == 'n' ? '\n' : next == 'r' ? '\r' : next;
            }

            return out;
        }

        // One list of fields serves reading and writing, so the two cannot drift apart.
        template <class Event, class Visitor>
        void fields(Event& e, Visitor&& visit)
        {
            visit("id", e.id, 0, 0x7FFFFFFF);
            visit("name", e.name);
            visit("enabled", e.enabled);
            visit("kind", e.kind, 0, static_cast<int>(schedule_kind::count) - 1);
            visit("year", e.year, 1970, 2999);
            visit("month", e.month, 1, 12);
            visit("day", e.day, 1, 31);
            visit("hour", e.hour, 0, 23);
            visit("minute", e.minute, 0, 59);
            visit("second", e.second, 0, 59);
            visit("span_hours", e.span_hours, 0, 9999);
            visit("span_minutes", e.span_minutes, 0, 59);
            visit("span_seconds", e.span_seconds, 0, 59);
            visit("weekdays", e.weekdays, 0, 127);
            visit("run_missed", e.run_missed);
            visit("run_command", e.run_command);
            visit("shell", e.shell, 0, static_cast<int>(shell_kind::count) - 1);
            visit("command", e.command);
            visit("work_dir", e.work_dir);
            visit("hidden", e.hidden);
            visit("play_sound", e.play_sound);
            visit("sound", e.sound, 0, static_cast<int>(sound_kind::count) - 1);
            visit("sound_file", e.sound_file);
            visit("volume", e.volume, 0, 100);
            visit("repeat", e.repeat, 0, 100);
            visit("notify", e.notify);
            visit("alert", e.alert);
            visit("message", e.message);
            visit("next", e.next, 0, INT64_MAX);
            visit("last_run", e.last_run, 0, INT64_MAX);
        }

        template <class Settings, class Visitor>
        void setting_fields(Settings& s, Visitor&& visit)
        {
            visit("language", s.language);
            visit("dark", s.dark);
            visit("close_to_tray", s.close_to_tray);
            visit("start_minimized", s.start_minimized);
            visit("tray_hint_shown", s.tray_hint_shown);
            visit("show_welcome", s.show_welcome);
            visit("layout", s.layout);
        }

        struct writer
        {
            std::ostringstream& out;

            void operator()(const char* key, const std::string& value) { out << key << '=' << escape(value) << '\n'; }
            void operator()(const char* key, bool value) { out << key << '=' << (value ? 1 : 0) << '\n'; }

            template <class T>
            void operator()(const char* key, const T& value, std::int64_t, std::int64_t)
            {
                out << key << '=' << static_cast<std::int64_t>(value) << '\n';
            }
        };

        struct reader
        {
            const std::string& key;
            const std::string& value;

            void operator()(const char* name, std::string& target)
            {
                if (key == name)
                    target = unescape(value);
            }

            void operator()(const char* name, bool& target)
            {
                if (key == name)
                    target = value == "1";
            }

            template <class T>
            void operator()(const char* name, T& target, std::int64_t low, std::int64_t high)
            {
                if (key != name)
                    return;

                std::int64_t number = 0;
                const auto result = std::from_chars(value.data(), value.data() + value.size(), number);

                if (result.ec == std::errc{})
                    target = static_cast<T>(std::clamp(number, low, high));
            }
        };
    }

    std::string serialize(const app_data& data)
    {
        std::ostringstream out;
        writer put{out};
        out << "[settings]\n";
        setting_fields(data.settings, put);
        out << "next_id=" << data.next_id << '\n';

        for (const timed_event& event : data.events)
        {
            out << "\n[event]\n";
            fields(event, put);
        }

        return out.str();
    }

    app_data parse(const std::string& text)
    {
        app_data data;
        std::istringstream in(text);
        std::string line;
        enum class section { none, settings, event } where = section::none;
        std::uint32_t next_id = 1;

        while (std::getline(in, line))
        {
            if (!line.empty() && line.back() == '\r')
                line.pop_back();

            // An editor may have put a byte order mark at the start.
            if (line.starts_with("\xEF\xBB\xBF"))
                line.erase(0, 3);

            if (line == "[settings]")
            {
                where = section::settings;
                continue;
            }

            if (line == "[event]")
            {
                where = section::event;
                data.events.emplace_back();
                continue;
            }

            const std::size_t split = line.find('=');

            if (split == std::string::npos)
                continue;

            const std::string key = line.substr(0, split);
            const std::string value = line.substr(split + 1);
            reader take{key, value};

            if (where == section::settings)
            {
                setting_fields(data.settings, take);
                take("next_id", next_id, 1, 0x7FFFFFFF);
            }
            else if (where == section::event)
            {
                fields(data.events.back(), take);
            }
        }

        // Ids have to be unique and below the next one, even in a file edited by hand.
        for (const timed_event& event : data.events)
            next_id = std::max(next_id, event.id + 1);

        for (std::size_t i = 0; i < data.events.size(); ++i)
        {
            bool taken = data.events[i].id == 0;

            for (std::size_t j = 0; j < i && !taken; ++j)
                taken = data.events[j].id == data.events[i].id;

            if (taken)
                data.events[i].id = next_id++;
        }

        data.next_id = next_id;
        return data;
    }

    load_result load(const std::filesystem::path& file, app_data& out)
    {
        std::error_code error;

        if (!std::filesystem::exists(file, error))
            return error ? load_result::failed : load_result::absent;

        std::ifstream in(file, std::ios::binary);

        if (!in)
            return load_result::failed;

        std::ostringstream text;
        text << in.rdbuf();

        if (in.bad())
            return load_result::failed;

        out = parse(text.str());
        return load_result::loaded;
    }

    bool save(const std::filesystem::path& file, const app_data& data)
    {
        std::filesystem::path temporary = file;
        temporary += L".tmp";

        {
            std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
            out << serialize(data);
            out.flush();

            if (!out)
                return false;
        }

        return MoveFileExW(temporary.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
    }
}
