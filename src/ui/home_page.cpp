#include "home_page.hpp"

#include "../core/i18n.hpp"
#include "../core/scheduler.hpp"
#include "../core/text.hpp"

#include <algorithm>
#include <ctime>

namespace tr_app
{
    using i18n::str;

    namespace
    {
        // Sizes at 96 dpi.
        constexpr std::int32_t k_card = 92;
        constexpr std::int32_t k_between = 8;
        constexpr std::int32_t k_inside = 12;
        constexpr std::int32_t k_switch_width = 40;
        constexpr std::int32_t k_switch_height = 22;
    }

    std::string schedule_summary(const timed_event& e)
    {
        switch (e.kind)
        {
        case schedule_kind::once:
        {
            const std::int64_t moment = schedule::local_moment(e.year, e.month, e.day, e.hour, e.minute, e.second);
            return moment != 0 ? i18n::date_time_text(moment) : std::string("—");
        }

        case schedule_kind::countdown:
            return i18n::format(str::sum_countdown, {i18n::span_text(schedule::span_seconds(e))});

        case schedule_kind::interval:
            return i18n::format(str::sum_interval, {i18n::span_text(schedule::span_seconds(e))});

        case schedule_kind::daily:
            return i18n::format(str::sum_daily, {i18n::time_of_day(e.hour, e.minute, e.second)});

        case schedule_kind::weekly:
        {
            std::string days;

            for (int d = 0; d < 7; ++d)
            {
                if ((e.weekdays & (1u << d)) == 0)
                    continue;

                if (!days.empty())
                    days += ", ";

                days += i18n::weekday_short(d);
            }

            return i18n::format(str::sum_weekly, {days, i18n::time_of_day(e.hour, e.minute, e.second)});
        }

        default:
            return {};
        }
    }

    std::int32_t timer_list::count() const noexcept
    {
        const std::int32_t own = m_data != nullptr ? static_cast<std::int32_t>(m_data->events.size()) : 0;
        return own == 0 && m_example != nullptr ? 1 : own;
    }

    const timed_event& timer_list::at(std::int32_t row) const noexcept
    {
        return m_data->events.empty() ? *m_example : m_data->events[static_cast<std::size_t>(row)];
    }

    chrome::control_size timer_list::preferred_size(void*) const noexcept
    {
        const std::int32_t rows = count();
        return {chrome::draw::px(200), rows * chrome::draw::px(k_card) + std::max(rows - 1, 0) * chrome::draw::px(k_between)};
    }

    chrome::dock_rect timer_list::card(std::int32_t row) const noexcept
    {
        const std::int32_t height = chrome::draw::px(k_card);
        return {area().x, area().y + row * (height + chrome::draw::px(k_between)), area().width, height};
    }

    chrome::dock_rect timer_list::switch_of(const chrome::dock_rect& box) const noexcept
    {
        const std::int32_t width = chrome::draw::px(k_switch_width);
        const std::int32_t height = chrome::draw::px(k_switch_height);
        return {box.x + box.width - width - chrome::draw::px(k_inside), box.y + (box.height - height) / 2, width, height};
    }

    timer_list::spot timer_list::spot_at(std::int32_t x, std::int32_t y) const noexcept
    {
        for (std::int32_t row = 0; row < count(); ++row)
        {
            const chrome::dock_rect box = card(row);

            if (x < box.x || x >= box.x + box.width || y < box.y || y >= box.y + box.height)
                continue;

            // The whole right end of a card is the switch, so it is easy to hit.
            return {row, x >= switch_of(box).x - chrome::draw::px(k_inside)};
        }

        return {};
    }

