// SPDX-License-Identifier: GPL-2.0-or-later
// Playerbots raid perception. No access to object stores, queues or RNG.
#ifndef PLAYERBOTS_PERCEPTION_H
#define PLAYERBOTS_PERCEPTION_H
#ifdef __CUDACC__
#define SENSE __device__ inline
#else
#include <cmath>
#ifndef PLAYERBOTS_DECISION_CORE_H
#include "DecisionCore.h"
#endif
#define SENSE inline
#endif
namespace BotSight
{
    SENSE unsigned percent(unsigned value, unsigned maximum)
    {
        return maximum ? unsigned(float(value) / maximum * 100.f) : 0;
    }
    SENSE bool band(float value, float lower, float upper) { return value < upper && value >= lower; }
    SENSE bool panic(unsigned health, unsigned critical, bool depleted)
    {
        return health < critical && depleted;
    }
    SENSE bool noMana(unsigned mana) { return mana < 5; }
    SENSE bool prefer(bool found, unsigned previous, unsigned next) { return !found || previous > next; }
    // A raid CC assignment reserves an enemy even before the aura lands.
    // Immobilization alone does not remove a unit from the DPS ranking.
    SENSE bool rankable(bool player, bool reserved) { return !player && !reserved; }
    SENSE bool blocked(bool controlled, bool reserved) { return controlled || reserved; }
    SENSE bool engaged(bool victim, bool target, bool player) { return victim || target || player; }
    SENSE bool missing(bool exists, bool inWorld, bool sameMap) { return !exists || !inWorld || !sameMap; }
    SENSE bool invalid(bool valid, bool cached) { return !valid && !cached; }
    SENSE bool assist(bool attackers, bool current, bool petWaiting)
    {
        return attackers && current && !petWaiting;
    }
    SENSE bool switchDps(bool alive, bool player, bool other, bool same)
    {
        return alive && !player && other && !same;
    }
    SENSE bool noAttackers(bool current, unsigned count) { return !current && count > 0; }
    SENSE bool behind(bool reachable, float target, float self)
    {
        // Match IsBehindValue, including the unwrapped angle difference.
        return reachable && fabsf(target - self) < 1.5707963267948966;
    }
    SENSE bool within(float distance, float limit, float tolerance) { return !(distance - limit > tolerance); }
    SENSE bool chased(bool targeted, bool mobile, float speed, float selfSpeed)
    {
        return targeted && mobile && speed > selfSpeed * 0.65;
    }
    SENSE bool closeSpell(float distance, float reach, float spell, float tolerance,
                          bool mobile, bool victim, bool raid)
    {
        float farthest = spell + reach;
        float d = distance + reach;
        if (!mobile && d > farthest) return false;
        return within(d, farthest * (raid ? .7f : victim ? .6f : .4f), tolerance);
    }

    enum Trigger : unsigned
    {
        Invalid, Assist, Switch, CloseSpell, Panic, Critical, Low, Medium, AlmostFull,
        NoMana, LowMana, NoAttackers, Aggro, Five, Ten, Fifteen, Close, Behind,
        NotBehind, OutMelee, LifeTap, Outnumbered, Count
    };
    SENSE unsigned flag(Trigger t, bool active = true) { return unsigned(active) << t; }
    struct Observer
    {
        int current, selected;
        unsigned hp, maximum, mana, capacity;
        float x, y, z, reach, speed;
        bool hold, raid;
        float spell, flee, sight, tolerance;
        unsigned critical, lowMana, low, medium, almost;
        float orientation;
        bool running;
        float close;
        unsigned attacking;
    };
    struct Contact
    {
        int id;
        unsigned hp;
        bool alive;
        float x, y, z, reach, speed;
        bool targetingMe, attackingMe, victim, target, player, controlled, immune;
        float orientation;
        bool running;
        bool reserved = false;
    };
    // The adapter supplies only in-world, same-map contacts. The live
    // server has additional threat, aura and cached visibility filters.
    struct Scan
    {
        int best = -1;
        unsigned health = 0, mask = 0;
        bool present = false, valid = false, attackers = false, personal = false;

