#pragma once

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <mmsystem.h>

// The separate ways of reading a sound file and of getting sound out of the computer. Each can fail on its own, with
// the reason in error, so that the player can go on to the next.
namespace tr_app::audio
{
    // Uncompressed sound in memory, 8 or 16 bits a sample.
    struct pcm_sound
    {
        WAVEFORMATEX format{};
        std::vector<unsigned char> data;
    };

    // No more than this much of a file is read into memory.
    inline constexpr unsigned k_max_seconds = 300;

    // Reads with Media Foundation: WAV, MP3, WMA, AAC, FLAC and more. Not there on editions of Windows without media
    // features. truncated is set when the file is longer than k_max_seconds.
    [[nodiscard]] bool read_with_media_foundation(const std::filesystem::path& file, pcm_sound& out, bool& truncated,
        std::string& error);
    // Reads a plain PCM WAV file with no help from Windows.
    [[nodiscard]] bool read_wav(const std::filesystem::path& file, pcm_sound& out, bool& truncated, std::string& error);

    // An output that has been idle, a Bluetooth headset above all, loses the first part of what it is given while it
    // wakes up. So every sound is led in by this much of next to nothing, once, and not again when it repeats.
    inline constexpr unsigned k_lead_in_ms = 750;
    // For 16 bit sound a hiss of one step, far too faint to hear, since some devices sleep through pure silence.
    [[nodiscard]] std::vector<unsigned char> lead_in(const WAVEFORMATEX& format);

    // Turns the samples down to a volume of 0 to 100.
    void set_volume(pcm_sound& sound, int volume) noexcept;

    // One sound that is playing. Destroying it stops it.
    class voice
    {
    public:
        voice() = default;
        voice(const voice&) = delete;
        voice& operator=(const voice&) = delete;
        virtual ~voice() = default;

        // Call now and then. false once the sound is over.
        [[nodiscard]] virtual bool update() = 0;
    };

    // times is how often it plays, 0 for until stopped. null when it cannot start.
    [[nodiscard]] std::unique_ptr<voice> play_on_waveout(std::shared_ptr<const pcm_sound> sound, int times, std::string& error);
    // Talks to the audio engine directly, past the older multimedia drivers.
    [[nodiscard]] std::unique_ptr<voice> play_on_wasapi(std::shared_ptr<const pcm_sound> sound, int times, std::string& error);
    // The old Media Control Interface, which also plays MIDI. Gives up if it does not answer within a few seconds.
    [[nodiscard]] std::unique_ptr<voice> play_with_mci(const std::filesystem::path& file, int volume, int times, std::string& error);
}
