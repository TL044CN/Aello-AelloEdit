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

/// @brief Shows Aello::Logger::recentEntries() (the last 200 log lines,
///        engine-wide) in a scrollable, color-coded, level-filterable window
/// @details Lets the user read the engine log without a terminal attached;
///          see ChromeLayer's Edit > Open Log menu item.
/// @ingroup cpp_api
class LogPanel {
private:
    bool mAutoScroll = true;
    int mMinLevelFilter = 0; ///< An Aello::LogLevel value; entries below this are hidden

    /// @brief Entries logged at or before this instant are hidden; Logger
    ///        itself has no clear(), so "Clear" just moves this forward
    std::chrono::system_clock::time_point mClearedBefore{};

public:
    /// @brief Draw the "Log" window if `open` is true
    /// @param open Bound to the window's own close button; clicking it
    ///             clears this to false, which the caller's own "Open Log"
    ///             menu item checkmark should be bound to too
    void draw(bool& open);
};

} // namespace Aello::Edit
