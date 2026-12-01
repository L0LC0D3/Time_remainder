#pragma once

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <chrome/controls/core/control.hpp>
#include <chrome/controls/core/draw.hpp>
#include <chrome/controls/core/scroll_view.hpp>
#include <chrome/dock_host.hpp>
#include <chrome/layout.hpp>
#include <chrome/theme.hpp>

namespace tr_app
{
    // What the screens ask the application to do. Everything goes through the message queue, so a click handler never runs
    // a dialog or changes screens while the control that called it is still at work.
    enum class command : int
    {
        new_timer,
        // The argument is the id of a timer.
        edit,
        // The argument is the id of a timer.
        toggle,
        back,
        save,
        remove,
        test,
        stop_sound,
        browse_file,
        show_history,
        show_settings,
        clear_log,
        copy_log,
        theme,
        close_to_tray,
        start_minimized,
        autostart,
        open_data,
        // The argument is the number of a language.
        language,
        // The introduction: start it again, leave the language screen, and move through the tour.
        show_intro,
        intro_continue,
        tour_next,
        tour_back,
        tour_skip,
        tour_try,
        exit,
        show_window,
        show_alerts
    };

    struct command_sink
    {
        virtual void post(command what, std::intptr_t argument = 0) noexcept = 0;

    protected:
        ~command_sink() = default;
    };

    // The parts of the screens that the introduction points at.
    enum class tour_anchor
    {
        none,
        new_button,
        when,
        actions,
        more,
        save,
        card,
        card_switch,
        links
    };

    // Something drawn over a screen that takes the mouse and keyboard while it is there.
    class panel_overlay
    {
    public:
        [[nodiscard]] virtual bool active() const noexcept = 0;
        // spot is the part of the screen under it to leave in view, or null.
        virtual void paint(void* dc, std::int32_t width, std::int32_t height, const chrome::dock_rect* spot) noexcept = 0;
        virtual void mouse(const chrome::panel_mouse& mouse) noexcept = 0;
        virtual void key(std::uint32_t key) noexcept = 0;

    protected:
        ~panel_overlay() = default;
    };

    // One screen of the window: a header and a footer that stay in place, and a body between them that scrolls. A screen
    // fills the three columns with its controls, and this does the painting and passes on the mouse and keyboard.
    class page
    {
    public:
        page() = default;
        page(const page&) = delete;
        page& operator=(const page&) = delete;
        virtual ~page() = default;

        void attach(chrome::dock_host& host, chrome::panel_id id, command_sink& sink) noexcept;
        // Something about the screen changed, so it is drawn again.
        void refresh() noexcept;

        void paint(void* dc, std::int32_t width, std::int32_t height) noexcept;
        void mouse(const chrome::panel_mouse& mouse) noexcept;
        [[nodiscard]] bool key(std::uint32_t key, bool ctrl, bool shift, bool alt) noexcept;
        void character(std::uint32_t code) noexcept;
        void blur() noexcept;
        [[nodiscard]] bool frame(std::uint64_t now_ms) noexcept;
        [[nodiscard]] bool frame_dirty() const noexcept { return m_frame_dirty; }
        void scroll_to_top() noexcept { m_view.scroll_to(0, false); }
        // The part to point at. The body scrolls to show it.
        void set_spot(tour_anchor anchor) noexcept { m_anchor = anchor; refresh(); }
        // Where it was at the last paint, in the panel, or null.
        [[nodiscard]] const chrome::dock_rect* spot() const noexcept { return m_has_spot ? &m_spot : nullptr; }

    protected:
        // Called before each layout, to set sizes and what shows.
        virtual void prepare(std::int32_t) noexcept {}
        // Places the body and returns its height. height is the room there is for it.
        virtual std::int32_t arrange_body(void* dc, std::int32_t width, std::int32_t height) noexcept;
        // The user changed something in the body.
        virtual void edited() noexcept {}
        // A key no control used. true when the screen did.
        virtual bool shortcut(std::uint32_t) noexcept { return false; }
        // Where a part is after the layout: in the body's own coordinates when it scrolls, else in the panel's.
        virtual bool anchor_area(tour_anchor, chrome::dock_rect&, bool& /*scrolls*/) const noexcept { return false; }

        void add_head(chrome::control& item) noexcept { (void)m_head.add(item); }
        void add_body(chrome::control& item) noexcept { (void)m_body.add(item); }
        void add_foot(chrome::control& item) noexcept { (void)m_foot.add(item); }
        void post(command what, std::intptr_t argument = 0) noexcept;

        chrome::control_set m_head;
        chrome::control_set m_body;
        chrome::control_set m_foot;
        chrome::layout_container m_head_box{chrome::layout_kind::column};
        chrome::layout_container m_body_box{chrome::layout_kind::column};
        chrome::layout_container m_foot_box{chrome::layout_kind::column};
        chrome::scroll_view m_view;

    private:
        static void paint_content(void* user, void* dc, const chrome::view_range& band) noexcept;
        // The pointer, tooltip and animation after the mouse went to a set. scrolled is how far its content is moved up.
        void follow(const chrome::control_set& set, const chrome::panel_mouse& mouse, std::int32_t scrolled) noexcept;
        void leave(chrome::control_set& set, const chrome::panel_mouse& mouse) noexcept;
        [[nodiscard]] bool shown() const noexcept;

        chrome::dock_host* m_host{nullptr};
        chrome::panel_id m_id{chrome::k_no_panel};
        command_sink* m_sink{nullptr};
        std::int32_t m_top{0};
        std::int32_t m_bottom{0};
        bool m_frame_dirty{true};
        tour_anchor m_anchor{tour_anchor::none};
        chrome::dock_rect m_spot{};
        bool m_has_spot{false};

        friend class main_panel;
    };

    // The only panel of the window. It shows one page at a time.
    class main_panel final : public chrome::panel_content
    {
    public:
        void attach(chrome::dock_host& host, chrome::panel_id id) noexcept { m_host = &host; m_id = id; }
        void show(page& next) noexcept;
        void set_overlay(panel_overlay& overlay) noexcept { m_overlay = &overlay; }
        [[nodiscard]] const page* current() const noexcept { return m_page; }
        [[nodiscard]] chrome::panel_id id() const noexcept { return m_id; }

        void on_paint(void* dc, std::int32_t width, std::int32_t height) noexcept override;
        void on_mouse(const chrome::panel_mouse& mouse) noexcept override;
        bool on_key(std::uint32_t key, bool ctrl, bool shift, bool alt) noexcept override;
        void on_char(std::uint32_t code) noexcept override;
        void on_focus(bool gained) noexcept override;
        bool on_frame(std::uint64_t now_ms) noexcept override;
        bool frame_dirty() const noexcept override;

    private:
        chrome::dock_host* m_host{nullptr};
        chrome::panel_id m_id{chrome::k_no_panel};
        page* m_page{nullptr};
        panel_overlay* m_overlay{nullptr};

        [[nodiscard]] bool covered() const noexcept { return m_overlay != nullptr && m_overlay->active(); }
    };
}
