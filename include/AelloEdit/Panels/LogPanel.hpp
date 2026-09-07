/**
 * @file LogPanel.hpp
 * @author Shodan
 * @brief A dockable window showing the engine's recent log entries
 * @version 0.1
 * @date 2026-09-05
 *
 * @copyright Copyright (c) 2026
 *
 */
#pragma once

#include <chrono>

namespace Aello::Edit {

/// @brief Log window showing recent engine messages.
/// @ingroup cpp_api
class LogPanel {
private:
    bool mAutoScroll = true;
    int mMinLevelFilter = 0; ///< An Aello::LogLevel value; entries below this are hidden

    /// Entries logged before this time are hidden.
    std::chrono::system_clock::time_point mClearedBefore{};

public:
    /// @brief Draw the "Log" window if open is true.
    /// @param open Bound to the window's close button; false when closed.
    void draw(bool& open);
};

} // namespace Aello::Edit
