#pragma once

#include "core/audio.hpp"
#include "core/model.hpp"
#include "core/runner.hpp"
#include "ui/edit_page.hpp"
#include "ui/history_page.hpp"
#include "ui/home_page.hpp"
#include "ui/settings_page.hpp"
#include "ui/tour.hpp"
#include "ui/welcome_page.hpp"

#include <chrome/dock_host.hpp>
#include <chrome/modal_dialog.hpp>

#include <shellapi.h>

#include <deque>
#include <filesystem>
#include <string>
#include <vector>

namespace tr_app
{
    struct launch_options
    {
        std::filesystem::path data_folder;
        // true when the folder was named on the command line.
        bool custom_folder{false};
        bool minimized{false};
    };

    // The main window and everything behind it.
    class application final : public command_sink
    {
    public:
        [[nodiscard]] bool create(HINSTANCE instance, const launch_options& options, const wchar_t* window_class);
        [[nodiscard]] int run();
        void post(command what, std::intptr_t argument = 0) noexcept override;

        static constexpr UINT k_command_message = WM_APP + 1;

    private:
        struct alert
        {
            std::string name;
            std::string message;
        };

        static LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
        LRESULT handle(UINT message, WPARAM wparam, LPARAM lparam);
        void dispatch(command what, std::intptr_t argument);
        static bool key(void* user, std::uint32_t key, bool ctrl, bool shift, bool alt) noexcept;
        static void default_layout(void* user, chrome::dock_model& model) noexcept;

        void tick();
        void save_data();
        void log(std::uint8_t severity, i18n::str text, std::string first = {}, std::string second = {});
        void retranslate();
        void refresh_screen();

        // The introduction: the language first, then a tour of the screens.
        enum class intro
        {
            none,
            language,
            tour
        };

        void start_intro();
        void start_tour();
        void show_step();
        void end_intro();
        void try_timer();
        // A timer that is not in the list, for the tour to show.
        [[nodiscard]] timed_event example_timer() const;

        [[nodiscard]] timed_event* find(std::uint32_t id) noexcept;
        [[nodiscard]] bool editing() const noexcept { return m_screen.current() == &m_edit; }
        // Leaves the editor, asking about unsaved changes. false when the user wants to stay.
        [[nodiscard]] bool leave_editor();
        void go_home();
        void open_editor(const timed_event& event, bool fresh);
        [[nodiscard]] bool save_editor();
        void new_timer();
        void delete_timer();
        void toggle_timer(std::uint32_t id);
        void execute(const timed_event& event);
        // Runs a dialog with commands held back meanwhile, and returns the button that closed it.
        std::int32_t ask(chrome::dialog_spec& spec);
        void show_alerts();
        void browse_sound();
        void after_modal();

        void tray_add();
        void tray_update();
        // with_sound lets Windows play its own sound with it.
        void tray_balloon(const std::string& title, const std::string& text, bool with_sound = false);
        void tray_menu(int x, int y);
        void hide_to_tray();
        void show_window();
        void quit();
        [[nodiscard]] bool autostart_enabled() const;
        void set_autostart(bool enabled);

        HINSTANCE m_instance{nullptr};
        HWND m_window{nullptr};
        launch_options m_options;
        std::filesystem::path m_file;
        // The data file could not be read, so it is left alone.
        bool m_read_only{false};
        bool m_save_failed{false};
        app_data m_data;

        chrome::dock_host m_host;
        main_panel m_screen;
        home_page m_home;
        edit_page m_edit;
        settings_page m_settings;
        history_page m_history;
        welcome_page m_welcome;
        tour_overlay m_tour;

        intro m_intro{intro::none};
        std::vector<tour_step> m_steps;
        std::size_t m_step{0};
        timed_event m_example;

        command_runner m_runner;
        audio_player m_audio;
        std::deque<alert> m_alerts;
        NOTIFYICONDATAW m_tray{};
        UINT m_taskbar_created{0};
        std::int64_t m_second{0};
        bool m_playing{false};
        // A dialog is open, and commands wait until it is gone.
        bool m_modal{false};
    };
}
