#include "audio_backends.hpp"

#include "text.hpp"

#include <audioclient.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mmdeviceapi.h>
#include <wrl/client.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <future>
#include <thread>

namespace tr_app::audio
{
    namespace
    {
        using Microsoft::WRL::ComPtr;

        [[nodiscard]] std::string result_text(const char* what, HRESULT result)
        {
            char out[96]{};
            std::snprintf(out, sizeof(out), "%s 0x%08lX", what, static_cast<unsigned long>(result));
            return out;
        }

        // COM for as long as it is alive. A thread that already has it in another mode keeps that one.
        class com_scope
        {
        public:
            explicit com_scope(DWORD mode) noexcept : m_result(CoInitializeEx(nullptr, mode)) {}
            ~com_scope()
            {
                if (SUCCEEDED(m_result))
                    CoUninitialize();
            }

            com_scope(const com_scope&) = delete;
            com_scope& operator=(const com_scope&) = delete;

        private:
            HRESULT m_result;
        };

        // The libraries are loaded only when first needed, so the program starts where they are missing.
        [[nodiscard]] bool media_foundation_present() noexcept
        {
            static const bool present = LoadLibraryExW(L"mfplat.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32) != nullptr &&
                LoadLibraryExW(L"mfreadwrite.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32) != nullptr;
            return present;
        }

        [[nodiscard]] HRESULT read_samples(const std::filesystem::path& file, pcm_sound& out, bool& truncated)
        {
            constexpr DWORD stream = static_cast<DWORD>(MF_SOURCE_READER_FIRST_AUDIO_STREAM);
            ComPtr<IMFSourceReader> reader;
            HRESULT result = MFCreateSourceReaderFromURL(file.c_str(), nullptr, &reader);

            if (FAILED(result))
                return result;

            (void)reader->SetStreamSelection(static_cast<DWORD>(MF_SOURCE_READER_ALL_STREAMS), FALSE);
            result = reader->SetStreamSelection(stream, TRUE);

            ComPtr<IMFMediaType> native;
            UINT32 channels = 0;

            if (SUCCEEDED(reader->GetNativeMediaType(stream, 0, &native)))
                (void)native->GetUINT32(MF_MT_AUDIO_NUM_CHANNELS, &channels);

            ComPtr<IMFMediaType> wanted;

            if (SUCCEEDED(result))
                result = MFCreateMediaType(&wanted);

            if (FAILED(result))
                return result;

            (void)wanted->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
            (void)wanted->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM);
            (void)wanted->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16);

            // Surround sound is mixed down, which every output takes.
            if (channels > 2)
                (void)wanted->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, 2);

            result = reader->SetCurrentMediaType(stream, nullptr, wanted.Get());
            ComPtr<IMFMediaType> actual;

            if (SUCCEEDED(result))
                result = reader->GetCurrentMediaType(stream, &actual);

            if (FAILED(result))
                return result;

            UINT32 rate = 0;
            (void)actual->GetUINT32(MF_MT_AUDIO_NUM_CHANNELS, &channels);
            (void)actual->GetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, &rate);

            if (channels == 0 || channels > 8 || rate == 0 || rate > 768000)
                return E_UNEXPECTED;

            out.format = {};
            out.format.wFormatTag = WAVE_FORMAT_PCM;
            out.format.nChannels = static_cast<WORD>(channels);
            out.format.nSamplesPerSec = rate;
            out.format.wBitsPerSample = 16;
            out.format.nBlockAlign = static_cast<WORD>(channels * 2);
            out.format.nAvgBytesPerSec = rate * out.format.nBlockAlign;
            out.data.clear();
            const std::size_t most = std::size_t{out.format.nAvgBytesPerSec} * k_max_seconds;

            for (;;)
            {
                DWORD flags = 0;
                ComPtr<IMFSample> sample;
                result = reader->ReadSample(stream, 0, nullptr, &flags, nullptr, &sample);

                if (FAILED(result))
                    return result;

                if (sample != nullptr)
                {
                    ComPtr<IMFMediaBuffer> buffer;
                    BYTE* bytes = nullptr;
                    DWORD length = 0;
                    result = sample->ConvertToContiguousBuffer(&buffer);

                    if (SUCCEEDED(result))
                        result = buffer->Lock(&bytes, nullptr, &length);

                    if (FAILED(result))
                        return result;

                    const std::size_t take = std::min<std::size_t>(length, most - out.data.size());
                    out.data.insert(out.data.end(), bytes, bytes + take);
                    (void)buffer->Unlock();

                    if (take < length)
                    {
                        truncated = true;
                        break;
                    }
                }

                if ((flags & MF_SOURCE_READERF_ERROR) != 0)
                    return E_FAIL;

                if ((flags & MF_SOURCE_READERF_ENDOFSTREAM) != 0)
                    break;
            }

