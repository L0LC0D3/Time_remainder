#pragma once

#include "page.hpp"
#include "../core/model.hpp"

#include <chrome/controls/core/button.hpp>
#include <chrome/controls/core/label.hpp>

#include <string>

namespace tr_app
{
    [[nodiscard]] std::string schedule_summary(const timed_event& event);

    // One card for each timer: its name, the time left, when it runs, and a switch.
    class timer_list final : public chrome::control
    {
    public:
        using pick_fn = void (*)(void* user, command what, std::uint32_t id) noexcept;

        void set_source(const app_data& data, pick_fn pick, void* user) noexcept
        {
            m_data = &data;
            m_pick = pick;
            m_user = user;
        }

        // An example shown while there are no timers, for the introduction. Null for none.
        void set_example(const timed_event* example) noexcept { m_example = example; }
        [[nodiscard]] std::int32_t count() const noexcept;
        // The first card, and the end of it that works the switch.
        [[nodiscard]] chrome::dock_rect first_card() const noexcept { return card(0); }
        [[nodiscard]] chrome::dock_rect first_switch() const noexcept { return switch_of(card(0)); }

        [[nodiscard]] chrome::control_size preferred_size(void* dc) const noexcept override;
        [[nodiscard]] bool fills_row() const noexcept override { return true; }
        void paint(void* dc) const noexcept override;

    protected:
        void on_press(std::int32_t x, std::int32_t y) noexcept override;
        bool on_drag(std::int32_t x, std::int32_t y) noexcept override;
        bool on_move(std::int32_t x, std::int32_t y) noexcept override;
        void on_leave() noexcept override;
        void on_click() noexcept override;
        [[nodiscard]] bool focusable() const noexcept override { return true; }
        bool on_key(std::uint32_t key, bool ctrl, bool shift, bool alt) noexcept override;

    private:
        struct spot
        {
            std::int32_t row{-1};
            bool on_switch{false};

            bool operator==(const spot&) const = default;
        };

        [[nodiscard]] const timed_event& at(std::int32_t row) const noexcept;
        [[nodiscard]] chrome::dock_rect card(std::int32_t row) const noexcept;
        [[nodiscard]] chrome::dock_rect switch_of(const chrome::dock_rect& card) const noexcept;
        [[nodiscard]] spot spot_at(std::int32_t x, std::int32_t y) const noexcept;

        const app_data* m_data{nullptr};
        const timed_event* m_example{nullptr};
        pick_fn m_pick{nullptr};
        void* m_user{nullptr};
        spot m_hover;
        spot m_down;
        spot m_last;
        // The card the keyboard is on.
        std::int32_t m_current{0};
    };

    class home_page final : public page
    {
    public:
        void create(const app_data& data) noexcept;
        void retranslate() noexcept;
        void set_playing(bool playing) noexcept;
        void set_example(const timed_event* example) noexcept { m_list.set_example(example); refresh(); }

    protected:
        void prepare(std::int32_t width) noexcept override;
        bool anchor_area(tour_anchor anchor, chrome::dock_rect& area, bool& scrolls) const noexcept override;

    private:
        static void clicked(void* user, chrome::button& source) noexcept;
        static void picked(void* user, command what, std::uint32_t id) noexcept;

        const app_data* m_data{nullptr};
        chrome::button m_new;
        chrome::label m_empty;
        timer_list m_list;
        chrome::button m_stop;
        chrome::button m_history;
        chrome::button m_settings;
        chrome::layout_container m_links{chrome::layout_kind::row};
        bool m_playing{false};
    };
}
