#pragma once

namespace game
{
    // Client numbers include bots and may be reused during a match.
    struct MatchDuels
    {
        enum { slots = 256 };
        int kills[slots][slots] = {};

        static bool valid(int cn) { return cn >= 0 && cn < slots; }

        void record(int attacker, int victim)
        {
            if(valid(attacker) && valid(victim) && attacker != victim)
                ++kills[attacker][victim];
        }

        void forget(int cn)
        {
            if(valid(cn))
                for(int i = 0; i < slots; ++i)
                    kills[i][cn] = kills[cn][i] = 0;
        }

        void reset()
        {
            for(auto &row : kills)
                for(int &score : row) score = 0;
        }
    };

    struct DuelScore
    {
        char text[24];
    };

    DuelScore duelscore(int opponent);
}
