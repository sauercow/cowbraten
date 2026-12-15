#pragma once

namespace cowui
{
    enum class FlagIcon { None, Blue, Red, Neutral };

    // CTF uses 1 for good, 2 for evil and 0 for the shared Hold flag.
    // Free spectators see good in blue, as on the scoreboard.
    inline FlagIcon flagicon(int team, int pov)
    {
        if(!team) return FlagIcon::Neutral;
        return team == (pov == 2 ? 2 : 1) ? FlagIcon::Blue : FlagIcon::Red;
    }

    inline const char *flagimage(FlagIcon icon)
    {
        switch(icon)
        {
            case FlagIcon::Blue: return "flag_blue.png";
            case FlagIcon::Red: return "flag_red.png";
            case FlagIcon::Neutral: return "flag_neutral.png";
            default: return nullptr;
        }
    }
}
