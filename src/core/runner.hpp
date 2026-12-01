#pragma once

#include "model.hpp"

#include <string>
#include <vector>

namespace tr_app
{
    // Starts the commands of events and watches them until they end. Closing the program leaves them running.
    class command_runner
    {
    public:
        struct started
        {
            bool ok{false};
            unsigned long process_id{0};
            std::string error;
        };

        struct finished
        {
            std::string name;
            unsigned long code{0};
        };

        command_runner() = default;
        command_runner(const command_runner&) = delete;
        command_runner& operator=(const command_runner&) = delete;
        ~command_runner();

        [[nodiscard]] started start(const timed_event& event);
        // The commands that ended since the last call.
        [[nodiscard]] std::vector<finished> collect();

        // The command line a start would use, and the program it names, empty when the line itself says. For tests too.
        static void build_command_line(const timed_event& event, std::wstring& program, std::wstring& line);

    private:
        struct child
        {
            void* process{nullptr};
            std::string name;
        };

        std::vector<child> m_children;
    };
}
