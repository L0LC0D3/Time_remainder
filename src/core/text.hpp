#pragma once

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <string>
#include <string_view>

namespace tr_app
{
    [[nodiscard]] inline std::wstring to_wide(std::string_view text)
    {
        if (text.empty())
            return {};

        const int length = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
        std::wstring out(static_cast<std::size_t>(length), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(), length);
        return out;
    }

    [[nodiscard]] inline std::string to_utf8(std::wstring_view text)
    {
        if (text.empty())
            return {};

        const int length = WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
        std::string out(static_cast<std::size_t>(length), '\0');
        WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(), length, nullptr, nullptr);
        return out;
    }

    // At most this many bytes, cut between characters.
    [[nodiscard]] inline std::string clipped(const std::string& text, std::size_t bytes)
    {
        if (text.size() <= bytes)
            return text;

        std::size_t end = bytes;

        while (end > 0 && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80)
            --end;

        return text.substr(0, end) + "…";
    }

    // What Windows says about an error number, in the language of the system.
    [[nodiscard]] inline std::string system_error_text(DWORD code)
    {
        wchar_t buffer[256]{};
        DWORD length = FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, code, 0, buffer, 256, nullptr);

        while (length > 0 && (buffer[length - 1] == L'\r' || buffer[length - 1] == L'\n' || buffer[length - 1] == L' '))
            --length;

        return to_utf8({buffer, length}) + " (" + std::to_string(code) + ")";
    }
}
