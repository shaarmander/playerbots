// SPDX-License-Identifier: GPL-2.0-or-later
// Optional differential trace in an isolated raid worker. Do not query any
// values twice: Playerbots values and execution listeners can mutate state.
#pragma once
#include <cstdlib>
#include <fstream>
#include <mutex>
#include <sstream>

namespace DecisionJournal
{
    struct Tick;
    inline thread_local Tick* current = nullptr;
    inline bool enabled()
    {
        static const bool on = std::getenv("WOW_AI_LAB_WORKER") && std::getenv("WOW_AI_DECISIONS");
        return on;
    }
    struct Tick
    {
        Tick* previous;
        std::ostringstream rows;
        bool snapshot = true;

        const void* owner;
        explicit Tick(const void* source) : previous(current), owner(source)
        {
            current = this;
            rows.precision(9);
        }
        ~Tick()
        {
            current = previous;
            static std::mutex lock;
            std::lock_guard<std::mutex> guard(lock);
            static std::ofstream log("lab.decisions");
            log << rows.str() << "E\n" << std::flush;
        }
    };
    template<class... Args> inline void write(char tag, const Args&... args)
    {
        if (!current) return;
        auto& out = current->rows;
        out << tag;
        ((out << '\t' << args), ...);
        out << '\n';
    }
}
