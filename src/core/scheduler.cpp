#include "scheduler.hpp"

#include <algorithm>

namespace tr_app::schedule
{
    namespace
    {
        [[nodiscard]] std::tm local_of(std::int64_t moment) noexcept
        {
            const std::time_t value = static_cast<std::time_t>(moment);
            std::tm out{};
            localtime_s(&out, &value);
            return out;
        }

        [[nodiscard]] bool later_date(const std::tm& a, const std::tm& b) noexcept
        {
            return a.tm_year != b.tm_year ? a.tm_year > b.tm_year : a.tm_yday > b.tm_yday;
        }

        // The next daily or weekly run after now. With done set, only dates after that of done count, so that a time which
        // happens twice when the clocks go back does not run twice.
        [[nodiscard]] std::int64_t next_by_day(const timed_event& event, std::int64_t now, std::int64_t done) noexcept
        {
            const std::tm today = local_of(now);
            const std::tm last = local_of(done);

            for (int ahead = 0; ahead <= 15; ++ahead)
            {
                std::tm day = today;
                day.tm_mday += ahead;
                day.tm_hour = event.hour;
                day.tm_min = event.minute;
                day.tm_sec = event.second;
                day.tm_isdst = -1;
                const std::time_t moment = std::mktime(&day);

                if (moment == -1 || moment <= now || (done != 0 && !later_date(day, last)))
                    continue;

                // tm_wday counts from Sunday, the mask from Monday.
                if (event.kind == schedule_kind::weekly && (event.weekdays & (1u << ((day.tm_wday + 6) % 7))) == 0)
                    continue;

                return moment;
            }

            return 0;
        }
    }

    std::int64_t local_moment(int year, int month, int day, int hour, int minute, int second) noexcept
    {
        if (year < 1970 || year > 2999 || month < 1 || month > 12 || day < 1 || day > 31)
            return 0;

        std::tm value{};
        value.tm_year = year - 1900;
        value.tm_mon = month - 1;
        value.tm_mday = day;
        value.tm_hour = hour;
        value.tm_min = minute;
        value.tm_sec = second;
        value.tm_isdst = -1;
        const std::time_t moment = std::mktime(&value);

        // mktime carries the 31st of a short month over into the next one. Such a date does not exist.
        if (moment == -1 || value.tm_mon != month - 1 || value.tm_mday != day)
            return 0;

        return moment;
    }

    std::int64_t span_seconds(const timed_event& event) noexcept
    {
        return std::int64_t{event.span_hours} * 3600 + std::int64_t{event.span_minutes} * 60 + event.span_seconds;
    }

    std::int64_t first_run(const timed_event& event, std::int64_t now) noexcept
    {
        switch (event.kind)
        {
        case schedule_kind::once:
        {
            const std::int64_t moment = local_moment(event.year, event.month, event.day, event.hour, event.minute, event.second);
            return moment > now ? moment : 0;
        }

        case schedule_kind::countdown:
        case schedule_kind::interval:
        {
            const std::int64_t span = span_seconds(event);
            return span > 0 ? now + span : 0;
        }

        case schedule_kind::daily:
        case schedule_kind::weekly:
            return next_by_day(event, now, 0);

        default:
            return 0;
        }
    }

    bool arm(timed_event& event, std::int64_t now) noexcept
    {
        event.next = first_run(event, now);
        event.enabled = event.next != 0;
        return event.enabled;
    }

    void disarm(timed_event& event) noexcept
    {
        event.enabled = false;
        event.next = 0;
    }

    bool timing_differs(const timed_event& a, const timed_event& b) noexcept
    {
        return a.kind != b.kind || a.year != b.year || a.month != b.month || a.day != b.day || a.hour != b.hour ||
            a.minute != b.minute || a.second != b.second || a.span_hours != b.span_hours || a.span_minutes != b.span_minutes ||
            a.span_seconds != b.span_seconds || a.weekdays != b.weekdays;
    }

    due_result poll(timed_event& event, std::int64_t now) noexcept
    {
        if (!event.enabled)
            return due_result::not_due;

        if (event.next == 0)
        {
            arm(event, now);
            return due_result::not_due;
        }

        const std::int64_t span = span_seconds(event);

        if (now < event.next)
        {
            // The clock was set back, which would leave a repeating event waiting far longer than its period.
            if (event.kind == schedule_kind::interval && span > 0 && event.next - now > span)
                event.next = now + span;

            return due_result::not_due;
        }

        const std::int64_t due = event.next;
        const due_result result = now - due > k_grace_seconds && !event.run_missed ? due_result::missed : due_result::run;

        switch (event.kind)
        {
        case schedule_kind::interval:
            // The next slot of the same rhythm that is still ahead. Slots that went by are not made up one by one.
            if (span > 0)
                event.next = due + ((now - due) / span + 1) * span;
            else
                disarm(event);

            break;

        case schedule_kind::daily:
        case schedule_kind::weekly:
            event.next = next_by_day(event, now, due);

            if (event.next == 0)
                disarm(event);

            break;

        default:
            disarm(event);
            break;
        }

        if (result == due_result::run)
            event.last_run = now;

        return result;
    }
}
