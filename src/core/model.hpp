#pragma once

#include <cstdint>
#include <ctime>
#include <string>
#include <vector>

namespace tr_app
{
    enum class schedule_kind : int
    {
        once,
        countdown,
        interval,
        daily,
        weekly,
        count
    };

    enum class shell_kind : int
    {
        cmd,
        powershell,
        direct,
        count
    };

    // The built-in tones, then a sound file of the user's own.
    enum class sound_kind : int
    {
        beep,
        chime,
        alarm,
        bell,
        file,
        count
    };

    struct timed_event
    {
        std::uint32_t id{0};
        std::string name;
        bool enabled{false};

        schedule_kind kind{schedule_kind::once};
        // The date of a one-time event, in local time.
        int year{2026};
        int month{1};
        int day{1};
        // The time of day for once, daily and weekly.
        int hour{12};
        int minute{0};
        int second{0};
        // The length of a countdown, or the period of an interval.
        int span_hours{0};
        int span_minutes{5};
        int span_seconds{0};
        // Bit 0 is Monday, bit 6 Sunday.
        unsigned weekdays{0x1F};
        // Run late when the moment passed while the program was closed or the computer asleep.
        bool run_missed{true};

        bool run_command{false};
        shell_kind shell{shell_kind::cmd};
        std::string command;
        std::string work_dir;
        bool hidden{true};

        bool play_sound{true};
        sound_kind sound{sound_kind::chime};
        std::string sound_file;
        int volume{80};
        // How many times the sound plays. 0 plays until stopped.
        int repeat{1};

        bool notify{true};
        bool alert{false};
        std::string message;

        // Runtime state, kept between starts. 0 means none.
        std::int64_t next{0};
        std::int64_t last_run{0};

        bool operator==(const timed_event&) const = default;
    };

    struct app_settings
    {
        // Empty picks the language of Windows.
        std::string language;
        bool dark{true};
        bool close_to_tray{true};
        bool start_minimized{false};
        bool tray_hint_shown{false};
        // The introduction is still to be seen. Set when there is no data file yet.
        bool show_welcome{false};
        // The dock layout and window place, as chrome_gui writes it.
        std::string layout;
    };

    struct app_data
    {
        app_settings settings;
        std::vector<timed_event> events;
        std::uint32_t next_id{1};
    };
}
