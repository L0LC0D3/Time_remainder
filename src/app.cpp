#include "app.hpp"

#include "core/i18n.hpp"
#include "core/scheduler.hpp"
#include "core/store.hpp"
#include "core/text.hpp"
#include "version.hpp"

#include <chrome/app_icon.hpp>
#include <chrome/modal_dialog.hpp>
#include <chrome/toast.hpp>

#include <commdlg.h>
#include <windowsx.h>

#include <algorithm>
#include <cstdio>
#include <ctime>
#include <fstream>

namespace tr_app
{
    using i18n::str;

    namespace
    {
        constexpr UINT k_tray_message = WM_APP + 2;
        constexpr UINT_PTR k_timer = 1;
        constexpr wchar_t k_run_key[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
        constexpr wchar_t k_run_value[] = L"TimeRemainder";
        // The size of the window inside its frame at first, and the least it can be, at 96 dpi.
        constexpr int k_width = 400;
        constexpr int k_height = 660;
        constexpr int k_min_width = 360;
        constexpr int k_min_height = 480;
        constexpr int k_dialog_width = 330;
        // More cards than this do not fit the surface the list is drawn on.
        constexpr std::size_t k_max_timers = 150;

        // The outer size of a window with a client area of a size at 96 dpi.
        [[nodiscard]] SIZE outer_size(int width, int height, UINT dpi) noexcept
        {
            RECT frame{0, 0, MulDiv(width, static_cast<int>(dpi), 96), MulDiv(height, static_cast<int>(dpi), 96)};
            AdjustWindowRectExForDpi(&frame, WS_OVERLAPPEDWINDOW, FALSE, 0, dpi);
            return {frame.right - frame.left, frame.bottom - frame.top};
        }

        [[nodiscard]] std::int64_t now() noexcept { return std::time(nullptr); }

        // Why an event cannot be saved or tried, or str::count when it can.
        [[nodiscard]] str check_actions(const timed_event& e)
        {
            if (e.run_command && e.command.find_first_not_of(" \t\r\n") == std::string::npos)
                return str::err_command;

            if (e.play_sound && e.sound == sound_kind::file)
            {
                const DWORD attributes = e.sound_file.empty() ? INVALID_FILE_ATTRIBUTES : GetFileAttributesW(to_wide(e.sound_file).c_str());

                if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0)
                    return str::err_sound_file;
            }

            return str::count;
        }

        [[nodiscard]] str check_timing(const timed_event& e)
        {
            if (e.kind == schedule_kind::once && schedule::local_moment(e.year, e.month, e.day, e.hour, e.minute, e.second) == 0)
                return str::err_date;

            if ((e.kind == schedule_kind::countdown || e.kind == schedule_kind::interval) && schedule::span_seconds(e) <= 0)
                return str::err_span;

            if (e.kind == schedule_kind::weekly && e.weekdays == 0)
                return str::err_days;

            return str::count;
        }

