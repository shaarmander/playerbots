// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef PLAYERBOTS_RAID_CASTING_H
#define PLAYERBOTS_RAID_CASTING_H
namespace RaidCasting
{
#if defined(__CUDACC__)
    __device__
#endif
    inline bool needsStop(bool moving, bool windup, bool timedChannel)
    {
        return moving && (windup || timedChannel);
    }
}
#endif
