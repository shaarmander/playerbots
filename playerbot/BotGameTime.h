#pragma once

#include <ctime>
#if __has_include("Util/SimulationClock.h")
#include "Util/SimulationClock.h"
#endif

// Match the world clock for gameplay decisions, retaining compatibility
// with upstream cores that have no simulation support.
inline std::time_t BotGameTime()
{
#if __has_include("Util/SimulationClock.h")
    return SimulationClock::seconds();
#else
    return std::time(nullptr);
#endif
}
