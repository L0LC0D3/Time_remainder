#include "edit_page.hpp"

#include "../core/i18n.hpp"
#include "../core/text.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

namespace tr_app
{
    using i18n::str;

    namespace
    {
        // The order of the choices under "When", the most common first.
        constexpr std::array<schedule_kind, 5> k_kinds{schedule_kind::countdown, schedule_kind::once, schedule_kind::daily,
            schedule_kind::weekly, schedule_kind::interval};

        void number(chrome::number_field& field, int low, int high, int width) noexcept
        {
            field.set_range(low, high).set_decimals(0).set_step(1).set_width(width);
        }

        [[nodiscard]] int whole(const chrome::number_field& field) noexcept
        {
            return static_cast<int>(std::lround(field.value()));
        }

        [[nodiscard]] std::string field_text(const chrome::text_field& field)
        {
            char out[1024]{};
            field.get_text(out, sizeof(out));
            return out;
        }

        [[nodiscard]] std::string area_text(const chrome::text_area& area)
        {
            std::vector<char> out(chrome::text_area::k_capacity * 4);
            area.get_text(out.data(), static_cast<std::int32_t>(out.size()));
            return out.data();
        }
    }

    void edit_page::create() noexcept
    {
        number(m_span_hours, 0, 9999, 66);
        number(m_span_minutes, 0, 59, 56);
        number(m_span_seconds, 0, 59, 56);
        number(m_year, 1970, 2999, 90);
        number(m_month, 1, 12, 70);
        number(m_day, 1, 31, 70);
        number(m_hour, 0, 23, 66);
        number(m_minute, 0, 59, 66);
        number(m_volume, 0, 100, 100);
        m_volume.set_step(5);
        number(m_repeat, 0, 100, 100);

        m_colon.set_text(":");

        m_command.set_width(0).set_rows(3).set_wrap(true);
        m_file.set_width(0).set_rows(2).set_wrap(true);

        for (chrome::checkbox* box : {&m_play_sound, &m_run_command, &m_notify, &m_alert, &m_run_missed, &m_hidden})
            box->set_style(chrome::checkbox_style::switch_pill);

        for (chrome::button& day : m_days)
            day.set_toggle(true);

        m_title.set_style(chrome::label_style::heading).set_align(chrome::label_align::right);
        m_back.set_style(chrome::button_style::flat);
        m_more.set_style(chrome::button_style::flat);
        m_status.set_style(chrome::label_style::error).set_wrap(true);
        m_save.set_style(chrome::button_style::primary);
        m_delete.set_icon(chrome::icon_kind::trash);

        for (chrome::button* b : {&m_back, &m_browse, &m_more, &m_save, &m_test, &m_delete})
            b->set_on_click(&edit_page::clicked, this);

        build();
    }

    void edit_page::build() noexcept
    {
        using chrome::layout_align;

        m_head_row.add(m_back);
        m_head_row.add(m_title).set_grow(1.0f).set_align(layout_align::center);
        m_head_box.add(m_head_row).set_align(layout_align::stretch);
        add_head(m_back);
        add_head(m_title);

        // A control that takes the width of the column.
        const auto wide = [this](chrome::layout_container& box, chrome::control& item) {
            box.add(item).set_align(layout_align::stretch);
            add_body(item);
        };
        const auto plain = [this](chrome::layout_container& box, chrome::control& item) {
            box.add(item).set_align(layout_align::start);
            add_body(item);
        };
        const auto titled = [&](chrome::layout_container& box, caption c) { wide(box, m_captions[c]); };
        const auto fields = [this](chrome::layout_container& box, chrome::layout_container& line,
                                std::initializer_list<chrome::control*> items) {
            for (chrome::control* item : items)
            {
                line.add(*item);
                add_body(*item);
            }

            box.add(line).set_align(layout_align::stretch);
        };

        titled(m_basic, c_name);
        wide(m_basic, m_name);
        titled(m_basic, c_when);
        wide(m_basic, m_when);
        titled(m_basic, c_duration);
        // Each part of a duration has its unit right after it, and stays with it if the row wraps.
        chrome::number_field* const spans[] = {&m_span_hours, &m_span_minutes, &m_span_seconds};

        for (std::size_t i = 0; i < m_parts.size(); ++i)
        {
            m_parts[i].add(*spans[i]);
            m_parts[i].add(m_units[i]).set_align(layout_align::center);
            add_body(*spans[i]);
            add_body(m_units[i]);
            m_span_row.add(m_parts[i]);
        }

        m_basic.add(m_span_row).set_align(layout_align::stretch);
        titled(m_basic, c_date);
        fields(m_basic, m_date_row, {&m_year, &m_month, &m_day});
        titled(m_basic, c_time);
        m_time_row.add(m_hour);
        m_time_row.add(m_colon).set_align(layout_align::center);
        m_time_row.add(m_minute);
        add_body(m_hour);
        add_body(m_colon);
        add_body(m_minute);
        m_basic.add(m_time_row).set_align(layout_align::stretch);
        titled(m_basic, c_days);

        for (chrome::button& day : m_days)
        {
            m_day_row.add(day);
            add_body(day);
        }

        m_basic.add(m_day_row).set_align(layout_align::stretch);

        wide(m_basic, m_actions);
        wide(m_basic, m_play_sound);
        wide(m_basic, m_sound);
        wide(m_basic, m_file);
        plain(m_basic, m_browse);
        wide(m_basic, m_run_command);
        wide(m_basic, m_command);
        wide(m_basic, m_notify);
        plain(m_basic, m_more);

        wide(m_extra, m_alert);
        wide(m_extra, m_run_missed);
        titled(m_extra, c_message);
        wide(m_extra, m_message);
        titled(m_extra, c_volume);
        plain(m_extra, m_volume);
        titled(m_extra, c_repeat);
        plain(m_extra, m_repeat);
        titled(m_extra, c_shell);
        wide(m_extra, m_shell);
        titled(m_extra, c_work_dir);
        wide(m_extra, m_work_dir);
        wide(m_extra, m_hidden);

        m_body_box.add(m_basic).set_align(layout_align::stretch);
        m_body_box.add(m_extra).set_align(layout_align::stretch);

        m_foot_box.add(m_status);
        m_foot_box.add(m_save).set_align(layout_align::stretch);
        m_foot_row.add(m_test).set_grow(1.0f);
        m_foot_row.add(m_delete).set_grow(1.0f);
        m_foot_box.add(m_foot_row).set_align(layout_align::stretch);

        for (chrome::control* item : std::initializer_list<chrome::control*>{&m_status, &m_save, &m_test, &m_delete})
            add_foot(*item);
    }

