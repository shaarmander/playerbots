// Playerbots PartyMemberToHeal rules. The host supplies world queries and the party order.
// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef PLAYERBOTS_RAID_HEALING_H
#define PLAYERBOTS_RAID_HEALING_H
#if defined(__CUDACC__)
#define HEAL_INLINE __device__ inline
#else
#define HEAL_INLINE inline
#endif
namespace RaidHealing
{
    HEAL_INLINE unsigned missing(unsigned hp, unsigned maximum, unsigned incoming)
    {
        return maximum - (hp - incoming);
    }

    HEAL_INLINE bool candidate(bool tank, unsigned healthPercent, unsigned almostFull, bool claimed)
    {
        return tank || (healthPercent < almostFull && !claimed);
    }

    HEAL_INLINE bool counts(float mana, float capacity, float lowMana)
    {
        return capacity > 0 && (mana / capacity) * 100.0f > lowMana;
    }

    HEAL_INLINE bool before(unsigned missingA, unsigned missingB)
    {
        return missingA > missingB;
    }

    // Call only for a nonempty candidate list, sorted by missing health.
    HEAL_INLINE unsigned rank(unsigned earlierHealers, unsigned candidates)
    {
        return earlierHealers % candidates;
    }
}
#undef HEAL_INLINE
#endif
