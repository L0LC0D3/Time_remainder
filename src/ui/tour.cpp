#include "tour.hpp"

#include <algorithm>

namespace tr_app
{
    using i18n::str;

    namespace
    {
        // Darkens a rectangle, letting what is there show through.
        void dim(HDC dc, std::int32_t x, std::int32_t y, std::int32_t width, std::int32_t height) noexcept
        {
            if (width <= 0 || height <= 0)
                return;

            const HDC black = CreateCompatibleDC(dc);
            const HBITMAP bitmap = CreateCompatibleBitmap(dc, 1, 1);
            const HGDIOBJ previous = SelectObject(black, bitmap);
            SetPixel(black, 0, 0, RGB(0, 0, 0));
            const BLENDFUNCTION blend{AC_SRC_OVER, 0, 165, 0};
            GdiAlphaBlend(dc, x, y, width, height, black, 0, 0, 1, 1, blend);
            SelectObject(black, previous);
            DeleteObject(bitmap);
            DeleteDC(black);
        }
    }

    void tour_overlay::create(chrome::dock_host& host, chrome::panel_id id, command_sink& sink) noexcept
    {
        m_host = &host;
        m_id = id;
        m_sink = &sink;
        m_skip.set_style(chrome::button_style::flat);
        m_next.set_style(chrome::button_style::primary);
        m_try.set_style(chrome::button_style::primary).set_icon(chrome::icon_kind::play);

        for (chrome::button* b : {&m_skip, &m_back, &m_next, &m_try, &m_done})
        {
            b->set_on_click(&tour_overlay::clicked, this);
            (void)m_set.add(*b);
        }
    }

    void tour_overlay::show(const tour_step& step, std::size_t number, std::size_t count) noexcept
    {
        m_step = step;
        m_number = number;
        m_count = count;
        m_active = true;
        m_host->invalidate_panel(m_id);
    }

