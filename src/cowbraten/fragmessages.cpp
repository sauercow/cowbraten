#include "game.h"

namespace game {
    vector<fragmessage> fragmessages; // oldest first, newest at the end

    MOD(VARFP, hudflagmessages, 0, 1, 1, {
        if(!hudflagmessages)
            loopvrev(fragmessages) if(fragmessages[i].flag != cowui::FlagIcon::None) fragmessages.remove(i);
    });
    MOD(VARP, hudfragmessages, 0, 1, 2);
    MOD(VARFP, maxhudfragmessages, 1, 3, 10, { fragmessages.growbuf(maxhudfragmessages); fragmessages.shrink(min(fragmessages.length(), maxhudfragmessages)); });
    MOD(FVARP, hudfragmessageduration, 0, 2.0f, 10.0f); // in seconds
    MOD(VARP, hudfragmessagefade, 0, 1, 1);
    MOD(FVARP, hudfragmessagex, 0, 0.5f, 1.0f);
    MOD(FVARP, hudfragmessagey, 0, 0.20f, 1.0f);
    MOD(FVARP, hudfragmessagescale, 0.1f, 0.5f, 1.0f);
    MOD(VARP, hudfragmessagestackdir, -1, 0, 1); // -1 = upwards, 1 = downwards
    MOD(HVARP, hudfragmessagefilter, 0, 0x2800, 0x7FFFFFF); // default: own frags + teamkills
    MOD(VARP, hudfragmessageforcecolors, 0, 1, 1);

    static fragmessage &enqueue(const fragmessage &message)
    {
        if(fragmessages.length() >= maxhudfragmessages)
            fragmessages.remove(0, fragmessages.length() - maxhudfragmessages + 1);
        return fragmessages.add(message);
    }

    void addflagmessage(fpsent *actor, int actorTeam, int flagTeam, int pov, const char *action)
    {
        if(!hudflagmessages || !hudfragmessages || (hudfragmessages == 2 && m_insta)) return;
        const int tone = !actor ? FRAG_TONE_NEUTRAL : actor == hudplayer() ? FRAG_TONE_SELF :
            cowui::flagicon(actorTeam, pov) == cowui::FlagIcon::Blue ? FRAG_TONE_ALLY : FRAG_TONE_ENEMY;
        fragmessage &row = enqueue(fragmessage(actor ? colorname(actor) : "", action, -1, tone));
        row.flag = cowui::flagicon(flagTeam, pov);
    }

    void addfragmessage(int contype, const char *aname, const char *vname, int gun,
                        int attacker_tone, int victim_tone, int combo)
    {
        if(!(contype&hudfragmessagefilter)) return;
        enqueue(fragmessage(aname, vname, gun, attacker_tone, victim_tone, combo));
    }

    void clearfragmessages()
    {
        fragmessages.shrink(0);
    }

    // Run during modern HUD presentation as the legacy renderer would prune
    // the queue during drawfragmessages(). The original renderer is untouched.
    void expirefragmessages()
    {
        const int lifetime = int(hudfragmessageduration * 1000.0f) +
                             (hudfragmessagefade ? 255 : 0);
        int expired = 0;
        while(expired < fragmessages.length() &&
              lastmillis - fragmessages[expired].fragtime > lifetime)
            ++expired;
        if(expired) fragmessages.remove(0, expired);
    }

    void drawfragmessages(int w, int h)
    {
        if(fragmessages.empty()) return;

        float stepsize = (3*HICON_SIZE)/2;
        float stackdir = hudfragmessagestackdir ? hudfragmessagestackdir : (hudfragmessagey>0.5 ? 1 : -1); // default: towards closest edge
        vec2 origin = vec2(hudfragmessagex, hudfragmessagey).mul(vec2(w, h).div(hudfragmessagescale));

        pushhudmatrix();
        hudmatrix.scale(hudfragmessagescale, hudfragmessagescale, 1);
        flushhudmatrix();

        int showmillis = (int)(hudfragmessageduration*1000.0f);

        for(int i = fragmessages.length()-1; i>=0; i--)
        {
            fragmessage &m = fragmessages[i];

            if(lastmillis-m.fragtime > showmillis + (hudfragmessagefade ? 255 : 0))
            {
                // all messages before i are older, so remove all of them
                fragmessages.remove(0, i+1);
                break;
            }

            int alpha = 255 - max(0, lastmillis-m.fragtime-showmillis);

            vec2 drawposcenter = vec2(0, (fragmessages.length()-1-i)*stackdir*stepsize).add(origin);

            int tw, th; vec2 drawpos;
            if(m.attackername[0])
            {
                text_bounds(m.attackername, tw, th);
                drawpos = vec2(-2*(tw+HICON_SIZE), -th).div(2).add(drawposcenter);
                draw_text(m.attackername, drawpos.x, drawpos.y, 0xFF, 0xFF, 0xFF, alpha);
            }

            drawpos = vec2(drawposcenter).sub(HICON_SIZE / 2);
            gle::color(bvec(0xFF, 0xFF, 0xFF), alpha);
            const int icon = m.flag == cowui::FlagIcon::Blue ? HICON_BLUE_FLAG :
                m.flag == cowui::FlagIcon::Red ? HICON_RED_FLAG :
                m.flag == cowui::FlagIcon::Neutral ? HICON_NEUTRAL_FLAG : HICON_FIST + m.weapon;
            drawicon(icon, drawpos.x, drawpos.y);

            text_bounds(m.victimname, tw, th);
            drawpos = vec2(2*HICON_SIZE, -th).div(2).add(drawposcenter);
            draw_text(m.victimname, drawpos.x, drawpos.y, 0xFF, 0xFF, 0xFF, alpha);
        }

        pophudmatrix();
    }
}
