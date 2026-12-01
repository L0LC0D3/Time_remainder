#pragma once

#include "page.hpp"
#include "../core/i18n.hpp"

#include <chrome/controls/core/button.hpp>

namespace tr_app
{
    // One stop of the introduction.
    struct tour_step
    {
        // Which screen it is shown on: true for the editor, false for the home screen.
        bool on_editor{false};
        tour_anchor anchor{tour_anchor::none};
        i18n::str title{};
        i18n::str text{};
    };

    // The introduction's card over a screen: the rest is dimmed, the part it talks about stays bright, and nothing under
    // it can be clicked.
    class tour_overlay final : public panel_overlay
    {
    public:
        void create(chrome::dock_host& host, chrome::panel_id id, command_sink& sink) noexcept;
        // Shows a step. number counts from 0. The last one offers to try a timer.
        void show(const tour_step& step, std::size_t number, std::size_t count) noexcept;
        void hide() noexcept { m_active = false; }

        [[nodiscard]] bool active() const noexcept override { return m_active; }
        void paint(void* dc, std::int32_t width, std::int32_t height, const chrome::dock_rect* spot) noexcept override;
        void mouse(const chrome::panel_mouse& mouse) noexcept override;
        void key(std::uint32_t key) noexcept override;

    private:
        [[nodiscard]] bool last() const noexcept { return m_number + 1 == m_count; }
        static void clicked(void* user, chrome::button& source) noexcept;

        chrome::dock_host* m_host{nullptr};
        chrome::panel_id m_id{chrome::k_no_panel};
        command_sink* m_sink{nullptr};
        bool m_active{false};
        tour_step m_step;
        std::size_t m_number{0};
        std::size_t m_count{1};
        chrome::button m_skip;
        chrome::button m_back;
        chrome::button m_next;
        chrome::button m_try;
        chrome::button m_done;
        chrome::control_set m_set;
    };
}
