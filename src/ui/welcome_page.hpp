#pragma once

#include "page.hpp"
#include "../core/i18n.hpp"

#include <chrome/app_icon.hpp>
#include <chrome/controls/core/button.hpp>
#include <chrome/controls/core/label.hpp>

#include <algorithm>
#include <array>

namespace tr_app
{
    // The program's icon, large and in the middle.
    class app_picture final : public chrome::control
    {
    public:
        [[nodiscard]] chrome::control_size preferred_size(void*) const noexcept override
        {
            return {chrome::draw::px(k_size), chrome::draw::px(k_size)};
        }

        [[nodiscard]] bool fills_row() const noexcept override { return true; }

        void paint(void* dc) const noexcept override
        {
            const int size = chrome::draw::px(k_size);

            if (const HICON icon = chrome::app_icon(size, size))
                DrawIconEx(static_cast<HDC>(dc), area().x + (area().width - size) / 2, area().y, icon, size, size, 0, nullptr, DI_NORMAL);
        }

    private:
        static constexpr std::int32_t k_size = 72;
    };

    // The first screen of all: the language, each by its own name. Choosing one changes the text at once.
    class welcome_page final : public page
    {
    public:
        void create() noexcept
        {
            m_title.set_style(chrome::label_style::heading).set_wrap(true).set_align(chrome::label_align::center);
            m_choose.set_style(chrome::label_style::dim).set_wrap(true).set_align(chrome::label_align::center);
            m_continue.set_style(chrome::button_style::primary).set_on_click(&welcome_page::clicked, this);

            for (chrome::control* item : std::initializer_list<chrome::control*>{&m_picture, &m_title, &m_choose})
            {
                m_head_box.add(*item).set_align(chrome::layout_align::stretch);
                add_head(*item);
            }

            m_count = std::min(i18n::language_count(), m_languages.size());

            for (std::size_t i = 0; i < m_count; ++i)
            {
                m_languages[i].set_label(i18n::native_name(i)).set_toggle(true).set_on_click(&welcome_page::clicked, this);
                add_body(m_languages[i]);
            }

            add_foot(m_continue);
        }

        void retranslate() noexcept
        {
            m_title.set_text(i18n::tr(i18n::str::welcome_title));
            m_choose.set_text(i18n::tr(i18n::str::welcome_choose));
            m_continue.set_label(i18n::tr(i18n::str::cmd_continue));
            refresh();
        }

    protected:
        void prepare(std::int32_t) noexcept override
        {
            // The sizes depend on the scale, so the buttons are placed here.
            m_body_box.clear();

            for (std::size_t i = 0; i < m_count; ++i)
            {
                m_languages[i].set_checked(i == i18n::current());
                m_body_box.add(m_languages[i]).set_align(chrome::layout_align::stretch).set_size(0, chrome::draw::px(36));
            }

            m_foot_box.clear();
            m_foot_box.add(m_continue).set_align(chrome::layout_align::stretch).set_size(0, chrome::draw::px(40));
        }

        bool shortcut(std::uint32_t key) noexcept override
        {
            const std::size_t at = i18n::current();

            if (key == VK_UP && at > 0)
                post(command::language, static_cast<std::intptr_t>(at - 1));
            else if (key == VK_DOWN && at + 1 < m_count)
                post(command::language, static_cast<std::intptr_t>(at + 1));
            else if (key == VK_RETURN)
                post(command::intro_continue);
            else
                return false;

            return true;
        }

    private:
        static void clicked(void* user, chrome::button& source) noexcept
        {
            auto& self = *static_cast<welcome_page*>(user);

            if (&source == &self.m_continue)
            {
                self.post(command::intro_continue);
                return;
            }

            for (std::size_t i = 0; i < self.m_count; ++i)
            {
                if (&self.m_languages[i] == &source)
                    self.post(command::language, static_cast<std::intptr_t>(i));
            }
        }

        // As many as a layout holds, which is as many as there can be languages.
        static constexpr std::size_t k_max = chrome::layout_container::k_max_children;

        app_picture m_picture;
        chrome::label m_title;
        chrome::label m_choose;
        std::array<chrome::button, k_max> m_languages;
        std::size_t m_count{0};
        chrome::button m_continue;
    };
}