    void edit_page::retranslate() noexcept
    {
        constexpr str captions[c_count] = {str::ed_name, str::ed_when, str::ed_duration, str::ed_date, str::ed_time, str::ed_days,
            str::ed_volume, str::ed_repeat, str::ed_message, str::ed_shell, str::ed_work_dir};

        for (std::size_t i = 0; i < c_count; ++i)
            m_captions[i].set_text(i18n::tr(captions[i])).set_style(chrome::label_style::dim);

        // The items of a list are given again, and the choice kept.
        const auto items = [](chrome::dropdown& list, std::initializer_list<str> texts) {
            const std::int32_t chosen = list.selected();
            list.close();
            list.clear_items();

            for (const str s : texts)
                list.add_item(i18n::tr(s));

            list.select(chosen < 0 ? 0 : chosen);
        };

        items(m_when, {str::kind_countdown, str::kind_once, str::kind_daily, str::kind_weekly, str::kind_interval});
        items(m_sound, {str::snd_beep, str::snd_chime, str::snd_alarm, str::snd_bell, str::snd_file});
        items(m_shell, {str::shell_cmd, str::shell_powershell, str::shell_direct});

        m_units[0].set_text(i18n::tr(str::unit_h));
        m_units[1].set_text(i18n::tr(str::unit_m));
        m_units[2].set_text(i18n::tr(str::unit_s));

        for (std::size_t i = 0; i < m_days.size(); ++i)
        {
            m_day_names[i] = i18n::weekday_short(static_cast<int>(i));
            m_days[i].set_label(m_day_names[i].c_str());
        }

        m_back.set_label(i18n::tr(str::cmd_back));
        m_actions.set_label(i18n::tr(str::ed_actions));
        m_play_sound.set_label(i18n::tr(str::ed_play_sound));
        m_browse.set_label(i18n::tr(str::cmd_browse));
        m_run_command.set_label(i18n::tr(str::ed_run_command));
        m_command.set_tooltip(i18n::tr(str::ed_command_tip));
        m_notify.set_label(i18n::tr(str::ed_notify));
        m_alert.set_label(i18n::tr(str::ed_alert));
        m_run_missed.set_label(i18n::tr(str::ed_run_missed));
        m_work_dir.set_placeholder(i18n::tr(str::ed_work_dir_hint));
        m_hidden.set_label(i18n::tr(str::ed_hidden));
        m_save.set_label(i18n::tr(str::cmd_save_start));
        m_test.set_label(i18n::tr(str::cmd_test));
        m_delete.set_label(i18n::tr(str::cmd_delete));
        m_error = nullptr;
        refresh();
    }

