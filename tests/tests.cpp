#include "../src/core/audio.hpp"
#include "../src/core/i18n.hpp"
#include "../src/core/runner.hpp"
#include "../src/core/scheduler.hpp"
#include "../src/core/store.hpp"
#include "../src/core/text.hpp"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <set>

using namespace tr_app;

namespace
{
    int g_failed = 0;
    int g_checked = 0;

    void check(bool ok, const char* what, int line)
    {
        ++g_checked;

        if (!ok)
        {
            ++g_failed;
            std::printf("FAILED line %d: %s\n", line, what);
        }
    }

#define CHECK(x) check((x), #x, __LINE__)

    std::int64_t at(int day, int hour, int minute, int second = 0)
    {
        // June 2026, away from any change of the clocks. 1 June is a Monday.
        return schedule::local_moment(2026, 6, day, hour, minute, second);
    }

    timed_event of(schedule_kind kind)
    {
        timed_event e;
        e.kind = kind;
        e.year = 2026;
        e.month = 6;
        e.day = 1;
        e.hour = 9;
        e.minute = 0;
        e.second = 0;
        return e;
    }

    void scheduler_tests()
    {
        using schedule::due_result;
        CHECK(schedule::local_moment(2026, 2, 30, 0, 0, 0) == 0);
        CHECK(schedule::local_moment(2026, 2, 29, 0, 0, 0) == 0);
        CHECK(schedule::local_moment(2028, 2, 29, 12, 0, 0) != 0);

        timed_event once = of(schedule_kind::once);
        CHECK(schedule::arm(once, at(1, 8, 0)));
        CHECK(once.next == at(1, 9, 0));
        CHECK(schedule::poll(once, at(1, 8, 59, 59)) == due_result::not_due);
        CHECK(schedule::poll(once, at(1, 9, 0)) == due_result::run);
        CHECK(!once.enabled && once.next == 0 && once.last_run == at(1, 9, 0));
        CHECK(schedule::poll(once, at(1, 9, 1)) == due_result::not_due);
        CHECK(!schedule::arm(once, at(1, 10, 0)));

        timed_event late = of(schedule_kind::once);
        late.run_missed = false;
        schedule::arm(late, at(1, 8, 0));
        CHECK(schedule::poll(late, at(1, 9, 5)) == due_result::missed);
        CHECK(!late.enabled && late.last_run == 0);

        timed_event slightly = of(schedule_kind::once);
        slightly.run_missed = false;
        schedule::arm(slightly, at(1, 8, 0));
        CHECK(schedule::poll(slightly, at(1, 9, 1)) == due_result::run);

        timed_event countdown = of(schedule_kind::countdown);
        countdown.span_minutes = 1;
        countdown.span_seconds = 30;
        schedule::arm(countdown, at(1, 9, 0));
        CHECK(countdown.next == at(1, 9, 1, 30));
        CHECK(schedule::poll(countdown, at(1, 9, 1, 30)) == due_result::run);
        CHECK(!countdown.enabled);

        timed_event empty = of(schedule_kind::countdown);
        empty.span_minutes = 0;
        CHECK(!schedule::arm(empty, at(1, 9, 0)));

        timed_event every = of(schedule_kind::interval);
        every.span_minutes = 10;
        schedule::arm(every, at(1, 9, 0));
        CHECK(schedule::poll(every, at(1, 9, 10)) == due_result::run);
        CHECK(every.enabled && every.next == at(1, 9, 20));
        // Three slots went by: one run, and the rhythm is kept.
        CHECK(schedule::poll(every, at(1, 9, 55)) == due_result::run);
        CHECK(every.next == at(1, 10, 0));
        // The clock goes back.
        CHECK(schedule::poll(every, at(1, 7, 0)) == due_result::not_due);
        CHECK(every.next == at(1, 7, 10));

        timed_event daily = of(schedule_kind::daily);
        schedule::arm(daily, at(1, 8, 0));
        CHECK(daily.next == at(1, 9, 0));
        CHECK(schedule::poll(daily, at(1, 9, 0)) == due_result::run);
        CHECK(daily.next == at(2, 9, 0));
        schedule::arm(daily, at(1, 9, 0));
        CHECK(daily.next == at(2, 9, 0));
        // Found two days late, before the time of day: today's run is still to come.
        daily.next = at(1, 9, 0);
        daily.run_missed = false;
        CHECK(schedule::poll(daily, at(3, 8, 0)) == due_result::missed);
        CHECK(daily.next == at(3, 9, 0));

        timed_event weekly = of(schedule_kind::weekly);
        weekly.weekdays = (1u << 2) | (1u << 6); // Wednesday and Sunday
        schedule::arm(weekly, at(1, 8, 0));
        CHECK(weekly.next == at(3, 9, 0));
        CHECK(schedule::poll(weekly, at(3, 9, 0)) == due_result::run);
        CHECK(weekly.next == at(7, 9, 0));
        CHECK(schedule::poll(weekly, at(7, 9, 0)) == due_result::run);
        CHECK(weekly.next == at(10, 9, 0));
        weekly.weekdays = 0;
        CHECK(!schedule::arm(weekly, at(1, 8, 0)));

        timed_event off = of(schedule_kind::daily);
        off.next = at(1, 9, 0);
        CHECK(schedule::poll(off, at(2, 9, 0)) == due_result::not_due);
    }