            return out.data.empty() ? E_UNEXPECTED : S_OK;
        }

        class waveout_voice final : public voice
        {
        public:
            explicit waveout_voice(std::shared_ptr<const pcm_sound> sound) : m_sound(std::move(sound)), m_lead(lead_in(m_sound->format)) {}

            ~waveout_voice() override
            {
                if (m_device == nullptr)
                    return;

                waveOutReset(m_device);

                for (WAVEHDR* header : {&m_lead_header, &m_header})
                {
                    if ((header->dwFlags & WHDR_PREPARED) != 0)
                        waveOutUnprepareHeader(m_device, header, sizeof(*header));
                }

                waveOutClose(m_device);
            }

            [[nodiscard]] MMRESULT start(int times) noexcept
            {
                MMRESULT result = waveOutOpen(&m_device, WAVE_MAPPER, &m_sound->format, 0, 0, CALLBACK_NULL);

                if (result != MMSYSERR_NOERROR)
                {
                    m_device = nullptr;
                    return result;
                }

                // Windows only reads the samples.
                m_header.lpData = reinterpret_cast<LPSTR>(const_cast<unsigned char*>(m_sound->data.data()));
                m_header.dwBufferLength = static_cast<DWORD>(m_sound->data.size());
                m_lead_header.lpData = reinterpret_cast<LPSTR>(m_lead.data());
                m_lead_header.dwBufferLength = static_cast<DWORD>(m_lead.size());
                result = waveOutPrepareHeader(m_device, &m_lead_header, sizeof(m_lead_header));

                if (result == MMSYSERR_NOERROR)
                    result = waveOutPrepareHeader(m_device, &m_header, sizeof(m_header));

                if (result != MMSYSERR_NOERROR)
                    return result;

                if (times != 1)
                {
                    m_header.dwFlags |= WHDR_BEGINLOOP | WHDR_ENDLOOP;
                    m_header.dwLoops = times == 0 ? 0xFFFFFFFF : static_cast<DWORD>(times);
                }

                // Held back until both are queued, so that one follows the other without a gap.
                (void)waveOutPause(m_device);
                result = waveOutWrite(m_device, &m_lead_header, sizeof(m_lead_header));

                if (result == MMSYSERR_NOERROR)
                    result = waveOutWrite(m_device, &m_header, sizeof(m_header));

                return result == MMSYSERR_NOERROR ? waveOutRestart(m_device) : result;
            }

            bool update() override { return (m_header.dwFlags & WHDR_DONE) == 0; }

        private:
            std::shared_ptr<const pcm_sound> m_sound;
            std::vector<unsigned char> m_lead;
            HWAVEOUT m_device{nullptr};
            WAVEHDR m_lead_header{};
            WAVEHDR m_header{};
        };

        class wasapi_voice final : public voice
        {
        public:
            // Waits until the thread has the device going, or has given up.
            [[nodiscard]] HRESULT start(std::shared_ptr<const pcm_sound> sound, int times)
            {
                std::promise<HRESULT> started;
                std::future<HRESULT> result = started.get_future();
                m_thread = std::jthread([this, sound = std::move(sound), times, started = std::move(started)](std::stop_token stop) mutable {
                    run(stop, *sound, times, started);
                    m_done = true;
                });
                return result.get();
            }

            bool update() override { return !m_done; }

        private:
            struct stream
            {
                ComPtr<IAudioClient> client;
                ComPtr<IAudioRenderClient> render;
                UINT32 frames{0};

                ~stream()
                {
                    if (client != nullptr)
                        (void)client->Stop();
                }

                [[nodiscard]] HRESULT open(const WAVEFORMATEX& format)
                {
                    ComPtr<IMMDeviceEnumerator> devices;
                    ComPtr<IMMDevice> device;
                    HRESULT result = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&devices));

                    if (SUCCEEDED(result))
                        result = devices->GetDefaultAudioEndpoint(eRender, eConsole, &device);

                    if (SUCCEEDED(result))
                        result = device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr,
                            reinterpret_cast<void**>(client.ReleaseAndGetAddressOf()));

                    // A fifth of a second of buffer, in units of 100 ns. The engine converts the format to its own.
                    if (SUCCEEDED(result))
                        result = client->Initialize(AUDCLNT_SHAREMODE_SHARED,
                            AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY, 2000000, 0, &format, nullptr);

                    if (SUCCEEDED(result))
                        result = client->GetBufferSize(&frames);

                    if (SUCCEEDED(result))
                        result = client->GetService(IID_PPV_ARGS(&render));

                    if (SUCCEEDED(result))
                        result = client->Start();

                    return result;
                }
            };

            void run(const std::stop_token& stop, const pcm_sound& sound, int times, std::promise<HRESULT>& started)
            {
                const com_scope com(COINIT_MULTITHREADED);
                auto out = std::make_unique<stream>();
                HRESULT result = out->open(sound.format);
                started.set_value(result);

                if (FAILED(result))
                    return;

                const std::size_t block = sound.format.nBlockAlign;
                const std::size_t total = sound.data.size() / block;
                const std::vector<unsigned char> lead = lead_in(sound.format);
                // How much of the lead-in has gone, then where the sound itself is.
                std::size_t led = 0;
                std::size_t at = 0;
                int played = 0;
                int retries = 0;
                bool filled = total == 0;

                while (!stop.stop_requested())
                {
                    UINT32 waiting = 0;
                    result = out->client->GetCurrentPadding(&waiting);

                    if (SUCCEEDED(result) && filled && waiting == 0)
                        return;

                    if (SUCCEEDED(result) && !filled && waiting < out->frames)
                    {
                        const bool leading = led < lead.size() / block;
                        const std::size_t count =
                            std::min<std::size_t>(out->frames - waiting, leading ? lead.size() / block - led : total - at);
                        BYTE* target = nullptr;
                        result = out->render->GetBuffer(static_cast<UINT32>(count), &target);

                        if (SUCCEEDED(result))
                        {
                            const unsigned char* source = leading ? lead.data() + led * block : sound.data.data() + at * block;
                            std::memcpy(target, source, count * block);
                            result = out->render->ReleaseBuffer(static_cast<UINT32>(count), 0);
                            (leading ? led : at) += count;

                            if (at == total)
                            {
                                at = 0;
                                filled = times != 0 && ++played >= times;
                            }
                        }
                    }

                    if (FAILED(result))
                    {
                        // The device went away, as when headphones are pulled out. The default one is tried again.
                        if (++retries > 5)
                            return;

                        Sleep(500);
                        out = std::make_unique<stream>();

                        if (FAILED(out->open(sound.format)))
                            continue;
                    }

                    Sleep(10);
                }
            }

            std::atomic<bool> m_done{false};
            // Last, so that it stops before the rest goes.
            std::jthread m_thread;
        };

        [[nodiscard]] std::string mci_error(MCIERROR code)
        {
            wchar_t text[256]{};

            if (!mciGetErrorStringW(code, text, 256))
                return "MCI " + std::to_string(code);

            return to_utf8(text);
        }

        [[nodiscard]] MCIERROR mci_send(const std::wstring& command) noexcept
        {
            return mciSendStringW(command.c_str(), nullptr, 0, nullptr);
        }

        // MCI loads old drivers and codecs, and one of those can stall. So each sound has a thread of its own for it,
        // which the rest of the program waits on only so long and never joins.
        constexpr std::chrono::seconds k_mci_patience{5};

        // How many threads were given up on and have not come back. While there are any, MCI is left alone.
        std::atomic<int> g_mci_stalled{0};

        struct mci_shared
        {
            std::atomic<bool> stop{false};
            std::atomic<bool> done{false};
            // Set by whichever comes first: the thread with its answer, or the caller losing patience.
            std::atomic<bool> answered{false};
        };

        // All the commands for one device come from the thread that opened it.
        void run_mci(const std::shared_ptr<mci_shared>& shared, const std::wstring& path, int volume, int times,
            std::promise<std::string> started)
        {
            static std::atomic<unsigned> serial{0};
            const std::wstring alias = L"tr_voice" + std::to_wstring(++serial);

            // The mpegvideo device plays most formats and can set the volume. The default one is the fallback.
            MCIERROR failed = mci_send(L"open \"" + path + L"\" type mpegvideo alias " + alias);

            if (failed != 0)
                failed = mci_send(L"open \"" + path + L"\" alias " + alias);

            const bool open = failed == 0;

            if (open && !shared->stop)
            {
                // Not every device can do this, and then it plays at full volume.
                (void)mci_send(L"setaudio " + alias + L" volume to " + std::to_wstring(std::clamp(volume, 0, 100) * 10));
                failed = mci_send(L"play " + alias + L" from 0");
            }

            if (shared->answered.exchange(true))
                --g_mci_stalled;

            started.set_value(failed == 0 ? std::string() : mci_error(failed));
            // Plays still to come after this one. -1 for no end.
            int left = times == 0 ? -1 : times - 1;

            while (failed == 0 && !shared->stop)
            {
                MSG message;

                while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE))
                    DispatchMessageW(&message);

                wchar_t mode[32]{};

                if (mciSendStringW((L"status " + alias + L" mode").c_str(), mode, 32, nullptr) != 0)
                    break;

                if (std::wcscmp(mode, L"stopped") == 0)
                {
                    if (left == 0)
                        break;

                    if (left > 0)
                        --left;

                    failed = mci_send(L"play " + alias + L" from 0");
                }

                Sleep(50);
            }

            if (open)
                (void)mci_send(L"close " + alias);

            shared->done = true;
        }

        class mci_voice final : public voice
        {
        public:
            explicit mci_voice(std::shared_ptr<mci_shared> shared) noexcept : m_shared(std::move(shared)) {}
            // The thread sees this within a moment and closes the device.
            ~mci_voice() override { m_shared->stop = true; }

            bool update() override { return !m_shared->done; }

        private:
            std::shared_ptr<mci_shared> m_shared;
        };
    }

    bool read_with_media_foundation(const std::filesystem::path& file, pcm_sound& out, bool& truncated, std::string& error)
    {
        truncated = false;

        if (!media_foundation_present())
        {
            error = "not installed";
            return false;
        }

        const com_scope com(COINIT_APARTMENTTHREADED);
        HRESULT result = MFStartup(MF_VERSION, MFSTARTUP_LITE);

        if (FAILED(result))
        {
            error = result_text("startup", result);
            return false;
        }

        result = read_samples(file, out, truncated);
        (void)MFShutdown();

        if (FAILED(result))
            error = result_text("read", result);

        return SUCCEEDED(result);
    }

    bool read_wav(const std::filesystem::path& file, pcm_sound& out, bool& truncated, std::string& error)
    {
        truncated = false;
        error = "not a PCM WAV file";
        std::ifstream in(file, std::ios::binary);
        char head[12]{};

        if (!in.read(head, 12) || std::memcmp(head, "RIFF", 4) != 0 || std::memcmp(head + 8, "WAVE", 4) != 0)
            return false;

        bool described = false;
        char chunk[8]{};

        while (in.read(chunk, 8))
        {
            std::uint32_t size = 0;
            std::memcpy(&size, chunk + 4, 4);
            // Chunks are padded to an even length.
            const std::streamoff next = static_cast<std::streamoff>(in.tellg()) + size + (size & 1);

            if (std::memcmp(chunk, "fmt ", 4) == 0 && size >= 16)
            {
                unsigned char raw[40]{};

                if (!in.read(reinterpret_cast<char*>(raw), std::min<std::uint32_t>(size, sizeof(raw))))
                    return false;

                std::memcpy(&out.format, raw, 16);
                out.format.cbSize = 0;

                // The long form names the real format at the start of its identifier.
                if (out.format.wFormatTag == WAVE_FORMAT_EXTENSIBLE && size >= 40)
                    std::memcpy(&out.format.wFormatTag, raw + 24, 2);

                const WAVEFORMATEX& f = out.format;

                if (f.wFormatTag != WAVE_FORMAT_PCM || (f.wBitsPerSample != 8 && f.wBitsPerSample != 16) || f.nChannels == 0 ||
                    f.nChannels > 8 || f.nSamplesPerSec == 0 || f.nSamplesPerSec > 768000 ||
                    f.nBlockAlign != f.nChannels * f.wBitsPerSample / 8)
                    return false;

                out.format.nAvgBytesPerSec = f.nSamplesPerSec * f.nBlockAlign;
                described = true;
            }
            else if (std::memcmp(chunk, "data", 4) == 0 && described)
            {
                const std::size_t most = std::size_t{out.format.nAvgBytesPerSec} * k_max_seconds;
                std::size_t length = std::min<std::size_t>(size, most);
                truncated = size > most;
                out.data.resize(length);
                in.read(reinterpret_cast<char*>(out.data.data()), static_cast<std::streamsize>(length));
                // A file cut short plays as far as it goes, in whole samples.
                length = static_cast<std::size_t>(in.gcount());
                out.data.resize(length - length % out.format.nBlockAlign);

                if (out.data.empty())
                    return false;

                error.clear();
                return true;
            }

            in.clear();

            if (!in.seekg(next))
                return false;
        }

        return false;
    }

    std::vector<unsigned char> lead_in(const WAVEFORMATEX& format)
    {
        const std::size_t frames = std::size_t{format.nSamplesPerSec} * k_lead_in_ms / 1000;
        // 8 bit sound is silent at 128, and one step of it can be heard, so it stays silent.
        std::vector<unsigned char> out(frames * format.nBlockAlign, format.wBitsPerSample == 8 ? 128 : 0);

        if (format.wBitsPerSample == 16)
        {
            std::uint32_t random = 0x2545F491;

            for (std::size_t i = 0; i + 1 < out.size(); i += 2)
            {
                random ^= random << 13;
                random ^= random >> 17;
                random ^= random << 5;
                const std::int16_t value = static_cast<std::int16_t>((random & 1) != 0 ? 1 : -1);
                std::memcpy(&out[i], &value, 2);
            }
        }

        return out;
    }

    void set_volume(pcm_sound& sound, int volume) noexcept
    {
        volume = std::clamp(volume, 0, 100);

        if (volume == 100)
            return;

        if (sound.format.wBitsPerSample == 8)
        {
            // 8 bit sound is silent at 128.
            for (unsigned char& s : sound.data)
                s = static_cast<unsigned char>(128 + (s - 128) * volume / 100);

            return;
        }

        for (std::size_t i = 0; i + 1 < sound.data.size(); i += 2)
        {
            std::int16_t value = 0;
            std::memcpy(&value, &sound.data[i], 2);
            value = static_cast<std::int16_t>(value * volume / 100);
            std::memcpy(&sound.data[i], &value, 2);
        }
    }

    std::unique_ptr<voice> play_on_waveout(std::shared_ptr<const pcm_sound> sound, int times, std::string& error)
    {
        auto out = std::make_unique<waveout_voice>(std::move(sound));

        if (const MMRESULT result = out->start(times); result != MMSYSERR_NOERROR)
        {
            wchar_t text[MAXERRORLENGTH]{};

            if (waveOutGetErrorTextW(result, text, MAXERRORLENGTH) == MMSYSERR_NOERROR)
                error = to_utf8(text);
            else
                error = std::to_string(result);

            return nullptr;
        }

        return out;
    }

    std::unique_ptr<voice> play_on_wasapi(std::shared_ptr<const pcm_sound> sound, int times, std::string& error)
    {
        auto out = std::make_unique<wasapi_voice>();

        if (const HRESULT result = out->start(std::move(sound), times); FAILED(result))
        {
            error = result_text("open", result);
            return nullptr;
        }

        return out;
    }

    std::unique_ptr<voice> play_with_mci(const std::filesystem::path& file, int volume, int times, std::string& error)
    {
        const std::wstring path = file.wstring();

        // The path goes inside quotes in a command string, so it must not hold one.
        if (path.find(L'"') != std::wstring::npos)
        {
            error = system_error_text(ERROR_INVALID_NAME);
            return nullptr;
        }

        if (g_mci_stalled > 0)
        {
            error = "not responding";
            return nullptr;
        }

        auto shared = std::make_shared<mci_shared>();
        std::promise<std::string> started;
        std::future<std::string> answer = started.get_future();
        std::thread(run_mci, shared, path, volume, times, std::move(started)).detach();

        if (answer.wait_for(k_mci_patience) != std::future_status::ready)
        {
            shared->stop = true;
            ++g_mci_stalled;

            // The answer may have come in this very moment.
            if (shared->answered.exchange(true))
                --g_mci_stalled;

            error = "not responding";
            return nullptr;
        }

        error = answer.get();

        if (!error.empty())
            return nullptr;

        return std::make_unique<mci_voice>(std::move(shared));
    }
}
