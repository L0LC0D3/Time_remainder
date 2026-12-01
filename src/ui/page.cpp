#include "page.hpp"

#include <algorithm>

namespace tr_app
{
    namespace
    {
        constexpr std::int32_t k_margin = 14;
        constexpr std::int32_t k_gap = 8;
    }

    void page::attach(chrome::dock_host& host, chrome::panel_id id, command_sink& sink) noexcept
    {
        m_host = &host;
        m_id = id;
        m_sink = &sink;
    }

    void page::post(command what, std::intptr_t argument) noexcept
    {
        if (m_sink != nullptr)
            m_sink->post(what, argument);
    }

    void page::refresh() noexcept
    {
        m_view.invalidate_content();

        if (m_host != nullptr)
            m_host->invalidate_panel(m_id);
    }

    std::int32_t page::arrange_body(void* dc, std::int32_t width, std::int32_t) noexcept
    {
        (void)m_body_box.arrange(dc, {0, 0, width, 0});
        return m_body_box.area().height;
    }

    void page::paint_content(void* user, void* dc, const chrome::view_range& band) noexcept
    {
        auto& self = *static_cast<page*>(user);
        self.m_body.set_view(band);
        self.m_body.paint(dc);
    }

    void page::paint(void* dc, std::int32_t width, std::int32_t height) noexcept
    {
        const std::int32_t margin = chrome::draw::px(k_margin);
        const std::int32_t gap = chrome::draw::px(k_gap);
        prepare(width);
        m_head_box.set_gap(gap).set_padding(margin, margin, margin, gap);
        m_body_box.set_gap(gap).set_padding(margin, gap, margin, margin);
        m_foot_box.set_gap(gap).set_padding(margin, gap, margin, margin);

        const std::int32_t head = m_head_box.empty() ? 0 : m_head_box.measure(dc, width).height;
        const std::int32_t foot = m_foot_box.empty() ? 0 : m_foot_box.measure(dc, width).height;
        m_top = std::min(head, height);
        m_bottom = std::max(height - foot, m_top);
        const std::int32_t room = m_bottom - m_top;

        m_view.set_viewport({0, m_top, width, room});
        m_view.set_content_height(arrange_body(dc, width, room));

        chrome::dock_rect target{};
        bool scrolls = false;

        // What is pointed at is brought into view before the body is drawn.
        if (m_anchor != tour_anchor::none && anchor_area(m_anchor, target, scrolls) && scrolls)
            m_view.reveal({target.x, target.y - gap, target.width, target.height + 2 * gap}, false);

        m_view.paint_content(dc, &page::paint_content, this);
        m_view.paint_bar(dc);

        const std::uint32_t rule = chrome::blend_colour(chrome::theme().panel, 0x000000, 0.2f);

        if (head > 0)
        {
            (void)m_head_box.arrange(dc, {0, 0, width, 0});
            m_head.paint(dc);
        }

        if (foot > 0)
        {
            (void)m_foot_box.arrange(dc, {0, m_bottom, width, 0});
            chrome::draw::fill(dc, {0, m_bottom, width, 1}, rule);
            m_foot.paint(dc);
        }

        m_has_spot = m_anchor != tour_anchor::none && anchor_area(m_anchor, target, scrolls);

        if (m_has_spot)
        {
            if (scrolls)
                target.y += m_top - m_view.offset();

            m_spot = target;
        }
    }

    bool page::shown() const noexcept { return m_host != nullptr; }

    void page::follow(const chrome::control_set& set, const chrome::panel_mouse& mouse, std::int32_t scrolled) noexcept
    {
        const chrome::control* hot = set.hovered();
        const chrome::control* owner = set.pressed() != nullptr ? set.pressed() : hot;
        m_host->set_cursor(m_id, owner != nullptr && mouse.event != chrome::mouse_event::leave
            ? owner->cursor_at(mouse.x, mouse.y + scrolled) : chrome::mouse_cursor::arrow);
        chrome::dock_rect where = hot != nullptr ? hot->tooltip_area() : chrome::dock_rect{};
        where.y -= scrolled;
        m_host->set_tooltip(m_id, hot != nullptr ? hot->tooltip() : nullptr, where);

        if (m_body.animating() || m_view.animating())
            m_host->request_frames(m_id);
    }

    void page::leave(chrome::control_set& set, const chrome::panel_mouse& mouse) noexcept
    {
        if (set.hovered() == nullptr)
            return;

        chrome::panel_mouse away = mouse;
        away.event = chrome::mouse_event::leave;

        if (set.on_mouse(away))
            refresh();
    }

