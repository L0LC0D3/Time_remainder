#include "history_page.hpp"

#include "../core/text.hpp"

#include <algorithm>
#include <ctime>

namespace tr_app
{
    using i18n::str;

    void history_page::create() noexcept
    {
        m_back.set_style(chrome::button_style::flat);
        m_title.set_style(chrome::label_style::heading).set_align(chrome::label_align::right);
        m_list.set_source(&history_page::row, this, 0).set_follow(true).set_show_tag(false);

        for (chrome::button* b : {&m_back, &m_clear, &m_copy})
            b->set_on_click(&history_page::clicked, this);

        m_head_row.add(m_back);
        m_head_row.add(m_title).set_grow(1.0f).set_align(chrome::layout_align::center);
        m_head_box.add(m_head_row).set_align(chrome::layout_align::stretch);
        m_foot_row.add(m_clear).set_grow(1.0f);
        m_foot_row.add(m_copy).set_grow(1.0f);
        m_foot_box.add(m_foot_row).set_align(chrome::layout_align::stretch);
        add_head(m_back);
        add_head(m_title);
        add_body(m_list);
        add_foot(m_clear);
        add_foot(m_copy);
    }

    void history_page::retranslate() noexcept
    {
        m_back.set_label(i18n::tr(str::cmd_back));
        m_title.set_text(i18n::tr(str::cmd_history));
        m_clear.set_label(i18n::tr(str::cmd_clear));
        m_copy.set_label(i18n::tr(str::cmd_copy));
        m_list.set_empty_text(i18n::tr(str::log_empty)).set_name(i18n::tr(str::cmd_history));
        refresh();
    }

    void history_page::add(log_entry entry)
    {
        m_entries.push_back(std::move(entry));

        if (m_entries.size() > k_max_entries)
            m_entries.pop_front();

        m_list.set_count(static_cast<std::uint32_t>(m_entries.size()));
        refresh();
    }

    void history_page::clear() noexcept
    {
        m_entries.clear();
        m_list.clear_selection();
        m_list.set_count(0);
        refresh();
    }

    void history_page::row(void* user, std::uint32_t index, chrome::log_row& out) noexcept
    {
        auto& self = *static_cast<history_page*>(user);

        if (index >= self.m_entries.size())
            return;

        const log_entry& entry = self.m_entries[index];
        // The column for the time is narrow and of a fixed width.
        const std::time_t moment = static_cast<std::time_t>(entry.time);
        std::tm local{};
        localtime_s(&local, &moment);
        std::strftime(self.m_time, sizeof(self.m_time), "%H:%M:%S", &local);
        self.m_message = clipped(i18n::format(entry.text, {entry.first, entry.second}), 400);
        out.severity = entry.severity;
        out.time = self.m_time;
        out.text = self.m_message.c_str();
    }

    void history_page::clicked(void* user, chrome::button& source) noexcept
    {
        auto& self = *static_cast<history_page*>(user);
        self.post(&source == &self.m_back ? command::back : &source == &self.m_clear ? command::clear_log : command::copy_log);
    }

    void history_page::prepare(std::int32_t) noexcept
    {
        m_head_row.set_gap(chrome::draw::px(8));
        m_foot_row.set_gap(chrome::draw::px(8));
    }

    // The list takes all the room and scrolls by itself.
    std::int32_t history_page::arrange_body(void*, std::int32_t width, std::int32_t height) noexcept
    {
        const std::int32_t margin = chrome::draw::px(14);
        m_list.set_area({margin, 0, std::max(width - 2 * margin, 0), std::max(height - chrome::draw::px(8), 0)});
        return height;
    }
}