    void store_tests()
    {
        app_data data;
        data.settings.language = "ja";
        data.settings.dark = false;
        data.settings.show_welcome = true;
        data.settings.layout = "line one\nline \"two\"\\ end\n";
        data.next_id = 8;
        timed_event e;
        e.id = 7;
        e.name = "Чай = tea [event] \\n";
        e.enabled = true;
        e.kind = schedule_kind::weekly;
        e.weekdays = 0x55;
        e.run_command = true;
        e.shell = shell_kind::powershell;
        e.command = "echo \"a\"\r\nC:\\path\\new";
        e.sound = sound_kind::file;
        e.sound_file = "C:\\音\\a.mp3";
        e.volume = 33;
        e.next = 1893456000;
        data.events.push_back(e);

        const app_data back = store::parse(store::serialize(data));
        CHECK(back.settings.language == "ja");
        CHECK(!back.settings.dark);
        CHECK(back.settings.show_welcome);
        // A file from before the introduction existed does not bring it up.
        CHECK(!store::parse("[settings]\nlanguage=de\n").settings.show_welcome);
        CHECK(back.settings.layout == data.settings.layout);
        CHECK(back.next_id == 8);
        CHECK(back.events.size() == 1 && back.events[0] == e);

        // Damaged values are brought into range, and ids made unique.
        const app_data bad = store::parse("[event]\nid=3\nhour=99\nkind=42\nvolume=abc\nmystery=1\n[event]\nid=3\n");
        CHECK(bad.events.size() == 2);
        CHECK(bad.events[0].hour == 23);
        CHECK(bad.events[0].kind == schedule_kind::weekly);
        CHECK(bad.events[0].volume == 80);
        CHECK(bad.events[1].id != 3 && bad.next_id > bad.events[1].id);
        CHECK(store::parse("\xEF\xBB\xBF[settings]\r\nlanguage=de\r\n").settings.language == "de");

        const auto file = std::filesystem::temp_directory_path() / L"time_remainder_test.ini";
        std::filesystem::remove(file);
        app_data loaded;
        CHECK(store::load(file, loaded) == store::load_result::absent);
        CHECK(store::save(file, data));
        CHECK(store::save(file, data));
        CHECK(store::load(file, loaded) == store::load_result::loaded);
        CHECK(loaded.events == data.events);
        std::filesystem::remove(file);
    }

    std::multiset<std::string> placeholders(const char* text)
    {
        std::multiset<std::string> found;

        for (const char* c = text; *c != 0; ++c)
        {
            if (c[0] == '{' && c[1] != 0 && c[2] == '}')
                found.insert(std::string(c, 3));
        }

        return found;
    }

