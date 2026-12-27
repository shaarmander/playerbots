#pragma once

#if __has_include("Util/LabTraining.h")
#include "Util/LabTraining.h"
#include "Util/Util.h"
#endif

// Bot logins and deferred group tasks may run in a different order. Give
// talent selection, leveling and equipment their own streams per character.
inline void SeedLabBot(unsigned guid, unsigned stage)
{
#if __has_include("Util/LabTraining.h")
    if (LabTraining::enabled())
    {
        unsigned value = LabTraining::seed.load() ^ (guid * 2654435761u) ^ (stage * 2246822519u);
        GetRandomGenerator()->seed(value);
        std::srand(value);
    }
#else
    (void)guid;
    (void)stage;
#endif
}
