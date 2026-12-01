#include "app.hpp"
#include "core/i18n.hpp"

#include <shellapi.h>
#include <shlobj.h>

#include <cwchar>
#include <cwctype>
#include <filesystem>
#include <memory>
#include <string>

namespace
{
    namespace fs = std::filesystem;

    [[nodiscard]] fs::path exe_folder()
    {
        std::wstring path(32768, L'\0');
        path.resize(GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size())));
        return fs::path(path).parent_path();
    }

    [[nodiscard]] bool writable(const fs::path& folder)
    {
        const fs::path probe = folder / L"time_remainder.probe";
        const HANDLE file = CreateFileW(probe.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
            FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr);

        if (file == INVALID_HANDLE_VALUE)
            return false;

        CloseHandle(file);
        return true;
    }

    // Beside the program when that folder can be written, so the whole thing can be carried about. Otherwise in AppData.
    [[nodiscard]] fs::path default_data_folder()
    {
        const fs::path beside = exe_folder();

        if (writable(beside))
            return beside;

        PWSTR roaming = nullptr;
        fs::path folder = beside;

        if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, KF_FLAG_CREATE, nullptr, &roaming)))
            folder = fs::path(roaming) / L"TimeRemainder";

        CoTaskMemFree(roaming);
        return folder;
    }

    [[nodiscard]] tr_app::launch_options read_options()
    {
        tr_app::launch_options options;
        int count = 0;
        wchar_t** arguments = CommandLineToArgvW(GetCommandLineW(), &count);

        for (int i = 1; arguments != nullptr && i < count; ++i)
        {
            if (std::wcscmp(arguments[i], L"--minimized") == 0)
                options.minimized = true;
            else if (std::wcscmp(arguments[i], L"--data") == 0 && i + 1 < count)
            {
                std::error_code error;
                options.data_folder = fs::absolute(arguments[++i], error);
                options.custom_folder = !options.data_folder.empty();
            }
        }

        LocalFree(arguments);

        if (options.data_folder.empty())
            options.data_folder = default_data_folder();

        return options;
    }
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int)
{
    // DLLs are only looked for in the system folder, so one planted beside the program is not picked up.
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);

    const tr_app::launch_options options = read_options();
    std::error_code error;
    fs::create_directories(options.data_folder, error);

    // One instance for each data folder, so two never run the same events.
    std::wstring key = options.data_folder.lexically_normal().wstring();

    for (wchar_t& c : key)
        c = static_cast<wchar_t>(std::towlower(c));

    const std::wstring tag = std::to_wstring(std::hash<std::wstring>{}(key));
    const std::wstring window_class = L"TimeRemainder_" + tag;
    const HANDLE instance_lock = CreateMutexW(nullptr, FALSE, (L"Local\\TimeRemainder_" + tag).c_str());

    if (instance_lock != nullptr && GetLastError() == ERROR_ALREADY_EXISTS)
    {
        if (const HWND other = FindWindowW(window_class.c_str(), nullptr))
        {
            DWORD process = 0;
            GetWindowThreadProcessId(other, &process);
            AllowSetForegroundWindow(process);
            PostMessageW(other, tr_app::application::k_command_message, static_cast<WPARAM>(tr_app::command::show_window), 0);
        }

        CloseHandle(instance_lock);
        return 0;
    }

    tr_app::i18n::load_folder(exe_folder() / L"lang");

    // The panels are large, so the application does not live on the stack.
    auto app = std::make_unique<tr_app::application>();
    int result = 1;

    if (app->create(instance, options, window_class.c_str()))
        result = app->run();
    else
        MessageBoxW(nullptr, L"The window could not be created.", L"Time Remainder", MB_ICONERROR);

    if (instance_lock != nullptr)
        CloseHandle(instance_lock);

    return result;
}