    void tour_overlay::paint(void* dc, std::int32_t width, std::int32_t height, const chrome::dock_rect* spot) noexcept
    {
        using chrome::draw::px;
        const chrome::theme_colours& colours = chrome::theme();
        const HDC device = static_cast<HDC>(dc);
        chrome::dock_rect hole{};

        if (spot != nullptr)
        {
            const std::int32_t around = px(6);
            const std::int32_t left = std::max(spot->x - around, 0);
            const std::int32_t top = std::max(spot->y - around, 0);
            hole = {left, top, std::min(spot->x + spot->width + around, width) - left,
                std::min(spot->y + spot->height + around, height) - top};
            dim(device, 0, 0, width, hole.y);
            dim(device, 0, hole.y + hole.height, width, height - hole.y - hole.height);
            dim(device, 0, hole.y, hole.x, hole.height);
            dim(device, hole.x + hole.width, hole.y, width - hole.x - hole.width, hole.height);
            chrome::draw::outline(dc, hole, 8, colours.accent, 2.0f);
        }
        else
        {
            dim(device, 0, 0, width, height);
        }

        m_skip.set_label(i18n::tr(str::cmd_skip));
        m_back.set_label(i18n::tr(str::cmd_back));
        m_next.set_label(i18n::tr(str::cmd_next));
        m_try.set_label(i18n::tr(str::cmd_try));
        m_done.set_label(i18n::tr(str::cmd_done));
        m_skip.set_visible(!last());
        m_back.set_visible(m_number > 0);
        m_next.set_visible(!last());
        m_try.set_visible(last());
        m_done.set_visible(last());

        // The card: dots for how far along, a title, the words, and the buttons.
        const std::int32_t margin = px(14);
        const std::int32_t pad = px(16);
        const std::int32_t gap = px(10);
        const std::int32_t button = px(32);
        const std::int32_t card_width = std::max(width - 2 * margin, 1);
        const std::int32_t inner = std::max(card_width - 2 * pad, 1);
        const char* title = i18n::tr(m_step.title);
        const char* text = i18n::tr(m_step.text);
        const std::int32_t title_height = chrome::draw::text_height(dc, title, inner, chrome::draw::text_bold | chrome::draw::text_wrap);
        const std::int32_t text_height = chrome::draw::text_height(dc, text, inner, chrome::draw::text_wrap);
        // The last card stacks its buttons, since the words on them are long.
        const std::int32_t buttons = last() ? 3 * button + 2 * px(6) : button;
        const std::int32_t card_height = pad + px(8) + gap + title_height + px(6) + text_height + pad + buttons + pad;

        // Under the bright part when there is room, else over it, else wherever it covers least.
        const std::int32_t away = px(14);
        std::int32_t y = (height - card_height) / 2;
        std::int32_t pointer = 0;

        if (spot != nullptr)
        {
            const std::int32_t below = height - hole.y - hole.height;
            const std::int32_t above = hole.y;

            if (below >= card_height + away + px(4))
            {
                y = hole.y + hole.height + away;
                pointer = -1;
            }
            else if (above >= card_height + away + px(4))
            {
                y = hole.y - away - card_height;
                pointer = 1;
            }
            else
            {
                y = below >= above ? height - card_height - px(4) : px(4);
            }
        }

        y = std::clamp(y, 0, std::max(height - card_height, 0));
        const chrome::dock_rect card{margin, y, card_width, card_height};
        const std::uint32_t face = chrome::blend_colour(colours.panel, colours.text, 0.07f);
        chrome::draw::shadow(dc, card, 10, 14, 4, 0.5f);
        chrome::draw::rounded(dc, card, 10, face, colours.accent);

        // A small arrow from the card to what it is about.
        if (pointer != 0)
        {
            const float middle = static_cast<float>(std::clamp(hole.x + hole.width / 2, card.x + px(24), card.x + card.width - px(24)));
            const float base = static_cast<float>(pointer < 0 ? card.y + 1 : card.y + card.height - 1);
            const float tip = base + static_cast<float>(pointer * px(10));
            const float half = static_cast<float>(px(9));
            const chrome::draw::point arrow[3] = {{middle - half, base}, {middle, tip}, {middle + half, base}};
            chrome::draw::polygon(dc, arrow, 3, colours.accent);
        }

        std::int32_t row = card.y + pad;
        const float dot = static_cast<float>(px(3));
        const std::int32_t step = px(14);
        const std::int32_t dots = static_cast<std::int32_t>(m_count - 1) * step;

        for (std::size_t i = 0; i < m_count; ++i)
        {
            const std::uint32_t colour = i == m_number ? colours.accent : chrome::blend_colour(colours.text_dim, face, 0.55f);
            chrome::draw::disc(dc, static_cast<float>(card.x + (card.width - dots) / 2 + static_cast<std::int32_t>(i) * step),
                static_cast<float>(row + px(4)), i == m_number ? dot + 1.0f : dot, colour, colour, 0.0f);
        }

        row += px(8) + gap;
        chrome::draw::text(dc, {card.x + pad, row, inner, title_height}, title, colours.text,
            chrome::draw::text_bold | chrome::draw::text_wrap);
        row += title_height + px(6);
        chrome::draw::text(dc, {card.x + pad, row, inner, text_height}, text, colours.text, chrome::draw::text_wrap);
        row += text_height + pad;

        if (last())
        {
            m_try.set_area({card.x + pad, row, inner, button});
            m_done.set_area({card.x + pad, row + button + px(6), inner, button});
            m_back.set_style(chrome::button_style::flat);
            m_back.set_area({card.x + pad, row + 2 * (button + px(6)), inner, button});
        }
        else
        {
            m_back.set_style(chrome::button_style::standard);
            const std::int32_t next = std::max(m_next.preferred_size(dc).width, px(84));
            const std::int32_t back = std::max(m_back.preferred_size(dc).width, px(76));
            const std::int32_t right = card.x + card.width - pad;
            m_skip.set_area({card.x + pad - px(6), row, m_skip.preferred_size(dc).width, button});
            m_next.set_area({right - next, row, next, button});
            m_back.set_area({right - next - px(8) - back, row, back, button});
        }

        m_set.paint(dc);
    }

    void tour_overlay::mouse(const chrome::panel_mouse& mouse) noexcept
    {
        if (mouse.event != chrome::mouse_event::wheel && m_set.on_mouse(mouse))
            m_host->invalidate_panel(m_id);

        m_host->set_cursor(m_id, chrome::mouse_cursor::arrow);
        m_host->set_tooltip(m_id, nullptr, {});
    }

    void tour_overlay::key(std::uint32_t key) noexcept
    {
        if (key == VK_RETURN || key == VK_RIGHT || key == VK_SPACE)
            m_sink->post(last() ? command::tour_skip : command::tour_next);
        else if (key == VK_LEFT && m_number > 0)
            m_sink->post(command::tour_back);
        else if (key == VK_ESCAPE)
            m_sink->post(command::tour_skip);
    }

    void tour_overlay::clicked(void* user, chrome::button& source) noexcept
    {
        auto& self = *static_cast<tour_overlay*>(user);
        // Done and Skip both end the introduction.
        self.m_sink->post(&source == &self.m_next ? command::tour_next
            : &source == &self.m_back ? command::tour_back
            : &source == &self.m_try ? command::tour_try
            : command::tour_skip);
    }
}