    void timer_list::paint(void* dc) const noexcept
    {
        const chrome::theme_colours& colours = chrome::theme();
        const bool dark = chrome::g_theme_mode == chrome::theme_mode::dark;
        const std::uint32_t face = chrome::blend_colour(colours.panel, dark ? 0xFFFFFF : 0x000000, 0.05f);
        const std::uint32_t lit = chrome::blend_colour(colours.panel, dark ? 0xFFFFFF : 0x000000, 0.10f);
        const std::uint32_t edge = chrome::blend_colour(colours.panel, dark ? 0xFFFFFF : 0x000000, 0.14f);
        const std::int32_t inside = chrome::draw::px(k_inside);
        const std::int64_t now = std::time(nullptr);

        // The time left is drawn half as large again as the rest.
        const HDC device = static_cast<HDC>(dc);
        LOGFONTW shape{};
        GetObjectW(GetCurrentObject(device, OBJ_FONT), sizeof(shape), &shape);
        shape.lfHeight = shape.lfHeight * 17 / 10;
        const HFONT large = CreateFontIndirectW(&shape);

        for (std::int32_t row = 0; row < count(); ++row)
        {
            const timed_event& e = at(row);
            const chrome::dock_rect box = card(row);
            const bool hovered = m_hover.row == row;
            const bool keyed = focus_visible() && m_current == row;
            chrome::draw::rounded(dc, box, 8, hovered && !m_hover.on_switch ? lit : face, keyed ? colours.accent : edge);

            const chrome::dock_rect knob_box = switch_of(box);
            const std::int32_t text_width = std::max(knob_box.x - box.x - 2 * inside, 0);
            const bool on = e.enabled && e.next != 0;
            const std::string name = tr_app::clipped(e.name, 300);
            const std::string left = on ? i18n::span_text(e.next - now) : std::string(i18n::tr(str::word_off));
            const std::string summary = tr_app::clipped(schedule_summary(e), 300);

            chrome::draw::text(dc, {box.x + inside, box.y + chrome::draw::px(8), text_width, chrome::draw::px(22)}, name.c_str(),
                colours.text, chrome::draw::text_bold | chrome::draw::text_ellipsis);
            const HGDIOBJ previous = SelectObject(device, large);
            chrome::draw::text(dc, {box.x + inside, box.y + chrome::draw::px(30), text_width, chrome::draw::px(32)}, left.c_str(),
                on ? colours.accent : colours.text_dim, chrome::draw::text_ellipsis);
            SelectObject(device, previous);
            chrome::draw::text(dc, {box.x + inside, box.y + chrome::draw::px(63), text_width, chrome::draw::px(20)}, summary.c_str(),
                colours.text_dim, chrome::draw::text_ellipsis);

            const bool over_switch = hovered && m_hover.on_switch;
            std::uint32_t pill = e.enabled ? colours.accent : chrome::blend_colour(colours.panel, 0x000000, dark ? 0.35f : 0.18f);

            if (over_switch)
                pill = chrome::blend_colour(pill, 0xFFFFFF, 0.15f);

            chrome::draw::rounded(dc, knob_box, k_switch_height / 2, pill,
                e.enabled ? pill : chrome::blend_colour(colours.text_dim, colours.panel, 0.4f));
            const std::int32_t knob = knob_box.height - chrome::draw::px(6);
            const std::int32_t inset = (knob_box.height - knob) / 2;
            const std::int32_t knob_x = e.enabled ? knob_box.x + knob_box.width - knob - inset : knob_box.x + inset;
            const std::uint32_t knob_face = e.enabled ? 0xFFFFFF : colours.text_dim;
            chrome::draw::ellipse(dc, {knob_x, knob_box.y + inset, knob, knob}, knob_face, knob_face);
        }

        DeleteObject(large);
    }

    void timer_list::on_press(std::int32_t x, std::int32_t y) noexcept
    {
        m_down = spot_at(x, y);
        m_last = m_down;
        invalidate();
    }

    bool timer_list::on_drag(std::int32_t x, std::int32_t y) noexcept
    {
        m_last = spot_at(x, y);
        return false;
    }

    bool timer_list::on_move(std::int32_t x, std::int32_t y) noexcept
    {
        const spot now = spot_at(x, y);

        if (now == m_hover)
            return false;

        m_hover = now;
        return true;
    }

    void timer_list::on_leave() noexcept
    {
        m_hover = {};
        invalidate();
    }

    void timer_list::on_click() noexcept
    {
        if (m_down.row < 0 || m_down.row >= count() || !(m_down == m_last) || m_pick == nullptr)
            return;

        m_current = m_down.row;
        m_pick(m_user, m_down.on_switch ? command::toggle : command::edit, at(m_down.row).id);
    }

