#include "runner.hpp"

#include "text.hpp"

namespace tr_app
{
    namespace
    {
        constexpr std::size_t k_max_watched = 256;

        // One argument quoted the way programs split their command line.
        [[nodiscard]] std::wstring quoted(const std::wstring& argument)
        {
            std::wstring out = L"\"";
            std::size_t slashes = 0;

            for (const wchar_t c : argument)
            {
                if (c == L'\\')
                {
                    ++slashes;
                }
                else
                {
                    // Backslashes before a quote are doubled, and the quote gets one of its own.
                    if (c == L'"')
                        out.append(slashes + 1, L'\\');

                    slashes = 0;
                }

                out += c;
            }

            out.append(slashes, L'\\');
            out += L'"';
            return out;
        }

        [[nodiscard]] std::wstring joined_lines(const std::wstring& text, const wchar_t* between)
        {
            std::wstring out;
            std::size_t begin = 0;

            while (begin <= text.size())
            {
                std::size_t end = text.find_first_of(L"\r\n", begin);

                if (end == std::wstring::npos)
                    end = text.size();

                const std::wstring line = text.substr(begin, end - begin);

                if (line.find_first_not_of(L" \t") != std::wstring::npos)
                {
                    if (!out.empty())
                        out += between;

                    out += line;
                }

                begin = end + 1;
            }

            return out;
        }

        [[nodiscard]] std::wstring system_folder()
        {
            wchar_t path[MAX_PATH]{};
            GetSystemDirectoryW(path, MAX_PATH);
            return path;
        }

        [[nodiscard]] std::wstring expanded(const std::wstring& text)
        {
            const DWORD needed = ExpandEnvironmentStringsW(text.c_str(), nullptr, 0);

            if (needed == 0)
                return text;

            std::wstring out(needed, L'\0');
            ExpandEnvironmentStringsW(text.c_str(), out.data(), needed);
            out.resize(needed - 1);
            return out;
        }
    }

    command_runner::~command_runner()
    {
        for (const child& c : m_children)
            CloseHandle(c.process);
    }

    void command_runner::build_command_line(const timed_event& event, std::wstring& program, std::wstring& line)
    {
        const std::wstring command = to_wide(event.command);

        switch (event.shell)
        {
        case shell_kind::cmd:
            program = system_folder() + L"\\cmd.exe";
            // With /s, cmd takes off the outer quotes and runs the rest as typed.
            line = quoted(program) + L" /d /s /c \"" + joined_lines(command, L" & ") + L"\"";
            break;

        case shell_kind::powershell:
            program = system_folder() + L"\\WindowsPowerShell\\v1.0\\powershell.exe";
            line = quoted(program) + L" -NoProfile -Command " + quoted(command);
            break;

        default:
            program.clear();
            line = joined_lines(command, L" ");
            break;
        }
    }

    command_runner::started command_runner::start(const timed_event& event)
    {
        std::wstring program;
        std::wstring line;
        build_command_line(event, program, line);

        std::wstring folder = expanded(to_wide(event.work_dir));

        if (folder.empty())
            folder = expanded(L"%USERPROFILE%");

        STARTUPINFOW startup{sizeof(startup)};
        startup.dwFlags = STARTF_USESHOWWINDOW;
        startup.wShowWindow = static_cast<WORD>(event.hidden ? SW_HIDE : SW_SHOWNORMAL);
        PROCESS_INFORMATION process{};
        const DWORD flags = event.hidden ? CREATE_NO_WINDOW : CREATE_NEW_CONSOLE;

        started result;

        if (!CreateProcessW(program.empty() ? nullptr : program.c_str(), line.data(), nullptr, nullptr, FALSE, flags, nullptr,
                folder.c_str(), &startup, &process))
        {
            result.error = system_error_text(GetLastError());
            return result;
        }

        CloseHandle(process.hThread);
        result.ok = true;
        result.process_id = process.dwProcessId;

        if (m_children.size() < k_max_watched)
            m_children.push_back({process.hProcess, event.name});
        else
            CloseHandle(process.hProcess);

        return result;
    }

    std::vector<command_runner::finished> command_runner::collect()
    {
        std::vector<finished> done;

        for (std::size_t i = 0; i < m_children.size();)
        {
            if (WaitForSingleObject(m_children[i].process, 0) != WAIT_OBJECT_0)
            {
                ++i;
                continue;
            }

            DWORD code = 0;
            GetExitCodeProcess(m_children[i].process, &code);
            CloseHandle(m_children[i].process);
            done.push_back({m_children[i].name, code});
            m_children.erase(m_children.begin() + static_cast<std::ptrdiff_t>(i));
        }

        return done;
    }
}
