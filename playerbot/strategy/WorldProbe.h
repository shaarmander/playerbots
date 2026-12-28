// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "DecisionJournal.h"
#include "Combat/HostileRefManager.h"
#include "Combat/ThreatManager.h"
#include "Groups/Group.h"

// Read world primitives before ProcessTriggers. Never ask the AI for its
// attackers, computed DPS target, CC classification or trigger values here.
namespace DecisionJournal
{
    inline void observe(Player* bot, ObjectGuid current, bool hold)
    {
        auto& cfg = sPlayerbotAIConfig;
        write('W', current.GetRawValue(), bot->GetSelectionGuid().GetRawValue(),
              bot->GetHealth(), bot->GetMaxHealth(), bot->GetPower(POWER_MANA), bot->GetMaxPower(POWER_MANA),
              bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(),
              bot->GetCombatReach(), bot->GetSpeedInMotion(), hold, bot->GetMap()->IsRaid(),
              cfg.spellDistance, cfg.fleeDistance, cfg.sightDistance, cfg.targetPosRecalcDistance,
              cfg.criticalHealth, cfg.lowMana, cfg.lowHealth, cfg.mediumHealth, cfg.almostFullHealth,
              bot->GetOrientation(), bot->IsMoving() && !bot->IsWalking(), cfg.tooCloseDistance,
              bot->getAttackers().size());
        std::set<Unit*> seen;
        auto enemy = [&](Unit* unit)
        {
            if (!unit || unit == bot || !unit->IsInWorld() || unit->GetMap() != bot->GetMap()
                || !seen.insert(unit).second) return;
            write('H', unit->GetObjectGuid().GetRawValue(), unit->GetHealth(), unit->IsAlive(),
                  unit->GetPositionX(), unit->GetPositionY(), unit->GetPositionZ(),
                  unit->GetCombatReach(), unit->GetSpeedInMotion(), unit->GetTarget() == bot,
                  unit->GetVictim() == bot, unit->GetVictim() != nullptr, unit->GetTarget() != nullptr,
                  unit->IsPlayer(), unit->hasUnitState(UNIT_STAT_ROOT | UNIT_STAT_STUNNED | UNIT_STAT_CONFUSED | UNIT_STAT_FLEEING),
                  unit->HasFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_IMMUNE_TO_PLAYER | UNIT_FLAG_UNINTERACTIBLE),
                  unit->GetOrientation(), unit->IsMoving() && !unit->IsWalking(), unit->GetMaxHealth(), unit->IsFriend(bot));
        };
        auto scan = [&](Player* member)
        {
            if (!member || !member->IsInWorld() || member->GetMap() != bot->GetMap()) return;
            for (auto ref = member->getHostileRefManager().getFirst(); ref; ref = ref->next())
                enemy(ref->getSource()->getOwner());
            for (auto attacker : member->getAttackers()) enemy(attacker);
            enemy(member->GetVictim());
        };
        scan(bot);
        if (auto group = bot->GetGroup())
            for (auto ref = group->GetFirstMember(); ref; ref = ref->next()) scan(ref->getSource());
        if (current) enemy(sObjectAccessor.GetUnit(*bot, current));
    }
}
