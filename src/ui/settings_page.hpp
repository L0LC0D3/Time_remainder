#pragma once

#include "page.hpp"
#include "../core/i18n.hpp"
#include "../core/model.hpp"
#include "../version.hpp"

#include <chrome/controls/core/button.hpp>
#include <chrome/controls/core/checkbox.hpp>
#include <chrome/controls/core/dropdown.hpp>
#include <chrome/controls/core/label.hpp>

#include <algorithm>
#include <string>

namespace tr_app
{
    // The language, the look and how the program runs. Every change takes effect at once.
    class settings_page final : public page
    {
    public:
        void create() noexcept
        {
            m_back.set_style(chrome::button_style::flat);
            m_title.set_style(chrome::label_style::heading).set_align(chrome::label_align::right);
            m_language_caption.set_style(chrome::label_style::dim);
            m_about.set_style(chrome::label_style::dim).set_wrap(true);
            m_language.set_on_change(&settings_page::chose, this);

            for (std::size_t i = 0; i < i18n::language_count(); ++i)
                m_language.add_item(i18n::native_name(i));

            for (chrome::checkbox* box : {&m_dark, &m_tray, &m_autostart, &m_hidden})
                box->set_style(chrome::checkbox_style::switch_pill).set_on_change(&settings_page::changed, this);

            for (chrome::button* b : {&m_back, &m_open, &m_intro})
                b->set_on_click(&settings_page::clicked, this);

            m_head_row.add(m_back);
            m_head_row.add(m_title).set_grow(1.0f).set_align(chrome::layout_align::center);
            m_head_box.add(m_head_row).set_align(chrome::layout_align::stretch);
            add_head(m_back);
            add_head(m_title);

            for (chrome::control* item : std::initializer_list<chrome::control*>{&m_language_caption, &m_language, &m_dark, &m_tray,
                     &m_autostart, &m_hidden, &m_intro, &m_open, &m_about})
            {
                m_body_box.add(*item).set_align(chrome::layout_align::stretch);
                add_body(*item);
            }
        }

        void retranslate() noexcept
        {
            using i18n::str;
            m_back.set_label(i18n::tr(str::cmd_back));
            m_title.set_text(i18n::tr(str::cmd_settings));
            m_language_caption.set_text(i18n::tr(str::set_language));
            m_language.select(static_cast<std::int32_t>(i18n::current()));
            m_dark.set_label(i18n::tr(str::set_dark));
            m_tray.set_label(i18n::tr(str::set_tray));
            m_autostart.set_label(i18n::tr(str::set_autostart));
            m_hidden.set_label(i18n::tr(str::set_hidden));
            m_open.set_label(i18n::tr(str::set_open_data));
            m_intro.set_label(i18n::tr(str::set_intro));
            m_about_text = std::string(i18n::tr(str::app_title)) + " " TR_VERSION_TEXT ". " + i18n::tr(str::about_text);
            m_about.set_text(m_about_text.c_str());
            refresh();
        }

        // Shows the settings as they are.
        void set_values(const app_settings& settings, bool autostart) noexcept
        {
            m_dark.set_checked(settings.dark);
            m_tray.set_checked(settings.close_to_tray);
            m_hidden.set_checked(settings.start_minimized);
            m_autostart.set_checked(autostart);
            refresh();
        }

    protected:
        void prepare(std::int32_t) noexcept override { m_head_row.set_gap(chrome::draw::px(8)); }

        std::int32_t arrange_body(void* dc, std::int32_t width, std::int32_t height) noexcept override
        {
            const std::int32_t content = page::arrange_body(dc, width, height);
            m_language.set_bounds({0, 0, width, std::max(content, height)});
            return content;
        }

    private:
        static void chose(void* user, chrome::dropdown& source) noexcept
        {
            static_cast<settings_page*>(user)->post(command::language, source.selected());
        }

        static void changed(void* user, chrome::checkbox& source) noexcept
        {
            auto& self = *static_cast<settings_page*>(user);
            self.post(&source == &self.m_dark ? command::theme
                : &source == &self.m_tray ? command::close_to_tray
                : &source == &self.m_autostart ? command::autostart
                : command::start_minimized);
        }

        static void clicked(void* user, chrome::button& source) noexcept
        {
            auto& self = *static_cast<settings_page*>(user);
            self.post(&source == &self.m_back ? command::back
                : &source == &self.m_intro ? command::show_intro
                : command::open_data);
        }

        chrome::button m_back;
        chrome::label m_title;
        chrome::label m_language_caption;
        chrome::dropdown m_language;
        chrome::checkbox m_dark;
        chrome::checkbox m_tray;
        chrome::checkbox m_autostart;
        chrome::checkbox m_hidden;
        chrome::button m_open;
        chrome::button m_intro;
        chrome::label m_about;
        std::string m_about_text;
        chrome::layout_container m_head_row{chrome::layout_kind::row};
    };
}