    bool timer_list::on_key(std::uint32_t key, bool ctrl, bool, bool alt) noexcept
    {
        const std::int32_t rows = count();

        if (ctrl || alt || rows == 0)
            return false;

        m_current = std::clamp(m_current, 0, rows - 1);

        if (key == VK_UP || key == VK_DOWN)
            m_current = std::clamp(m_current + (key == VK_UP ? -1 : 1), 0, rows - 1);
        else if ((key == VK_RETURN || key == VK_SPACE) && m_pick != nullptr)
            m_pick(m_user, key == VK_SPACE ? command::toggle : command::edit, at(m_current).id);
        else
            return false;

        invalidate();
        return true;
    }

    void home_page::create(const app_data& data) noexcept
    {
        m_data = &data;
        m_new.set_icon(chrome::icon_kind::plus).set_style(chrome::button_style::primary);
        m_empty.set_style(chrome::label_style::dim).set_wrap(true).set_align(chrome::label_align::center);
        m_stop.set_icon(chrome::icon_kind::stop).set_style(chrome::button_style::primary);
        m_list.set_source(data, &home_page::picked, this);

        for (chrome::button* b : {&m_new, &m_stop, &m_history, &m_settings})
            b->set_on_click(&home_page::clicked, this);

        // The main thing to do is taller than other buttons. Its size depends on the scale, so prepare places it.
        m_body_box.add(m_empty);
        m_body_box.add(m_list);
        m_foot_box.add(m_stop).set_align(chrome::layout_align::stretch);
        m_links.add(m_history).set_grow(1.0f);
        m_links.add(m_settings).set_grow(1.0f);
        m_foot_box.add(m_links).set_align(chrome::layout_align::stretch);

        add_head(m_new);
        add_body(m_empty);
        add_body(m_list);
        add_foot(m_stop);
        add_foot(m_history);
        add_foot(m_settings);
    }

    void home_page::retranslate() noexcept
    {
        m_new.set_label(i18n::tr(str::cmd_new_timer));
        m_empty.set_text(i18n::tr(str::home_empty));
        m_stop.set_label(i18n::tr(str::cmd_stop_sound));
        m_history.set_label(i18n::tr(str::cmd_history));
        m_settings.set_label(i18n::tr(str::cmd_settings));
        refresh();
    }

    void home_page::set_playing(bool playing) noexcept
    {
        if (m_playing == playing)
            return;

        m_playing = playing;
        refresh();
    }

    void home_page::prepare(std::int32_t) noexcept
    {
        const bool none = m_list.count() == 0;
        m_empty.set_visible(none);
        m_list.set_visible(!none);
        m_stop.set_visible(m_playing);
        m_links.set_gap(chrome::draw::px(8));

        m_head_box.clear();
        m_head_box.add(m_new).set_align(chrome::layout_align::stretch).set_size(0, chrome::draw::px(40));
    }

    bool home_page::anchor_area(tour_anchor anchor, chrome::dock_rect& area, bool& scrolls) const noexcept
    {
        scrolls = anchor == tour_anchor::card || anchor == tour_anchor::card_switch;

        switch (anchor)
        {
        case tour_anchor::new_button: area = m_new.area(); return true;
        case tour_anchor::card: area = m_list.first_card(); return m_list.count() > 0;
        case tour_anchor::card_switch: area = m_list.first_switch(); return m_list.count() > 0;
        case tour_anchor::links: area = m_links.area(); return true;
        default: return false;
        }
    }

    void home_page::clicked(void* user, chrome::button& source) noexcept
    {
        auto& self = *static_cast<home_page*>(user);

        if (&source == &self.m_new)
            self.post(command::new_timer);
        else if (&source == &self.m_stop)
            self.post(command::stop_sound);
        else if (&source == &self.m_history)
            self.post(command::show_history);
        else
            self.post(command::show_settings);
    }

    void home_page::picked(void* user, command what, std::uint32_t id) noexcept
    {
        static_cast<home_page*>(user)->post(what, id);
    }
}