        [[nodiscard]] std::wstring exe_path()
        {
            std::wstring path(32768, L'\0');
            path.resize(GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size())));
            return path;
        }

        template <std::size_t N>
        void copy_wide(wchar_t (&target)[N], const std::string& text)
        {
            const std::wstring wide = to_wide(text);
            std::size_t length = std::min(wide.size(), N - 1);

            if (length > 0 && IS_HIGH_SURROGATE(wide[length - 1]))
                --length;

            wide.copy(target, length);
            target[length] = L'\0';
        }
    }

    bool application::create(HINSTANCE instance, const launch_options& options, const wchar_t* window_class)
    {
        m_instance = instance;
        m_options = options;
        m_file = options.data_folder / L"time_remainder.ini";
        const store::load_result loaded = store::load(m_file, m_data);
        m_read_only = loaded == store::load_result::failed;

        // No data file means the program has never run here.
        if (loaded == store::load_result::absent)
            m_data.settings.show_welcome = true;

        if (m_data.settings.language.empty() || !i18n::set_language(m_data.settings.language))
        {
            m_data.settings.language = i18n::system_language();
            i18n::set_language(m_data.settings.language);
        }

        WNDCLASSEXW main_class{sizeof(main_class)};
        main_class.lpfnWndProc = &application::window_proc;
        main_class.hInstance = instance;
        main_class.hIcon = chrome::app_icon_big();
        main_class.hIconSm = chrome::app_icon_small();
        main_class.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        main_class.lpszClassName = window_class;

        if (RegisterClassExW(&main_class) == 0 || !chrome::dock_host::register_classes(instance))
            return false;

        const UINT dpi = GetDpiForSystem();
        SIZE size = outer_size(k_width, k_height, dpi);
        RECT work{};

        // A tall window on a short screen is cut to fit.
        if (SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0))
            size.cy = std::min<LONG>(size.cy, work.bottom - work.top);

        m_window = CreateWindowExW(0, window_class, L"Time Remainder", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, CW_USEDEFAULT,
            CW_USEDEFAULT, size.cx, size.cy, nullptr, nullptr, instance, this);

        if (m_window == nullptr || !m_host.create(m_window, instance))
            return false;

        // One panel with no tab over it fills the window.
        const chrome::panel_id panel = m_host.add_panel("Main", &m_screen, true);

        if (panel == chrome::k_no_panel)
            return false;

        m_host.set_headerless(panel, true);
        m_screen.attach(m_host, panel);

        for (page* p : std::initializer_list<page*>{&m_home, &m_edit, &m_settings, &m_history, &m_welcome})
            p->attach(m_host, panel, *this);

        m_home.create(m_data);
        m_edit.create();
        m_settings.create();
        m_history.create();
        m_welcome.create();
        m_tour.create(m_host, panel, *this);
        m_screen.set_overlay(m_tour);
        m_host.set_key_handler(&application::key, this);
        m_host.set_default_layout(&application::default_layout, this);

        const std::string& layout = m_data.settings.layout;

        // The saved text also holds where the window was.
        if (layout.empty() || !m_host.restore_layout(layout.data(), layout.size()))
            m_host.reset_layout();

        m_host.set_theme_mode(m_data.settings.dark ? chrome::theme_mode::dark : chrome::theme_mode::light);
        m_screen.show(m_home);
        retranslate();
        m_host.layout_main();
        m_host.sync(false);
        chrome::toast::install(m_window);
        m_taskbar_created = RegisterWindowMessageW(L"TaskbarCreated");
        tray_add();

        log(2, str::log_started);

        if (m_read_only)
            log(4, str::log_load_failed, to_utf8(m_file.wstring()));

        // Started hidden, nothing shows until the tray icon is asked for.
        if (m_data.settings.show_welcome || (!options.minimized && !m_data.settings.start_minimized))
        {
            ShowWindow(m_window, m_host.start_maximized() ? SW_SHOWMAXIMIZED : SW_SHOW);
            UpdateWindow(m_window);
        }

        if (m_data.settings.show_welcome)
            start_intro();

        SetTimer(m_window, k_timer, 200, nullptr);
        tick();
        return true;
    }

    int application::run()
    {
        MSG message{};

        while (GetMessageW(&message, nullptr, 0, 0) > 0)
        {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }

        return static_cast<int>(message.wParam);
    }

    void application::post(command what, std::intptr_t argument) noexcept
    {
        PostMessageW(m_window, k_command_message, static_cast<WPARAM>(what), static_cast<LPARAM>(argument));
    }

    void application::default_layout(void* user, chrome::dock_model& model) noexcept
    {
        const auto& self = *static_cast<application*>(user);
        (void)model.dock_tabs(self.m_screen.id(), chrome::dock_model::k_main_root, chrome::k_no_node);
    }

    LRESULT CALLBACK application::window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
    {
        if (message == WM_NCCREATE)
        {
            auto* self = static_cast<application*>(reinterpret_cast<CREATESTRUCTW*>(lparam)->lpCreateParams);
            self->m_window = window;
            SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        }

        auto* self = reinterpret_cast<application*>(GetWindowLongPtrW(window, GWLP_USERDATA));
        return self != nullptr ? self->handle(message, wparam, lparam) : DefWindowProcW(window, message, wparam, lparam);
    }

    LRESULT application::handle(UINT message, WPARAM wparam, LPARAM lparam)
    {
        if (message == m_taskbar_created && m_taskbar_created != 0)
        {
            // Explorer started again and lost the icon.
            tray_add();
            return 0;
        }

        switch (message)
        {
        case k_command_message:
            dispatch(static_cast<command>(wparam), static_cast<std::intptr_t>(lparam));
            return 0;

        case k_tray_message:
            switch (LOWORD(lparam))
            {
            case NIN_SELECT:
            case NIN_KEYSELECT:
            case NIN_BALLOONUSERCLICK:
                show_window();
                break;

            case WM_CONTEXTMENU:
                tray_menu(GET_X_LPARAM(wparam), GET_Y_LPARAM(wparam));
                break;

            default:
                break;
            }

            return 0;

        case WM_TIMER:
            if (wparam == k_timer)
            {
                tick();
                return 0;
            }

            break;

        case WM_GETMINMAXINFO:
        {
            auto* info = reinterpret_cast<MINMAXINFO*>(lparam);
            const SIZE least = outer_size(k_min_width, k_min_height, GetDpiForWindow(m_window));
            info->ptMinTrackSize = {least.cx, least.cy};
            return 0;
        }

        case WM_SIZE:
            m_host.layout_main();
            return 0;

        case WM_SETFOCUS:
            m_host.focus_root(chrome::dock_model::k_main_root);
            return 0;

        case WM_DPICHANGED:
            m_host.on_dpi_changed(HIWORD(wparam), reinterpret_cast<const RECT*>(lparam));
            return 0;

        case WM_KEYDOWN:
        case WM_SYSKEYDOWN:
            if (m_host.dispatch_key(static_cast<std::uint32_t>(wparam), GetKeyState(VK_CONTROL) < 0, GetKeyState(VK_SHIFT) < 0,
                    GetKeyState(VK_MENU) < 0))
                return 0;

            break;

        case WM_ERASEBKGND:
            return 1;

        case WM_CLOSE:
            if (m_modal)
                return 0;

            if (m_data.settings.close_to_tray)
                hide_to_tray();
            else
                quit();

            return 0;

        case WM_ENDSESSION:
            if (wparam != 0)
                save_data();

            return 0;

        case WM_DESTROY:
            KillTimer(m_window, k_timer);
            m_audio.stop_all();
            Shell_NotifyIconW(NIM_DELETE, &m_tray);
            chrome::toast::clear();
            PostQuitMessage(0);
            return 0;

        default:
            break;
        }

        return DefWindowProcW(m_window, message, wparam, lparam);
    }

    bool application::key(void* user, std::uint32_t key, bool ctrl, bool shift, bool alt) noexcept
    {
        auto& self = *static_cast<application*>(user);

        if (alt || shift)
            return false;

        if (ctrl && key == 'N')
            self.post(command::new_timer);
        else if (ctrl && key == 'S')
            self.post(command::save);
        else if (!ctrl && key == VK_F5)
            self.post(command::test);
        else if (!ctrl && key == VK_ESCAPE)
            self.post(self.m_audio.playing() ? command::stop_sound : command::back);
        else
            return false;

        return true;
    }

    void application::dispatch(command what, std::intptr_t argument)
    {
        if (what == command::show_window)
        {
            show_window();
            return;
        }

        if (m_modal)
            return;

        // During the introduction only its own commands count, and what has to work at any time.
        if (m_intro != intro::none && what != command::language && what != command::intro_continue && what != command::tour_next &&
            what != command::tour_back && what != command::tour_skip && what != command::tour_try && what != command::stop_sound &&
            what != command::exit && what != command::show_alerts)
            return;

        switch (what)
        {
        case command::new_timer: new_timer(); break;

        case command::edit:
            if (const timed_event* e = find(static_cast<std::uint32_t>(argument)))
                open_editor(*e, false);

            break;

        case command::toggle: toggle_timer(static_cast<std::uint32_t>(argument)); break;

        case command::back:
            if (!editing() || leave_editor())
                go_home();

            break;

        case command::save:
            if (editing() && save_editor())
                go_home();

            break;

        case command::remove:
            if (editing())
                delete_timer();

            break;

        case command::test:
            // What the form shows is what runs, saved or not.
            if (editing())
            {
                const timed_event draft = m_edit.collect();

                if (const str problem = check_actions(draft); problem != str::count)
                {
                    m_edit.set_error(i18n::tr(problem));
                    break;
                }

                log(2, str::log_test, draft.name);
                execute(draft);
            }

            break;

        case command::stop_sound: m_audio.stop_all(); break;
        case command::browse_file: browse_sound(); break;
        case command::show_history: m_screen.show(m_history); break;

        case command::show_settings:
            m_settings.set_values(m_data.settings, autostart_enabled());
            m_screen.show(m_settings);
            break;

        case command::clear_log: m_history.clear(); break;
        case command::copy_log: m_history.copy(); break;
        case command::exit: quit(); break;

        case command::theme:
            m_data.settings.dark = !m_data.settings.dark;
            m_host.set_theme_mode(m_data.settings.dark ? chrome::theme_mode::dark : chrome::theme_mode::light);
            RedrawWindow(m_window, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
            save_data();
            m_settings.refresh();
            break;

        case command::close_to_tray:
            m_data.settings.close_to_tray = !m_data.settings.close_to_tray;
            save_data();
            break;

        case command::start_minimized:
            m_data.settings.start_minimized = !m_data.settings.start_minimized;
            save_data();
            break;

        case command::autostart:
            set_autostart(!autostart_enabled());
            // The switch shows what the system now says, in case the change did not take.
            m_settings.set_values(m_data.settings, autostart_enabled());
            break;

        case command::open_data:
            ShellExecuteW(m_window, L"open", m_options.data_folder.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            break;

        case command::language:
            if (argument >= 0 && static_cast<std::size_t>(argument) < i18n::language_count())
            {
                m_data.settings.language = i18n::code(static_cast<std::size_t>(argument));
                i18n::set_language(m_data.settings.language);
                retranslate();
                save_data();
            }

            break;

        case command::show_alerts: show_alerts(); break;
        case command::show_intro: start_intro(); break;

        case command::intro_continue:
            if (m_intro == intro::language)
                start_tour();

            break;

        case command::tour_next:
            if (m_intro == intro::tour && m_step + 1 < m_steps.size())
            {
                ++m_step;
                show_step();
            }

            break;

        case command::tour_back:
            if (m_intro == intro::tour && m_step > 0)
            {
                --m_step;
                show_step();
            }

            break;

        case command::tour_skip:
            if (m_intro == intro::tour)
                end_intro();

            break;

        case command::tour_try:
            if (m_intro == intro::tour)
                try_timer();

            break;

        default: break;
        }

        refresh_screen();
    }

    void application::tick()
    {
        for (const command_runner::finished& done : m_runner.collect())
            log(done.code == 0 ? 2 : 3, str::log_cmd_exit, done.name, std::to_string(done.code));

        const std::int64_t moment = now();
        m_audio.update();
        const bool playing = m_audio.playing();

        if (moment == m_second && playing == m_playing)
            return;

        m_second = moment;
        m_playing = playing;

        // Events move on first and run afterwards, so what runs cannot disturb the walk over the list.
        std::vector<std::pair<timed_event, schedule::due_result>> due;
        bool changed = false;

        for (timed_event& e : m_data.events)
        {
            const std::int64_t before = e.next;
            const schedule::due_result result = schedule::poll(e, moment);

            if (result != schedule::due_result::not_due)
                due.emplace_back(e, result);

            if (e.next != before || result != schedule::due_result::not_due)
            {
                changed = true;
                m_edit.sync_runtime(e);
            }
        }

        // The new times are saved before anything runs, so a crash or a shutdown command cannot make an event run twice.
        if (changed)
        {
            save_data();
        }

        for (const auto& [e, result] : due)
        {
            if (result == schedule::due_result::missed)
            {
                log(3, str::log_missed, e.name);
                continue;
            }

            log(2, str::log_fired, e.name);
            execute(e);
        }

        refresh_screen();
    }

    void application::execute(const timed_event& e)
    {
        if (e.run_command)
        {
            const command_runner::started result = m_runner.start(e);

            if (result.ok)
                log(2, str::log_started_cmd, e.name, std::to_string(result.process_id));
            else
                log(4, str::log_cmd_failed, e.name, result.error);
        }

        // A timer that was meant to be heard and cannot be has to be seen.
        bool silent = false;

        if (e.play_sound)
        {
            const audio_player::result sound = m_audio.play(e);
            silent = !sound.played;

            if (silent)
                log(4, str::log_sound_failed, e.name, sound.problem);
            else if (sound.substituted)
                log(3, str::log_sound_substituted, e.name, sound.problem);
            else if (!sound.backup.empty())
                log(2, str::log_sound_backup, e.name, sound.backup);
        }

        // Without a message the name is all there is to say, and it is said once.
        const bool has_message = !e.message.empty() || silent;
        std::string message = e.message;

        if (silent)
            message += (message.empty() ? "" : "\n") + std::string(i18n::tr(str::notice_no_sound));

        const std::string text = has_message ? message : e.name;

        if (silent)
        {
            FLASHWINFO flash{sizeof(flash), m_window, FLASHW_ALL | FLASHW_TIMERNOFG, 0, 0};
            FlashWindowEx(&flash);
        }

        if (e.notify || silent)
        {
            if (IsWindowVisible(m_window) && !IsIconic(m_window))
            {
                // A toast keeps 63 bytes of a title and 239 of a text, so both are cut here, between characters.
                const std::string body = clipped(text, 230);
                const std::string title = clipped(e.name, 56);
                chrome::toast::options o;
                o.title = has_message ? title.c_str() : nullptr;
                o.text = body.c_str();
                o.duration = 8000;

                if (m_audio.playing())
                {
                    o.action = i18n::tr(str::cmd_stop_sound);
                    o.on_action = [](void* user) noexcept { static_cast<application*>(user)->post(command::stop_sound); };
                    o.user = this;
                }

                chrome::toast::show(o);
            }

            // Windows shows this one when the window is out of sight or behind others.
            if (GetForegroundWindow() != m_window)
                tray_balloon(has_message ? e.name : std::string(i18n::tr(str::app_title)), text, silent);
        }

        // An alarm that was to sound until stopped brings up a window instead.
        if (e.alert || (silent && e.repeat == 0))
        {
            if (m_alerts.size() < 16)
                m_alerts.push_back({e.name, message});

            post(command::show_alerts);
        }

        refresh_screen();
    }

    std::int32_t application::ask(chrome::dialog_spec& spec)
    {
        spec.set_width(k_dialog_width);
        m_modal = true;
        const std::int32_t answer = chrome::show_dialog(m_window, spec);
        m_modal = false;
        after_modal();
        return answer;
    }

    // Alerts that came in while a dialog was open are shown now.
    void application::after_modal()
    {
        if (!m_alerts.empty())
            post(command::show_alerts);
    }

    void application::show_alerts()
    {
        if (m_alerts.empty() || m_modal)
            return;

        const alert current = m_alerts.front();
        m_alerts.pop_front();
        show_window();
        FLASHWINFO flash{sizeof(flash), m_window, FLASHW_ALL | FLASHW_TIMERNOFG, 0, 0};
        FlashWindowEx(&flash);

        const std::string title = clipped(current.name, 120);
        const std::string message = clipped(current.message, 400);
        chrome::dialog_spec spec;
        spec.set_title(i18n::tr(str::app_title)).set_heading(title.c_str())
            .set_message(message.empty() ? nullptr : message.c_str()).set_icon(chrome::notice_kind::info);
        const bool sounding = m_audio.playing();

        if (sounding)
            spec.add_button(i18n::tr(str::cmd_stop_sound), chrome::button_style::primary);

        spec.add_button(i18n::tr(str::cmd_ok), sounding ? chrome::button_style::standard : chrome::button_style::primary);
        spec.set_default(0).set_cancel(sounding ? 1 : 0);

        // The next one, if any, is posted as this one closes.
        if (ask(spec) == 0 && sounding)
            m_audio.stop_all();
    }

    void application::refresh_screen()
    {
        m_home.set_playing(m_audio.playing());

        // The home screen counts down. The others change only when something is done on them.
        if (m_screen.current() == &m_home)
            m_home.refresh();

        tray_update();
    }

    void application::save_data()
    {
        if (m_read_only)
            return;

        std::string layout(4096, '\0');
        const std::size_t written = m_host.save_layout(layout.data(), layout.size());

        if (written > 0)
        {
            layout.resize(written);
            m_data.settings.layout = std::move(layout);
        }

        const bool ok = store::save(m_file, m_data);

        // Said once, not on every try.
        if (!ok && !m_save_failed)
        {
            m_save_failed = true;
            log(4, str::log_save_failed, to_utf8(m_file.wstring()));
        }

        if (ok)
            m_save_failed = false;
    }

    void application::log(std::uint8_t severity, str text, std::string first, std::string second)
    {
        const std::int64_t moment = now();
        // The file is in English, with one rotation so it cannot grow without end.
        const std::filesystem::path file = m_options.data_folder / L"time_remainder.log";
        std::error_code error;

        if (std::filesystem::file_size(file, error) > 1024 * 1024 && !error)
            MoveFileExW(file.c_str(), (m_options.data_folder / L"time_remainder.old.log").c_str(), MOVEFILE_REPLACE_EXISTING);

        std::tm local{};
        const std::time_t value = static_cast<std::time_t>(moment);
        localtime_s(&local, &value);
        char stamp[32]{};
        std::strftime(stamp, sizeof(stamp), "%Y-%m-%d %H:%M:%S", &local);
        std::ofstream out(file, std::ios::binary | std::ios::app);
        out << stamp << (severity >= 4 ? " ERROR " : severity == 3 ? " WARN  " : " INFO  ")
            << i18n::fill(i18n::tr_in(0, text), {first, second}) << '\n';

        // What went wrong is also said where it will be seen.
        if (severity >= 3 && IsWindowVisible(m_window))
        {
            const std::string notice = clipped(i18n::format(text, {first, second}), 230);

            if (severity >= 4)
                chrome::toast::error(notice.c_str());
            else
                chrome::toast::warning(notice.c_str());
        }

        m_history.add({moment, severity, text, std::move(first), std::move(second)});
    }

    void application::retranslate()
    {
        SetWindowTextW(m_window, to_wide(i18n::tr(str::app_title)).c_str());
        m_home.retranslate();
        m_edit.retranslate();
        m_settings.retranslate();
        m_history.retranslate();
        m_welcome.retranslate();
        chrome::toast::clear();
        refresh_screen();
    }

    void application::start_intro()
    {
        m_intro = intro::language;
        m_tour.hide();
        m_screen.show(m_welcome);
    }

    timed_event application::example_timer() const
    {
        timed_event e;
        // The id the next real timer will have, so it clashes with none.
        e.id = m_data.next_id;
        e.name = i18n::tr(str::example_name);
        e.kind = schedule_kind::countdown;
        return e;
    }

    void application::start_tour()
    {
        m_intro = intro::tour;
        m_step = 0;
        m_example = example_timer();
        m_example.enabled = true;
        m_example.next = now() + schedule::span_seconds(m_example);
        m_home.set_example(&m_example);

        m_steps = {
            {false, tour_anchor::none, str::tour_intro_title, str::tour_intro_text},
            {false, tour_anchor::new_button, str::tour_new_title, str::tour_new_text},
            {true, tour_anchor::when, str::tour_when_title, str::tour_when_text},
            {true, tour_anchor::actions, str::tour_actions_title, str::tour_actions_text},
            {true, tour_anchor::more, str::tour_more_title, str::tour_more_text},
            {true, tour_anchor::save, str::tour_save_title, str::tour_save_text},
            {false, tour_anchor::card, str::tour_card_title, str::tour_card_text},
            {false, tour_anchor::card_switch, str::tour_switch_title, str::tour_switch_text},
            {false, tour_anchor::links, str::tour_links_title, str::tour_links_text},
        };

        // Only true while closing does keep it running.
        if (m_data.settings.close_to_tray)
            m_steps.push_back({false, tour_anchor::none, str::tour_tray_title, str::tour_tray_text});

        m_steps.push_back({false, tour_anchor::none, str::tour_done_title, str::tour_done_text});
        show_step();
    }

    void application::show_step()
    {
        const tour_step& step = m_steps[m_step];
        m_home.set_spot(tour_anchor::none);
        m_edit.set_spot(tour_anchor::none);

        if (step.on_editor)
        {
            if (!editing())
                open_editor(m_example, true);

            m_edit.set_spot(step.anchor);
        }
        else
        {
            if (m_screen.current() != &m_home)
                go_home();

            m_home.set_spot(step.anchor);
        }

        m_tour.show(step, m_step, m_steps.size());
    }

    void application::end_intro()
    {
        m_intro = intro::none;
        m_tour.hide();
        m_home.set_spot(tour_anchor::none);
        m_edit.set_spot(tour_anchor::none);
        m_home.set_example(nullptr);
        m_data.settings.show_welcome = false;
        save_data();
        go_home();
    }

    // Ends the introduction with a real timer that goes off in ten seconds, to be seen and heard.
    void application::try_timer()
    {
        end_intro();

        if (m_data.events.size() >= k_max_timers)
            return;

        timed_event e = example_timer();
        ++m_data.next_id;
        e.name = i18n::tr(str::first_timer_name);
        e.span_minutes = 0;
        e.span_seconds = 10;
        schedule::arm(e, now());
        m_data.events.push_back(e);
        save_data();
    }

    timed_event* application::find(std::uint32_t id) noexcept
    {
        for (timed_event& e : m_data.events)
        {
            if (e.id == id)
                return &e;
        }

        return nullptr;
    }

    void application::go_home()
    {
        m_edit.unload();
        m_screen.show(m_home);
    }

    void application::open_editor(const timed_event& event, bool fresh)
    {
        m_edit.load(event, fresh);
        m_screen.show(m_edit);
    }

    bool application::leave_editor()
    {
        if (!m_edit.dirty())
            return true;

        show_window();
        const std::string text = clipped(i18n::format(str::dlg_unsaved_text, {m_edit.collect().name}), 400);
        chrome::dialog_spec spec;
        spec.set_title(i18n::tr(str::dlg_unsaved_title)).set_message(text.c_str()).set_icon(chrome::notice_kind::question);
        spec.add_button(i18n::tr(str::cmd_save), chrome::button_style::primary).add_button(i18n::tr(str::cmd_discard))
            .add_button(i18n::tr(str::cmd_cancel)).set_default(0).set_cancel(2);
        const std::int32_t answer = ask(spec);

        if (answer == 0)
            return save_editor();

        return answer == 1;
    }

    bool application::save_editor()
    {
        const std::uint32_t id = m_edit.event_id();

        if (id == 0)
            return true;

        timed_event e = m_edit.collect();
        const timed_event* stored = find(id);
        str problem = check_timing(e);

        if (problem == str::count)
            problem = check_actions(e);

        // Saving starts the timer. One that is running keeps its time when only its name or actions change.
        const bool rearm = stored == nullptr || !stored->enabled || stored->next == 0 || schedule::timing_differs(*stored, e);
        e.enabled = true;

        if (problem == str::count && rearm && !schedule::arm(e, now()))
            problem = e.kind == schedule_kind::once ? str::err_past : str::err_date;

        if (problem != str::count)
        {
            m_edit.set_error(i18n::tr(problem));
            return false;
        }

        if (!rearm)
            e.next = stored->next;

        e.last_run = stored != nullptr ? stored->last_run : 0;

        if (e.name.empty())
            e.name = i18n::format(str::new_timer_name, {std::to_string(e.id)});

        if (timed_event* target = find(id))
            *target = e;
        else
            m_data.events.push_back(e);

        save_data();
        // Nothing is unsaved any more.
        m_edit.load(e, false);
        return true;
    }

    void application::new_timer()
    {
        if ((editing() && !leave_editor()) || m_data.events.size() >= k_max_timers)
            return;

        timed_event e;
        e.id = m_data.next_id++;
        e.name = i18n::format(str::new_timer_name, {std::to_string(e.id)});
        e.kind = schedule_kind::countdown;

        // The date and time start an hour from now, on the minute.
        const std::time_t later = static_cast<std::time_t>(now() + 3600);
        std::tm local{};
        localtime_s(&local, &later);
        e.year = local.tm_year + 1900;
        e.month = local.tm_mon + 1;
        e.day = local.tm_mday;
        e.hour = local.tm_hour;
        e.minute = local.tm_min;

        open_editor(e, true);
    }

    void application::delete_timer()
    {
        const std::uint32_t id = m_edit.event_id();
        const timed_event* e = find(id);

        if (e == nullptr)
            return;

        const std::string text = clipped(i18n::format(str::dlg_delete_text, {e->name}), 400);
        chrome::dialog_spec spec;
        spec.set_title(i18n::tr(str::dlg_delete_title)).set_message(text.c_str()).set_icon(chrome::notice_kind::warning);
        spec.add_button(i18n::tr(str::cmd_delete), chrome::button_style::primary).add_button(i18n::tr(str::cmd_cancel))
            .set_default(1).set_cancel(1);

        if (ask(spec) != 0)
            return;

        std::erase_if(m_data.events, [id](const timed_event& x) { return x.id == id; });
        save_data();
        go_home();
    }

    void application::toggle_timer(std::uint32_t id)
    {
        timed_event* e = find(id);

        if (e == nullptr)
            return;

        if (e->enabled)
        {
            schedule::disarm(*e);
        }
        else
        {
            str problem = check_timing(*e);

            if (problem == str::count)
                problem = check_actions(*e);

            if (problem == str::count && !schedule::arm(*e, now()))
                problem = e->kind == schedule_kind::once ? str::err_past : str::err_date;

            // What cannot start is opened, with the reason, to be put right.
            if (problem != str::count)
            {
                open_editor(*e, false);
                m_edit.set_error(i18n::tr(problem));
                return;
            }
        }

        save_data();
    }

    void application::browse_sound()
    {
        wchar_t path[32768]{};
        std::wstring filter = to_wide(i18n::tr(str::ed_browse_filter));
        filter += L'\0';
        filter += L"*.wav;*.mp3;*.wma;*.mid;*.midi";
        filter += L'\0';
        filter += to_wide(i18n::tr(str::ed_all_files));
        filter += L'\0';
        filter += L"*.*";
        filter += L'\0';

        OPENFILENAMEW open{sizeof(open)};
        open.hwndOwner = m_window;
        open.lpstrFilter = filter.c_str();
        open.lpstrFile = path;
        open.nMaxFile = static_cast<DWORD>(std::size(path));
        open.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY;

        m_modal = true;
        const BOOL chosen = GetOpenFileNameW(&open);
        m_modal = false;
        after_modal();

        if (chosen)
            m_edit.set_sound_file(to_utf8(path));
    }

    void application::tray_add()
    {
        m_tray = {};
        m_tray.cbSize = sizeof(m_tray);
        m_tray.hWnd = m_window;
        m_tray.uID = 1;
        m_tray.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
        m_tray.uCallbackMessage = k_tray_message;
        m_tray.hIcon = chrome::app_icon_small();

        if (m_tray.hIcon == nullptr)
            m_tray.hIcon = LoadIconW(nullptr, IDI_APPLICATION);

        copy_wide(m_tray.szTip, i18n::tr(str::app_title));
        Shell_NotifyIconW(NIM_ADD, &m_tray);
        m_tray.uVersion = NOTIFYICON_VERSION_4;
        Shell_NotifyIconW(NIM_SETVERSION, &m_tray);
    }

    void application::tray_update()
    {
        std::string tip = i18n::tr(str::app_title);
        const timed_event* soonest = nullptr;

        for (const timed_event& e : m_data.events)
        {
            if (e.enabled && e.next != 0 && (soonest == nullptr || e.next < soonest->next))
                soonest = &e;
        }

        if (soonest != nullptr)
            tip += "\n" + clipped(soonest->name, 60) + " — " + i18n::date_time_text(soonest->next);

        wchar_t wide[128]{};
        copy_wide(wide, tip);

        if (std::wcscmp(wide, m_tray.szTip) == 0)
            return;

        wcscpy_s(m_tray.szTip, wide);
        m_tray.uFlags = NIF_TIP | NIF_SHOWTIP;
        Shell_NotifyIconW(NIM_MODIFY, &m_tray);
    }

    void application::tray_balloon(const std::string& title, const std::string& text, bool with_sound)
    {
        NOTIFYICONDATAW balloon = m_tray;
        balloon.uFlags = NIF_INFO;
        // The event has a sound of its own, or none, unless its own could not play.
        balloon.dwInfoFlags = NIIF_USER | (with_sound ? 0 : NIIF_NOSOUND);
        copy_wide(balloon.szInfoTitle, title);
        copy_wide(balloon.szInfo, text);
        Shell_NotifyIconW(NIM_MODIFY, &balloon);
    }

    void application::tray_menu(int x, int y)
    {
        const HMENU menu = CreatePopupMenu();
        const auto add = [menu](command what, str text, bool enabled = true) {
            AppendMenuW(menu, MF_STRING | (enabled ? 0 : MF_GRAYED), static_cast<UINT_PTR>(what) + 1, to_wide(i18n::tr(text)).c_str());
        };

        add(command::show_window, str::cmd_open);
        add(command::stop_sound, str::cmd_stop_sound, m_audio.playing());
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        add(command::exit, str::cmd_exit, !m_modal);
        SetMenuDefaultItem(menu, static_cast<UINT>(command::show_window) + 1, FALSE);
        // Without this the menu stays when the user clicks elsewhere.
        SetForegroundWindow(m_window);
        const UINT chosen = static_cast<UINT>(TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, x, y, 0, m_window, nullptr));
        PostMessageW(m_window, WM_NULL, 0, 0);
        DestroyMenu(menu);

        if (chosen != 0)
            post(static_cast<command>(chosen - 1));
    }

    void application::hide_to_tray()
    {
        save_data();
        chrome::toast::clear();
        ShowWindow(m_window, SW_HIDE);

        if (!m_data.settings.tray_hint_shown)
        {
            m_data.settings.tray_hint_shown = true;
            tray_balloon(i18n::tr(str::app_title), i18n::tr(str::tray_running));
            save_data();
        }
    }

    void application::show_window()
    {
        if (!IsWindowVisible(m_window))
            ShowWindow(m_window, m_host.start_maximized() ? SW_SHOWMAXIMIZED : SW_SHOW);

        if (IsIconic(m_window))
            ShowWindow(m_window, SW_RESTORE);

        SetForegroundWindow(m_window);
    }

    void application::quit()
    {
        if (m_modal || (editing() && !leave_editor()))
            return;

        save_data();
        DestroyWindow(m_window);
    }

    bool application::autostart_enabled() const
    {
        return RegGetValueW(HKEY_CURRENT_USER, k_run_key, k_run_value, RRF_RT_REG_SZ, nullptr, nullptr, nullptr) == ERROR_SUCCESS;
    }

    void application::set_autostart(bool enabled)
    {
        LSTATUS status = ERROR_SUCCESS;

        if (enabled)
        {
            std::wstring line = L"\"" + exe_path() + L"\" --minimized";

            if (m_options.custom_folder)
                line += L" --data \"" + m_options.data_folder.wstring() + L"\"";

            status = RegSetKeyValueW(HKEY_CURRENT_USER, k_run_key, k_run_value, REG_SZ, line.c_str(),
                static_cast<DWORD>((line.size() + 1) * sizeof(wchar_t)));
        }
        else
        {
            status = RegDeleteKeyValueW(HKEY_CURRENT_USER, k_run_key, k_run_value);
        }

        if (status != ERROR_SUCCESS)
            log(4, str::log_autostart_failed);
    }
}
