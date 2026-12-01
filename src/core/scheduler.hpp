#pragma once

#include "model.hpp"

// When events are due. Plain functions over local wall-clock time, with the current time passed in, so they can be tested.
namespace tr_app::schedule
{
    // An event found later than this is "missed": it runs only when run_missed is set.
    inline constexpr std::int64_t k_grace_seconds = 90;

    // The moment of a local date and time, or 0 when the date does not exist.
    [[nodiscard]] std::int64_t local_moment(int year, int month, int day, int hour, int minute, int second) noexcept;
    [[nodiscard]] std::int64_t span_seconds(const timed_event& event) noexcept;
    // The first run after now for an event that starts now, or 0 when there is none.
    [[nodiscard]] std::int64_t first_run(const timed_event& event, std::int64_t now) noexcept;
    // Enables and computes the next run. false, with the event disabled, when it can never run.
    bool arm(timed_event& event, std::int64_t now) noexcept;
    void disarm(timed_event& event) noexcept;
    // true when the two differ in anything that decides when they run.
    [[nodiscard]] bool timing_differs(const timed_event& a, const timed_event& b) noexcept;

    enum class due_result
    {
        not_due,
        run,
        missed
    };

    // Looks at one event at a moment. When it was due, the event moves on to its next run, or is disabled.
    due_result poll(timed_event& event, std::int64_t now) noexcept;
}
