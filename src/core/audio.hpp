#pragma once

#include "audio_backends.hpp"
#include "model.hpp"

#include <memory>
#include <string>
#include <vector>

namespace tr_app
{
    // Plays the sounds of events, and tries one way after another so that a timer is heard even when part of the sound
    // system is broken:
    //
    //   a file       read by Media Foundation, else as plain WAV, and sent to waveOut, else WASAPI
    //                else played by MCI
    //                else a built-in tone in its place
    //   a tone       waveOut, else WASAPI
    //   all failed   the Windows warning sound, and the caller is told so it can get attention another way
    //
    // Use it from one thread, and call update now and then.
    class audio_player
    {
    public:
        // The parts that can be switched off, for tests.
        enum part : unsigned
        {
            media_foundation = 1,
            wav_reader = 2,
            waveout = 4,
            wasapi = 8,
            mci = 16
        };

        struct result
        {
            // A sound of ours is playing.
            bool played{false};
            // It is a built-in tone, because the file would not play.
            bool substituted{false};
            // The way that was used when it was not the first choice, such as "WASAPI". Empty otherwise.
            std::string backup;
            // What failed on the way, for the history.
            std::string problem;
        };

        audio_player() = default;
        audio_player(const audio_player&) = delete;
        audio_player& operator=(const audio_player&) = delete;

        [[nodiscard]] result play(const timed_event& event);
        // Repeats what has to repeat and drops what has ended.
        void update();
        void stop_all() noexcept { m_voices.clear(); }
        [[nodiscard]] bool playing() const noexcept { return !m_voices.empty(); }
        void disable(unsigned parts) noexcept { m_disabled = parts; }

        // A built-in tone, once, at a volume of 0 to 100.
        [[nodiscard]] static audio::pcm_sound make_tone(sound_kind kind, int volume);

    private:
        [[nodiscard]] bool usable(part which) const noexcept { return (m_disabled & which) == 0; }
        // Sends sound to the first output that takes it.
        [[nodiscard]] bool send(const std::shared_ptr<const audio::pcm_sound>& sound, int times, result& out);
        [[nodiscard]] bool play_file(const timed_event& event, result& out);
        void keep(std::unique_ptr<audio::voice> voice);

        std::vector<std::unique_ptr<audio::voice>> m_voices;
        unsigned m_disabled{0};
    };
}
