#pragma once

#include "model.hpp"

#include <filesystem>

// The settings and events as a UTF-8 text file of [sections] and key=value lines.
namespace tr_app::store
{
    [[nodiscard]] std::string serialize(const app_data& data);
    // Reads what it knows and skips what it does not. Values out of range are brought back into it.
    [[nodiscard]] app_data parse(const std::string& text);

    enum class load_result
    {
        loaded,
        // There is no file yet.
        absent,
        // The file is there but could not be read.
        failed
    };

    [[nodiscard]] load_result load(const std::filesystem::path& file, app_data& out);
    // Writes to a file beside the target and then renames it over, so a crash cannot leave half a file.
    [[nodiscard]] bool save(const std::filesystem::path& file, const app_data& data);
}
