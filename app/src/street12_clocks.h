// street12-nx (2026-11-29): the [clocks] log line (street12_clocks.cpp).
#pragma once

namespace street12 {
// Starts the thread that logs the console's real clocks every 10 s (the Switch; nothing elsewhere). Once.
void StartClockLog();
}  // namespace street12