    void edit_page::load(const timed_event& e, bool fresh) noexcept
    {
        m_body.blur();
        m_base = e;
        m_loaded = true;
        m_fresh = fresh;
        m_more_open = false;
        m_error = nullptr;
        m_name.set_text(e.name.c_str());
        m_when.close();

        for (std::size_t i = 0; i < k_kinds.size(); ++i)
        {
            if (k_kinds[i] == e.kind)
                m_when.select(static_cast<std::int32_t>(i));
        }

        m_span_hours.set_value(e.span_hours);
        m_span_minutes.set_value(e.span_minutes);
        m_span_seconds.set_value(e.span_seconds);
        m_year.set_value(e.year);
        m_month.set_value(e.month);
        m_day.set_value(e.day);
        m_hour.set_value(e.hour);
        m_minute.set_value(e.minute);

        for (std::size_t i = 0; i < m_days.size(); ++i)
            m_days[i].set_checked((e.weekdays & (1u << i)) != 0);

        m_play_sound.set_checked(e.play_sound);
        m_sound.close();
        m_sound.select(static_cast<int>(e.sound));
        m_file.set_text(e.sound_file.c_str());
        m_run_command.set_checked(e.run_command);
        m_command.set_text(e.command.c_str());
        m_notify.set_checked(e.notify);
        m_alert.set_checked(e.alert);
        m_run_missed.set_checked(e.run_missed);
        m_message.set_text(e.message.c_str());
        m_volume.set_value(e.volume);
        m_repeat.set_value(e.repeat);
        m_shell.close();
        m_shell.select(static_cast<int>(e.shell));
        m_work_dir.set_text(e.work_dir.c_str());
        m_hidden.set_checked(e.hidden);
        // The fields may tidy what they are given, so changes are measured against what they now hold.
        m_original = collect();
        scroll_to_top();
        refresh();
    }

    void edit_page::unload() noexcept
    {
        m_body.blur();
        m_loaded = false;
        m_error = nullptr;
    }

    void edit_page::commit_numbers() noexcept
    {
        for (chrome::number_field* f : {&m_span_hours, &m_span_minutes, &m_span_seconds, &m_year, &m_month, &m_day, &m_hour,
                 &m_minute, &m_volume, &m_repeat})
            (void)f->commit();
    }

    schedule_kind edit_page::chosen_kind() const noexcept
    {
        return k_kinds[static_cast<std::size_t>(std::clamp(m_when.selected(), 0, static_cast<int>(k_kinds.size()) - 1))];
    }

    timed_event edit_page::collect() noexcept
    {
        commit_numbers();
        timed_event e = m_base;
        e.name = field_text(m_name);
        e.kind = chosen_kind();
        e.span_hours = whole(m_span_hours);
        e.span_minutes = whole(m_span_minutes);
        e.span_seconds = whole(m_span_seconds);
        e.year = whole(m_year);
        e.month = whole(m_month);
        e.day = whole(m_day);
        e.hour = whole(m_hour);
        e.minute = whole(m_minute);
        e.weekdays = 0;

        for (std::size_t i = 0; i < m_days.size(); ++i)
        {
            if (m_days[i].checked())
                e.weekdays |= 1u << i;
        }

        e.play_sound = m_play_sound.checked();
        e.sound = static_cast<sound_kind>(std::max(m_sound.selected(), 0));
        e.sound_file = area_text(m_file);
        // A path is one line, however it was pasted.
        std::erase_if(e.sound_file, [](char c) { return c == '\r' || c == '\n' || c == '"'; });
        e.run_command = m_run_command.checked();
        e.command = area_text(m_command);
        e.notify = m_notify.checked();
        e.alert = m_alert.checked();
        e.run_missed = m_run_missed.checked();
        e.message = field_text(m_message);
        e.volume = whole(m_volume);
        e.repeat = whole(m_repeat);
        e.shell = static_cast<shell_kind>(std::max(m_shell.selected(), 0));
        e.work_dir = field_text(m_work_dir);
        e.hidden = m_hidden.checked();
        return e;
    }

    void edit_page::sync_runtime(const timed_event& stored) noexcept
    {
        if (!m_loaded || stored.id != m_base.id)
            return;

        for (timed_event* e : {&m_base, &m_original})
        {
            e->enabled = stored.enabled;
            e->next = stored.next;
            e->last_run = stored.last_run;
        }
    }

    void edit_page::set_error(const char* text) noexcept
    {
        m_error = text;
        refresh();
    }

    void edit_page::set_sound_file(const std::string& path) noexcept
    {
        m_file.set_text(path.c_str());
        refresh();
    }

