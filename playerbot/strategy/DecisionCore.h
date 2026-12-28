// SPDX-License-Identifier: GPL-2.0-or-later
// Playerbots combat scheduler. World queries and effects stay with the adapter.
#ifndef PLAYERBOTS_DECISION_CORE_H
#define PLAYERBOTS_DECISION_CORE_H
#if defined(__CUDACC__)
#define BOT_INLINE __device__ inline
#else
#define BOT_INLINE inline
#endif
namespace BotDecision
{
    enum Source { Triggered, Default, Prerequisite, Alternative, Continuation };
    enum Result { Useless, Defer, Retry, Impossible, Failed, Success };
    enum Query { HigherPending, PushPrerequisites, Possible, Execute };

    BOT_INLINE bool eligible(bool minimal, float score) { return !minimal || !(score < 100.f); }
    BOT_INLINE int budget(int count, unsigned iterations, bool minimal)
    {
        return int(count * (minimal ? iterations / 2 : iterations));
    }
    BOT_INLINE bool stronger(float score, float old) { return score > old; }
    BOT_INLINE bool offer(Source source, float base, float force, float& score)
    {
        if (force > 0.f || source == Prerequisite || source == Alternative)
            score = force;
        else if (source == Default)
            score = base - 200.f;
        else
            score = base;
        return source == Default || source == Prerequisite || source == Alternative || score > 0.f;
    }

    struct Top
    {
        float score = -400.f;
        int index = -1;
        BOT_INLINE void consider(int i, float value)
        {
            if (stronger(value, score)) { score = value; index = i; }
        }
    };

    // The original Engine adds double literals before narrowing to float.
    BOT_INLINE float retry(float score) { return float(double(score) + 0.01); }
    BOT_INLINE float alternative(float score) { return float(double(score) + 0.03); }
    BOT_INLINE float scale(float score, float multiplier) { return score * multiplier; }

    // Query lazily. Native checks can consume events, change a target or update
    // cached values. In particular, isPossible runs even at zero relevance.
    template<class Adapter>
    BOT_INLINE Result resolve(bool useful, float base, float score, bool skip, Adapter& query)
    {
        if (!useful) return Useless;
        if (score < base && query(HigherPending, score)) return Defer;
        if (!skip && query(PushPrerequisites, float(double(score) + 0.02))) return Retry;
        if (!query(Possible, score) || !score) return Impossible;
        return query(Execute, score) ? Success : Failed;
    }

    // Combat predicates take the same truncated percentage values as StatsValues.
    BOT_INLINE bool lowMana(unsigned mana, unsigned threshold)
    {
        return mana < threshold;
    }
    BOT_INLINE bool tapMana(unsigned mana, unsigned low) { return mana <= low; }
    BOT_INLINE bool tapHealth(unsigned health, unsigned safe) { return health >= safe; }
    enum Priority { Idle = 1, Normal = 10, High = 20, Move = 30, Interrupt = 40,
                    Dispel = 50, LightHeal = 60, MediumHeal = 70, CriticalHeal = 80, Emergency = 90 };

    struct Item { int id; float score; bool skip; };
    // A finite adapter for devices. The server retains its unbounded queue
    // and owns Events and ActionNodes. A duplicate never resets skip or age.
    template<int Capacity>
    struct Queue
    {
        Item slots[Capacity];
        int count = 0;
        bool overflow = false;
        BOT_INLINE void push(int id, float score, bool skip = false)
        {
            for (int i=0; i<count; ++i)
                if (slots[i].id == id)
                {
                    if (stronger(score, slots[i].score)) slots[i].score = score;
                    return;
                }
            if (count == Capacity) { overflow = true; return; }
            slots[count++] = {id, score, skip};
        }
        BOT_INLINE bool add(int id, Source source, float base, float force = 0.f)
        {
            float value;
            if (!offer(source, base, force, value)) return false;
            push(id, value);
            return true;
        }
        BOT_INLINE Top peek() const
        {
            Top top;
            for (int i=0; i<count; ++i) top.consider(i, slots[i].score);
            return top;
        }
        BOT_INLINE Item pop(int i)
        {
            Item item = slots[i];
            --count;
            for (; i<count; ++i) slots[i] = slots[i+1];
            return item;
        }
    };
}
#undef BOT_INLINE
#endif
