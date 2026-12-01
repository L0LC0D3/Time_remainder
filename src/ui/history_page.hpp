#pragma once

#include "page.hpp"
#include "../core/i18n.hpp"

#include <chrome/controls/core/button.hpp>
#include <chrome/controls/core/label.hpp>
#include <chrome/controls/data/log_view.hpp>

#include <deque>
#include <string>

namespace tr_app
{
    // The values of an entry are kept apart from the words, so the history changes language with the rest.
    struct log_entry
    {
        std::int64_t time{0};
        // As chrome::log_row counts: 2 info, 3 warning, 4 error.
        std::uint8_t severity{2};
        i18n::str text{};
        std::string first;
        std::string second;
    };

    class history_page final : public page
    {
    public:
        void create() noexcept;
        void retranslate() noexcept;
        void add(log_entry entry);
        void clear() noexcept;
        void copy() noexcept { (void)m_list.copy_selection(); }

    protected:
        void prepare(std::int32_t width) noexcept override;
        std::int32_t arrange_body(void* dc, std::int32_t width, std::int32_t height) noexcept override;

    private:
        static constexpr std::size_t k_max_entries = 2000;

        static void row(void* user, std::uint32_t index, chrome::log_row& out) noexcept;
        static void clicked(void* user, chrome::button& source) noexcept;

        std::deque<log_entry> m_entries;
        chrome::button m_back;
        chrome::label m_title;
        chrome::log_view m_list;
        chrome::button m_clear;
        chrome::button m_copy;
        chrome::layout_container m_head_row{chrome::layout_kind::row};
        chrome::layout_container m_foot_row{chrome::layout_kind::row};
        char m_time[16]{};
        std::string m_message;
    };
}