    void page::mouse(const chrome::panel_mouse& mouse) noexcept
    {
        if (!shown())
            return;

        // The header and footer get what happens over them, and the release of a press that began on them.
        const bool body_held = m_body.pressed() != nullptr || m_view.captures();
        const bool leaving = mouse.event == chrome::mouse_event::leave;
        chrome::control_set* fixed = nullptr;

        if (m_head.pressed() != nullptr || (!body_held && !leaving && mouse.y < m_top))
            fixed = &m_head;
        else if (m_foot.pressed() != nullptr || (!body_held && !leaving && mouse.y >= m_bottom))
            fixed = &m_foot;

        if (fixed != &m_head)
            leave(m_head, mouse);

        if (fixed != &m_foot)
            leave(m_foot, mouse);

        if (fixed != nullptr)
        {
            // Leaving the body takes its focus away, so a number being typed is taken in.
            if (mouse.event == chrome::mouse_event::down)
                m_body.blur();

            chrome::panel_mouse away = mouse;
            away.y += m_view.offset() - m_top;
            leave(m_body, away);

            if (fixed->on_mouse(mouse))
                refresh();

            follow(*fixed, mouse, 0);
            return;
        }

        chrome::panel_mouse inner = mouse;
        // The body is laid out from 0 and shown from below the header, so a point moves by both.
        const std::int32_t shift = m_view.offset() - m_top;
        inner.y += shift;

        // The wheel goes to an open list or a box that scrolls itself, and otherwise moves the body.
        if (mouse.event == chrome::mouse_event::wheel && m_view.contains(mouse.x, mouse.y) && m_body.on_wheel(inner))
        {
            refresh();
            follow(m_body, mouse, shift);
            return;
        }

        bool repaint = m_view.on_mouse(mouse);

        if (mouse.event != chrome::mouse_event::wheel)
        {
            const bool inside = m_view.contains(mouse.x, mouse.y) && !m_view.captures();
            const bool release = mouse.event == chrome::mouse_event::up || leaving;

            if (!inside && !release)
                inner.event = chrome::mouse_event::leave;

            if ((inside || release || mouse.event == chrome::mouse_event::move) && m_body.on_mouse(inner))
            {
                if (mouse.event == chrome::mouse_event::up)
                    edited();

                repaint = true;
            }
        }

        if (repaint)
            refresh();

        follow(m_body, mouse, shift);
    }

    bool page::key(std::uint32_t key, bool ctrl, bool shift, bool alt) noexcept
    {
        if (!shown())
            return false;

        if (!m_body.on_key(key, ctrl, shift, alt))
            return !ctrl && !shift && !alt && shortcut(key);

        if (const chrome::control* field = m_body.focused())
            m_view.reveal(field->area(), true);

        edited();
        refresh();

        if (m_body.animating() || m_view.animating())
            m_host->request_frames(m_id);

        return true;
    }

    void page::character(std::uint32_t code) noexcept
    {
        if (!shown() || m_body.focused() == nullptr)
            return;

        m_body.on_char(code);
        edited();
        refresh();
    }

    void page::blur() noexcept
    {
        m_body.blur();
        refresh();
    }

    bool page::frame(std::uint64_t now_ms) noexcept
    {
        const std::int32_t before = m_view.offset();
        const bool scrolling = m_view.animate(now_ms);
        const bool more = m_body.animate(now_ms);
        const bool controls = m_body.take_dirty();

        if (controls)
            m_view.invalidate_content();

        m_frame_dirty = controls || m_view.offset() != before;
        return more || scrolling;
    }

    void main_panel::show(page& next) noexcept
    {
        if (m_page != &next && m_page != nullptr)
        {
            chrome::panel_mouse away;
            away.event = chrome::mouse_event::leave;
            m_page->mouse(away);
            m_page->blur();
        }

        m_page = &next;
        m_host->set_tooltip(m_id, nullptr, {});
        next.refresh();

        // A switch that is part way, or a caret, needs frames from the start.
        if (next.m_body.animating())
            m_host->request_frames(m_id);
    }

    void main_panel::on_paint(void* dc, std::int32_t width, std::int32_t height) noexcept
    {
        if (m_page != nullptr)
            m_page->paint(dc, width, height);

        if (covered())
            m_overlay->paint(dc, width, height, m_page != nullptr ? m_page->spot() : nullptr);
    }

    void main_panel::on_mouse(const chrome::panel_mouse& mouse) noexcept
    {
        if (covered())
            m_overlay->mouse(mouse);
        else if (m_page != nullptr)
            m_page->mouse(mouse);
    }

    bool main_panel::on_key(std::uint32_t key, bool ctrl, bool shift, bool alt) noexcept
    {
        if (covered())
        {
            m_overlay->key(key);
            return true;
        }

        return m_page != nullptr && m_page->key(key, ctrl, shift, alt);
    }

    void main_panel::on_char(std::uint32_t code) noexcept
    {
        if (m_page != nullptr && !covered())
            m_page->character(code);
    }

    void main_panel::on_focus(bool gained) noexcept
    {
        if (!gained && m_page != nullptr)
            m_page->blur();
    }

    bool main_panel::on_frame(std::uint64_t now_ms) noexcept { return m_page != nullptr && m_page->frame(now_ms); }

    bool main_panel::frame_dirty() const noexcept { return m_page == nullptr || m_page->frame_dirty(); }
}
