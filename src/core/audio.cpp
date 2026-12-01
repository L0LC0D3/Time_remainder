#include "audio.hpp"

#include "text.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace tr_app
{
    namespace
    {
        constexpr int k_rate = 44100;
        constexpr std::size_t k_max_voices = 8;
        constexpr double k_two_pi = 6.283185307179586;

        struct note
        {
            double start;
            double length;
            double frequency;
            // How fast it dies away. 0 holds it level.
            double decay;
        };

        void add_note(std::vector<double>& samples, const note& n)
        {
            const std::size_t first = static_cast<std::size_t>(n.start * k_rate);
            const std::size_t count = static_cast<std::size_t>(n.length * k_rate);

            for (std::size_t i = 0; i < count && first + i < samples.size(); ++i)
            {
                const double t = static_cast<double>(i) / k_rate;
                // Short ramps at both ends keep the note from clicking.
                const double ramp = std::min({1.0, t / 0.005, (n.length - t) / 0.01});
                const double wave = std::sin(k_two_pi * n.frequency * t) + 0.25 * std::sin(k_two_pi * n.frequency * 2.0 * t);
                samples[first + i] += 0.6 * wave * std::max(ramp, 0.0) * std::exp(-n.decay * t);
            }
        }

        void add_problem(std::string& problem, const char* part, const std::string& error)
        {
            if (!problem.empty())
                problem += "; ";

            problem += std::string(part) + ": " + error;
        }

        void add_backup(std::string& backup, const char* part)
        {
            if (!backup.empty())
                backup += " + ";

            backup += part;
        }
    }

    audio::pcm_sound audio_player::make_tone(sound_kind kind, int volume)
    {
        std::vector<note> notes;
        double length = 1.0;

        switch (kind)
        {
        case sound_kind::beep:
            notes = {{0.0, 0.25, 880.0, 0.0}};
            length = 0.6;
            break;

        case sound_kind::alarm:
            for (int i = 0; i < 4; ++i)
                notes.push_back({i * 0.2, 0.12, 1046.5, 0.0});

            length = 1.2;
            break;

        case sound_kind::bell:
            notes = {{0.0, 1.6, 523.25, 3.0}, {0.0, 1.6, 1318.5, 5.0}, {0.0, 1.2, 1975.5, 7.0}};
            length = 1.8;
            break;

        default:
            notes = {{0.0, 0.7, 659.25, 4.0}, {0.22, 0.7, 830.6, 4.0}, {0.44, 1.0, 987.77, 3.5}};
            length = 1.6;
            break;
        }

        std::vector<double> samples(static_cast<std::size_t>(length * k_rate), 0.0);

        for (const note& n : notes)
            add_note(samples, n);

        double peak = 0.001;

        for (const double s : samples)
            peak = std::max(peak, std::abs(s));

        const double gain = 0.85 * 32767.0 * std::clamp(volume, 0, 100) / 100.0 / peak;
        audio::pcm_sound out;
        out.format.wFormatTag = WAVE_FORMAT_PCM;
        out.format.nChannels = 1;
        out.format.nSamplesPerSec = k_rate;
        out.format.wBitsPerSample = 16;
        out.format.nBlockAlign = 2;
        out.format.nAvgBytesPerSec = k_rate * 2;
        out.data.resize(samples.size() * 2);

        for (std::size_t i = 0; i < samples.size(); ++i)
        {
            const std::int16_t value = static_cast<std::int16_t>(std::lround(samples[i] * gain));
            std::memcpy(&out.data[i * 2], &value, 2);
        }

        return out;
    }

    void audio_player::keep(std::unique_ptr<audio::voice> voice)
    {
        if (m_voices.size() >= k_max_voices)
            m_voices.erase(m_voices.begin());

        m_voices.push_back(std::move(voice));
    }

    bool audio_player::send(const std::shared_ptr<const audio::pcm_sound>& sound, int times, result& out)
    {
        std::string error;

        if (usable(waveout))
        {
            if (auto voice = audio::play_on_waveout(sound, times, error))
            {
                keep(std::move(voice));
                return true;
            }

            add_problem(out.problem, "waveOut", error);
        }

        if (usable(wasapi))
        {
            if (auto voice = audio::play_on_wasapi(sound, times, error))
            {
                keep(std::move(voice));
                add_backup(out.backup, "WASAPI");
                return true;
            }

            add_problem(out.problem, "WASAPI", error);
        }

        return false;
    }

    bool audio_player::play_file(const timed_event& event, result& out)
    {
        const std::filesystem::path file = to_wide(event.sound_file);
        const DWORD attributes = file.empty() ? INVALID_FILE_ATTRIBUTES : GetFileAttributesW(file.c_str());

        if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0)
        {
            add_problem(out.problem, "file", system_error_text(ERROR_FILE_NOT_FOUND));
            return false;
        }

        auto sound = std::make_shared<audio::pcm_sound>();
        std::string error;
        bool truncated = false;
        bool read = false;
        const char* reader = nullptr;

        if (usable(media_foundation))
        {
            read = audio::read_with_media_foundation(file, *sound, truncated, error);

            if (!read)
                add_problem(out.problem, "Media Foundation", error);
        }

        if (!read && usable(wav_reader))
        {
            read = audio::read_wav(file, *sound, truncated, error);
            reader = "WAV";

            if (!read)
                add_problem(out.problem, "WAV", error);
        }

        if (read)
            audio::set_volume(*sound, event.volume);

        const auto from_memory = [&] {
            const std::string before = out.backup;

            if (reader != nullptr)
                add_backup(out.backup, reader);

            if (send(sound, event.repeat, out))
                return true;

            out.backup = before;
            return false;
        };

        // A file too long to hold in memory goes to MCI first, which plays all of it.
        if (read && !truncated && from_memory())
            return true;

        if (usable(mci))
        {
            if (auto voice = audio::play_with_mci(file, event.volume, event.repeat, error))
            {
                keep(std::move(voice));
                add_backup(out.backup, "MCI");
                return true;
            }

            add_problem(out.problem, "MCI", error);
        }

        // The start of a long file is better than nothing.
        return read && truncated && from_memory();
    }

    audio_player::result audio_player::play(const timed_event& event)
    {
        result out;
        sound_kind tone = event.sound;

        if (event.sound == sound_kind::file)
        {
            if (play_file(event, out))
            {
                out.played = true;
                return out;
            }

            out.substituted = true;
            tone = sound_kind::alarm;
        }

        const auto sound = std::make_shared<const audio::pcm_sound>(make_tone(tone, event.volume));
        out.played = send(sound, event.repeat, out);

        // The last resort is the sound Windows makes for a warning, which needs none of the above.
        if (!out.played)
        {
            out.substituted = false;
            MessageBeep(MB_ICONEXCLAMATION);
        }

        return out;
    }

    void audio_player::update()
    {
        std::erase_if(m_voices, [](const std::unique_ptr<audio::voice>& voice) { return !voice->update(); });
    }
}