    void i18n_tests()
    {
        using i18n::str;
        const auto folder = std::filesystem::temp_directory_path() / L"time_remainder_lang_test";
        std::filesystem::create_directories(folder);
        std::ofstream(folder / L"uk.lang", std::ios::binary) << "\xEF\xBB\xBF# comment\n_name = Українська\n_locale=uk-UA\ncmd_save = Зберегти\n";
        i18n::load_folder(folder);
        std::filesystem::remove_all(folder);
        CHECK(i18n::language_count() == 8);

        for (std::size_t l = 0; l < i18n::language_count(); ++l)
        {
            for (int s = 0; s < static_cast<int>(str::count); ++s)
            {
                const str key = static_cast<str>(s);
                const char* text = i18n::tr_in(l, key);
                const bool ok = text[0] != 0 && std::strlen(text) < 500 && placeholders(text) == placeholders(i18n::tr_in(0, key));

                if (!ok)
                    std::printf("  language %s, key %s\n", i18n::code(l), i18n::key_name(key));

                CHECK(ok);
            }
        }

        CHECK(i18n::set_language("uk"));
        CHECK(std::strcmp(i18n::tr(str::cmd_save), "Зберегти") == 0);
        CHECK(std::strcmp(i18n::tr(str::cmd_delete), "Delete") == 0);
        CHECK(!i18n::set_language("xx"));
        CHECK(i18n::set_language("ru"));
        CHECK(i18n::format(str::sum_weekly, {"{1}", "x"}) == "{1} в x");
        CHECK(i18n::span_text(0) == "00:00:00");
        CHECK(i18n::span_text(90061) == std::string("1д 01:01:01"));
        CHECK(!i18n::date_time_text(at(1, 9, 0)).empty());
        CHECK(!i18n::weekday_short(0).empty());
        i18n::set_language("en");
        CHECK(i18n::weekday_short(0) == "Mon" && i18n::weekday_short(6) == "Sun");
    }

    // Runs a command and gives back its exit code.
    unsigned long exit_code_of(const timed_event& e)
    {
        command_runner runner;
        const auto result = runner.start(e);

        if (!result.ok)
            return 0xFFFFFFFF;

        for (int i = 0; i < 600; ++i)
        {
            const auto done = runner.collect();

            if (!done.empty())
                return done.front().code;

            Sleep(50);
        }

        return 0xFFFFFFFE;
    }

    void runner_tests()
    {
        timed_event e;
        e.hidden = true;
        e.shell = shell_kind::cmd;
        e.command = "exit /b 7";
        CHECK(exit_code_of(e) == 7);
        e.command = "set \"A=x y\"\nif defined A exit /b 5";
        CHECK(exit_code_of(e) == 5);
        e.shell = shell_kind::powershell;
        e.command = "$a = \"two words\"\nif ($a -eq 'two words') { exit 9 }";
        CHECK(exit_code_of(e) == 9);
        e.shell = shell_kind::direct;
        e.command = "cmd.exe /c exit 3";
        CHECK(exit_code_of(e) == 3);
        e.command = "no_such_program_for_time_remainder.exe";
        CHECK(exit_code_of(e) == 0xFFFFFFFF);
    }

    void write_wav(const std::filesystem::path& file, const audio::pcm_sound& sound)
    {
        std::ofstream out(file, std::ios::binary);
        const auto put32 = [&](std::uint32_t v) { out.write(reinterpret_cast<const char*>(&v), 4); };
        const std::uint32_t data = static_cast<std::uint32_t>(sound.data.size());
        out.write("RIFF", 4);
        put32(36 + 12 + data);
        // A chunk of odd length before the format, which a reader has to step over.
        out.write("WAVEjunk", 8);
        put32(3);
        out.write("abc\0", 4);
        out.write("fmt ", 4);
        put32(16);
        out.write(reinterpret_cast<const char*>(&sound.format), 16);
        out.write("data", 4);
        put32(data);
        out.write(reinterpret_cast<const char*>(sound.data.data()), data);
    }

    // true when the player falls silent within the time.
    bool ends(audio_player& player, int milliseconds)
    {
        for (int waited = 0; waited < milliseconds; waited += 50)
        {
            player.update();

            if (!player.playing())
                return true;

            Sleep(50);
        }

        return false;
    }

