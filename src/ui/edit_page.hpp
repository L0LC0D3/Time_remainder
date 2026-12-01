#pragma once

#include "page.hpp"
#include "../core/model.hpp"

#include <chrome/controls/core/button.hpp>
#include <chrome/controls/core/checkbox.hpp>
#include <chrome/controls/core/dropdown.hpp>
#include <chrome/controls/core/label.hpp>
#include <chrome/controls/core/number_field.hpp>
#include <chrome/controls/core/separator.hpp>
#include <chrome/controls/core/text_area.hpp>
#include <chrome/controls/core/text_field.hpp>

#include <array>
#include <string>

namespace tr_app
{
    // The form for one timer. The few things most timers need come first, and the rest is behind "More options".
    class edit_page final : public page
    {
    public:
        void create() noexcept;
        void retranslate() noexcept;

        // Shows a timer, with nothing changed. fresh is one that is not in the list yet.
        void load(const timed_event& event, bool fresh) noexcept;
        void unload() noexcept;
        // 0 when no timer is shown.
        [[nodiscard]] std::uint32_t event_id() const noexcept { return m_loaded ? m_base.id : 0; }
        [[nodiscard]] bool fresh() const noexcept { return m_fresh; }
        // The timer as the form has it now, with the numbers still being typed taken in.
        [[nodiscard]] timed_event collect() noexcept;
        [[nodiscard]] bool dirty() noexcept { return m_loaded && collect() != m_original; }
        // The timer ran or was switched elsewhere. Unsaved changes stay.
        void sync_runtime(const timed_event& stored) noexcept;
        void set_error(const char* text) noexcept;
        void set_sound_file(const std::string& path) noexcept;

    protected:
        void prepare(std::int32_t width) noexcept override;
        std::int32_t arrange_body(void* dc, std::int32_t width, std::int32_t height) noexcept override;
        void edited() noexcept override { m_error = nullptr; }
        bool anchor_area(tour_anchor anchor, chrome::dock_rect& area, bool& scrolls) const noexcept override;

    private:
        enum caption : std::size_t
        {
            c_name,
            c_when,
            c_duration,
            c_date,
            c_time,
            c_days,
            c_volume,
            c_repeat,
            c_message,
            c_shell,
            c_work_dir,
            c_count
        };

        void build() noexcept;
        void commit_numbers() noexcept;
        [[nodiscard]] schedule_kind chosen_kind() const noexcept;
        static void clicked(void* user, chrome::button& source) noexcept;

        bool m_loaded{false};
        bool m_fresh{false};
        bool m_more_open{false};
        timed_event m_base;
        timed_event m_original;
        const char* m_error{nullptr};

        chrome::button m_back;
        chrome::label m_title;

        std::array<chrome::label, c_count> m_captions;
        chrome::text_field m_name;
        chrome::dropdown m_when;
        chrome::number_field m_span_hours, m_span_minutes, m_span_seconds;
        chrome::number_field m_year, m_month, m_day;
        chrome::number_field m_hour, m_minute;
        // The unit after each part of a duration, and the colon of a time.
        std::array<chrome::label, 3> m_units;
        chrome::label m_colon;
        std::array<chrome::layout_container, 3> m_parts{chrome::layout_container{chrome::layout_kind::row},
            chrome::layout_container{chrome::layout_kind::row}, chrome::layout_container{chrome::layout_kind::row}};
        std::array<chrome::button, 7> m_days;
        std::array<std::string, 7> m_day_names;

        chrome::separator m_actions;
        chrome::checkbox m_play_sound;
        chrome::dropdown m_sound;
        chrome::text_area m_file;
        chrome::button m_browse;
        chrome::checkbox m_run_command;
        chrome::text_area m_command;
        chrome::checkbox m_notify;

        chrome::button m_more;
        chrome::checkbox m_alert;
        chrome::checkbox m_run_missed;
        chrome::text_field m_message;
        chrome::number_field m_volume;
        chrome::number_field m_repeat;
        chrome::dropdown m_shell;
        chrome::text_field m_work_dir;
        chrome::checkbox m_hidden;

        chrome::label m_status;
        chrome::button m_save;
        chrome::button m_test;
        chrome::button m_delete;

        chrome::layout_container m_head_row{chrome::layout_kind::row};
        chrome::layout_container m_span_row{chrome::layout_kind::wrap};
        chrome::layout_container m_date_row{chrome::layout_kind::wrap};
        chrome::layout_container m_time_row{chrome::layout_kind::wrap};
        chrome::layout_container m_day_row{chrome::layout_kind::row};
        // The body is two columns, since one holds only so many children.
        chrome::layout_container m_basic{chrome::layout_kind::column};
        chrome::layout_container m_extra{chrome::layout_kind::column};
        chrome::layout_container m_foot_row{chrome::layout_kind::row};
    };
}