        SENSE void visit(const Observer& b, const Contact& e, bool los = true)
        {
            float dx = b.x - e.x, dy = b.y - e.y, dz = b.z - e.z;
            float xy = dx * dx + dy * dy, d2 = xy + dz * dz;
            float reach = b.reach + e.reach, sight = b.sight + reach;
            bool fighting = engaged(e.victim, e.target, e.player);
            // Group members can contribute attackers beyond personal sight.
            bool contact = e.alive && !e.immune && fighting;
            if (contact)
            {
                attackers = true;
                if (rankable(e.player, e.reserved) && prefer(best >= 0, health, e.hp))
                {
                    best = e.id;
                    health = e.hp;
                }
            }
            if (e.id != b.current) return;
            present = true;
            valid = contact && d2 < sight * sight && !blocked(e.controlled, e.reserved)
                    && b.current == b.selected;
            personal = e.alive && !e.player;
            float d = roundf(sqrtf(xy) * 10.f) / 10.f;
            float melee = fmaxf(5.f, reach + 1.33f) + (b.running && e.running ? 8.f / 3.f : 0.f);
            bool nearMelee = d2 < melee * melee;
            bool rear = behind(nearMelee, e.orientation, b.orientation);
            mask |= flag(Behind, rear) | flag(NotBehind, !rear) | flag(OutMelee, !nearMelee || !los)
                  | flag(Aggro, !e.player && e.attackingMe)
                  | flag(Five, within(d, 5, b.tolerance)) | flag(Ten, within(d, 10, b.tolerance))
                  | flag(Fifteen, within(d, 15, b.tolerance)) | flag(Close, within(d, b.close, b.tolerance))
                  | flag(CloseSpell, !b.hold && b.flee > 5 && !chased(e.targetingMe, !e.controlled, e.speed, b.speed)
                         && closeSpell(d, reach, b.spell, b.tolerance, !e.controlled, e.attackingMe, b.raid));
        }
        SENSE unsigned triggers(const Observer& b) const
        {
            unsigned hp = percent(b.hp, b.maximum), mp = percent(b.mana, b.capacity);
            return mask | flag(Invalid, missing(present, true, true) || invalid(valid, false))
                | flag(Assist, assist(attackers, present, false))
                | flag(Switch, switchDps(personal, false, best >= 0, best == b.current))
                | flag(NoAttackers, noAttackers(present, b.attacking))
                | flag(Panic, panic(hp, b.critical, !b.mana || BotDecision::lowMana(mp, b.lowMana)))
                | flag(NoMana, b.mana && noMana(mp)) | flag(LowMana, b.mana && BotDecision::lowMana(mp, b.lowMana))
                | flag(Critical, b.hp && band(hp, 0, b.critical)) | flag(Low, b.hp && band(hp, b.critical, b.low))
                | flag(Medium, b.hp && band(hp, b.low, b.medium)) | flag(AlmostFull, b.hp && band(hp, b.medium, b.almost))
                | flag(LifeTap, BotDecision::tapMana(mp, b.lowMana) && BotDecision::tapHealth(hp, b.low));
        }
    };

    // Only these subscriptions produce a movement/target intent in the
    // reduced raid adapter. Other actions still compete in the live engine.
    enum Intent { Other, Retarget, AssistDps, Flee, Melee };
    SENSE Intent choose(unsigned active, const float* scores, bool meleeDefault, bool valid)
    {
        BotDecision::Top top;
        for (int t = Invalid; t <= Panic; ++t)
            if (scores[t] > 0 && (active & (1u << t))) top.consider(t, scores[t]);
        if (top.index == Invalid) return Retarget;
        if (top.index == Assist || top.index == Switch) return AssistDps;
        if (top.index == CloseSpell || top.index == Panic) return Flee;
        return meleeDefault && valid && !(active & flag(OutMelee)) ? Melee : Other;
    }
}
#undef SENSE
#endif