    void audio_tests()
    {
        const audio::pcm_sound tone = audio_player::make_tone(sound_kind::beep, 80);
        CHECK(tone.data.size() == 2 * 26460 && tone.format.nSamplesPerSec == 44100);
        const audio::pcm_sound silent = audio_player::make_tone(sound_kind::beep, 0);
        bool quiet = true;

        for (const unsigned char byte : silent.data)
            quiet = quiet && byte == 0;

        CHECK(quiet);

        audio::pcm_sound turned = tone;
        audio::set_volume(turned, 0);
        CHECK(turned.data == silent.data);

        const std::vector<unsigned char> lead = audio::lead_in(tone.format);
        CHECK(lead.size() == std::size_t{44100} * audio::k_lead_in_ms / 1000 * 2);
        bool faint = true;
        bool alive = false;

        for (std::size_t i = 0; i + 1 < lead.size(); i += 2)
        {
            std::int16_t value = 0;
            std::memcpy(&value, &lead[i], 2);
            faint = faint && value >= -1 && value <= 1;
            alive = alive || value != 0;
        }

        CHECK(faint && alive);

        const auto file = std::filesystem::temp_directory_path() / L"time_remainder_tone_音.wav";
        write_wav(file, tone);

        audio::pcm_sound read;
        bool truncated = true;
        std::string error;
        CHECK(audio::read_wav(file, read, truncated, error));
        CHECK(!truncated && read.data == tone.data && read.format.nChannels == 1);
        CHECK(audio::read_with_media_foundation(file, read, truncated, error));
        CHECK(!read.data.empty() && read.format.wBitsPerSample == 16);

        const auto junk = std::filesystem::temp_directory_path() / L"time_remainder_junk.wav";
        std::ofstream(junk, std::ios::binary) << "RIFF\xff\xff\xff\xffWAVEfmt \xff\xff\xff\xff";
        CHECK(!audio::read_wav(junk, read, truncated, error));

        // The rest makes sound, at no volume, and needs a device to make it on.
        if (waveOutGetNumDevs() == 0)
        {
            std::printf("no audio device: playback checks skipped\n");
            return;
        }

        timed_event e;
        e.sound = sound_kind::file;
        e.sound_file = to_utf8(file.wstring());
        e.volume = 0;
        e.repeat = 1;

        // Each way in turn, with the ones before it switched off.
        const struct
        {
            unsigned off;
            const char* backup;
            bool substituted;
        } ways[] = {
            {0, "", false},
            {audio_player::waveout, "WASAPI", false},
            {audio_player::media_foundation, "WAV", false},
            {audio_player::media_foundation | audio_player::waveout, "WAV + WASAPI", false},
            {audio_player::media_foundation | audio_player::wav_reader, "MCI", false},
            {audio_player::waveout | audio_player::wasapi, "MCI", false},
            {audio_player::media_foundation | audio_player::wav_reader | audio_player::mci, "", true},
        };

        for (const auto& way : ways)
        {
            audio_player player;
            player.disable(way.off);
            const audio_player::result result = player.play(e);
            const bool ok = result.played && result.backup == way.backup && result.substituted == way.substituted;

            if (!ok)
                std::printf("  parts off %u: played %d, backup '%s', problem '%s'\n", way.off, result.played, result.backup.c_str(),
                    result.problem.c_str());

            CHECK(ok);
            CHECK(player.playing());
            CHECK(ends(player, 5000));
        }

        // Twice takes about twice as long, and for ever goes on until stopped, whichever way it plays.
        for (const unsigned off : {0u, unsigned{audio_player::waveout},
                 unsigned{audio_player::media_foundation | audio_player::wav_reader}})
        {
            audio_player player;
            player.disable(off);
            e.repeat = 2;
            CHECK(player.play(e).played);
            // MCI has no lead-in: twice the 0.6 s tone is all it plays.
            CHECK(!ends(player, (off & audio_player::wav_reader) != 0 ? 800 : 1500));
            CHECK(ends(player, 4000));
            e.repeat = 0;
            CHECK(player.play(e).played);
            CHECK(!ends(player, 1800));
            player.stop_all();
            CHECK(!player.playing());
        }

        e.repeat = 1;
        audio_player player;
        e.sound_file = "C:\\no\\such\\file.mp3";
        const audio_player::result missing = player.play(e);
        CHECK(missing.played && missing.substituted && !missing.problem.empty());

        player.stop_all();
        player.disable(audio_player::waveout | audio_player::wasapi | audio_player::mci);
        const audio_player::result nothing = player.play(e);
        CHECK(!nothing.played && !nothing.substituted && !player.playing());

        player.disable(0);
        e.sound = sound_kind::chime;
        const audio_player::result built_in = player.play(e);
        CHECK(built_in.played && built_in.backup.empty() && built_in.problem.empty());
        player.stop_all();

        std::filesystem::remove(file);
        std::filesystem::remove(junk);
    }
}

int main()
{
    scheduler_tests();
    store_tests();
    i18n_tests();
    runner_tests();
    audio_tests();
    std::printf("%d checks, %d failed\n", g_checked, g_failed);
    return g_failed == 0 ? 0 : 1;
}