    void edit_page::prepare(std::int32_t width) noexcept
    {
        const std::int32_t gap = chrome::draw::px(8);
        const schedule_kind kind = chosen_kind();
        const bool spanned = kind == schedule_kind::countdown || kind == schedule_kind::interval;
        const bool dated = kind == schedule_kind::once;
        const bool timed = dated || kind == schedule_kind::daily || kind == schedule_kind::weekly;
        const bool weekly = kind == schedule_kind::weekly;
        const bool sound = m_play_sound.checked();
        const bool from_file = sound && m_sound.selected() == static_cast<int>(sound_kind::file);
        const bool command_on = m_run_command.checked();

        m_title.set_text(i18n::tr(m_fresh ? str::title_new : str::title_edit));
        m_more.set_label(i18n::tr(m_more_open ? str::cmd_less : str::cmd_more));

        const auto show = [](std::initializer_list<chrome::control*> items, bool shown) {
            for (chrome::control* item : items)
                item->set_visible(shown);
        };

        show({&m_captions[c_duration], &m_span_hours, &m_span_minutes, &m_span_seconds, &m_units[0], &m_units[1], &m_units[2]},
            spanned);
        m_span_row.set_visible(spanned);
        show({&m_captions[c_date], &m_year, &m_month, &m_day}, dated);
        m_date_row.set_visible(dated);
        show({&m_captions[c_time], &m_hour, &m_colon, &m_minute}, timed);
        m_time_row.set_visible(timed);
        show({&m_captions[c_days]}, weekly);
        m_day_row.set_visible(weekly);

        for (chrome::button& day : m_days)
            day.set_visible(weekly);

        show({&m_sound}, sound);
        show({&m_file, &m_browse}, from_file);
        show({&m_command}, command_on);

        m_extra.set_visible(m_more_open);
        show({&m_alert, &m_run_missed, &m_captions[c_message], &m_message}, m_more_open);
        show({&m_captions[c_volume], &m_volume, &m_captions[c_repeat], &m_repeat}, m_more_open && sound);
        show({&m_captions[c_shell], &m_shell, &m_captions[c_work_dir], &m_work_dir, &m_hidden}, m_more_open && command_on);

        // A control that went out of sight lets go of the keyboard.
        if (const chrome::control* focus = m_body.focused(); focus != nullptr && !focus->visible())
            m_body.blur();

        for (chrome::layout_container* box : {&m_basic, &m_extra, &m_head_row, &m_span_row, &m_date_row, &m_time_row, &m_foot_row})
            box->set_gap(gap);

        m_span_row.set_gap(chrome::draw::px(14));

        for (chrome::layout_container& part : m_parts)
            part.set_gap(chrome::draw::px(5));

        // Seven days share the width evenly.
        const std::int32_t between = chrome::draw::px(4);
        const std::int32_t each = std::max((width - 2 * chrome::draw::px(14) - 6 * between) / 7, 1);
        m_day_row.set_gap(between).clear();

        for (chrome::button& day : m_days)
            m_day_row.add(day).set_size(each, 0);

        if (m_error != nullptr)
            m_status.set_text(m_error);

        m_status.set_visible(m_error != nullptr);
        m_delete.set_visible(!m_fresh);
    }

    std::int32_t edit_page::arrange_body(void* dc, std::int32_t width, std::int32_t height) noexcept
    {
        const std::int32_t content = page::arrange_body(dc, width, height);
        // An open list stays inside the form, so near the bottom it opens upward.
        const chrome::dock_rect bounds{0, 0, width, std::max(content, height)};

        for (chrome::dropdown* list : {&m_when, &m_sound, &m_shell})
            list->set_bounds(bounds);

        return content;
    }

    bool edit_page::anchor_area(tour_anchor anchor, chrome::dock_rect& area, bool& scrolls) const noexcept
    {
        // From the top of one control to the bottom of another, as wide as the form.
        const auto from_to = [this, &area](const chrome::control& first, const chrome::control& last) {
            const chrome::dock_rect& top = first.area();
            const chrome::dock_rect& bottom = last.area();
            area = {m_basic.area().x, top.y, m_basic.area().width, bottom.y + bottom.height - top.y};
            return true;
        };

        scrolls = anchor != tour_anchor::save;

        switch (anchor)
        {
        case tour_anchor::when: return from_to(m_captions[c_name], m_span_hours);
        case tour_anchor::actions: return from_to(m_actions, m_notify);
        case tour_anchor::more: area = m_more.area(); return true;

        case tour_anchor::save:
        {
            const chrome::dock_rect& top = m_save.area();
            const chrome::dock_rect& bottom = m_test.area();
            area = {top.x, top.y, top.width, bottom.y + bottom.height - top.y};
            return true;
        }

        default: return false;
        }
    }

    void edit_page::clicked(void* user, chrome::button& source) noexcept
    {
        auto& self = *static_cast<edit_page*>(user);

        if (&source == &self.m_back)
            self.post(command::back);
        else if (&source == &self.m_browse)
            self.post(command::browse_file);
        else if (&source == &self.m_save)
            self.post(command::save);
        else if (&source == &self.m_test)
            self.post(command::test);
        else if (&source == &self.m_delete)
            self.post(command::remove);
        else
        {
            self.m_more_open = !self.m_more_open;
            self.refresh();
        }
    }
}
