#include "game.h"
#include "../cowbraten/match_duels.h"
#include "weaponstats.h"
#include "../cowbraten/ui/frag_feedback_snapshot.h"
#include "../cowbraten/ui/gameplay_hud_snapshot.h"
#include "../cowbraten/ui/team_perspective.h"


// C++ bridge implemented in cowbraten/ui/ui.cpp. No RmlUi header in fpsgame.
namespace cowui
{
    bool matchhudactive();
    void submitmatchhud(bool enabled_score, bool enabled_clock,
                        bool score_available, bool clock_available,
                        int left, int right, bool blue_on_left,
                        const char *time);
}

// RmlUi bridge, implemented in cowbraten/ui/ui.cpp. No RmlUi dependency here.
namespace cowui
{
    bool fragfeedbackactive();
    void setfragfeedbackallowed(bool value);
    bool gameplayhudactive();
    void syncgameplayhud(const GameplayHudSnapshot &state);
}

namespace game
{
    bool intermission = false;
    int maptime = 0, maprealtime = 0, maplimit = -1;
    int respawnent = -1;
    int lasthit = 0, lastspawnattempt = 0;

    int following = -1, followdir = 0;

    fpsent *player1 = NULL;         // our client
    vector<fpsent *> players;       // other clients
    int savedammo[NUMGUNS];

    bool clientoption(const char *arg) { return false; }

    void taunt()
    {
        if(player1->state!=CS_ALIVE || player1->physstate<PHYS_SLOPE) return;
        if(lastmillis-player1->lasttaunt<1000) return;
        player1->lasttaunt = lastmillis;
        addmsg(N_TAUNT, "rc", player1);
    }
    COMMAND(taunt, "");

    ICOMMAND(getfollow, "", (),
    {
        fpsent *f = followingplayer();
        intret(f ? f->clientnum : -1);
    });

    void follow(int cn, int dir = 0)
    {
        int ofollowing = following;
        following = cn;
        if(following==player1->clientnum) following = -1;
        followdir = dir;
        if(following!=ofollowing) clearfragmessages();
        if((ofollowing>=0) != (following>=0)) conoutf("follow %s", following>=0 ? "on" : "off");
    }

	void follow(char *arg)
    {
        if(arg[0] && player1->state==CS_SPECTATOR) follow(parseplayer(arg));
        else if(following>=0) follow(-1);
	}
    ICOMMAND(follow, "s", (char *arg), follow(arg));

    void nextfollow(int dir)
    {
        if(player1->state!=CS_SPECTATOR || clients.empty())
        {
            stopfollowing();
            return;
        }
        int cur = following >= 0 ? following : (dir > 0 ? clients.length() - 1 : 0);
        loopv(clients)
        {
            cur = (cur + dir + clients.length()) % clients.length();
            if(clients[cur] && clients[cur]->state!=CS_SPECTATOR)
            {
                follow(cur, dir);
                return;
            }
        }
        stopfollowing();
    }
    ICOMMAND(nextfollow, "i", (int *dir), nextfollow(*dir < 0 ? -1 : 1));

    void nextfollowteam(int dir)
    {
        if(player1->state!=CS_SPECTATOR || clients.empty()) { stopfollowing(); return; }
        if(!m_teammode || !clients.inrange(following) || clients[following]->state==CS_SPECTATOR) { nextfollow(dir); return; }
        char *followingteam = clients[following]->team;
        int cur = following;
        loopv(clients)
        {
            cur = (cur + dir + clients.length()) % clients.length();
            if(!clients[cur] || clients[cur]->state==CS_SPECTATOR) continue;
            if(strcmp(clients[cur]->team, followingteam)) continue;
            if(dir<0 ? cur>=following : cur<=following) break; // wrapped around, move on to next team
            // found next player in current team
            follow(cur, dir);
            return;
        }
        // pick next team
        int numgroups = groupplayers();
        const char *nextteam = followingteam;
        loopv(groups) if(!strcmp(groups[i]->team, followingteam))
        {
            nextteam = groups[(i+dir+numgroups)%numgroups]->team;
            break;
        }
        // find player with lowest cn in next team
        cur = 0 - dir; // allow 0 after first +dir in loop
        loopv(clients)
        {
            cur = (cur + dir + clients.length()) % clients.length();
            if(!clients[cur] || clients[cur]->state==CS_SPECTATOR) continue;
            if(strcmp(clients[cur]->team, nextteam)) continue;
            follow(cur, dir);
            return;
        }
        nextfollow(dir);
    }
    ICOMMAND(nextfollowteam, "i", (int *dir), nextfollowteam(*dir < 0 ? -1 : 1));

    const char *getclientmap() { return clientmap; }

    void resetgamestate()
    {
        if(m_classicsp)
        {
            clearmovables();
            clearmonsters();                 // all monsters back at their spawns for editing
            entities::resettriggers();
        }
        clearprojectiles();
        clearbouncers();
    }

    fpsent *spawnstate(fpsent *d)              // reset player state not persistent accross spawns
    {
        d->respawn();
        d->spawnstate(gamemode);
        return d;
    }

    void respawnself()
    {
        if(ispaused()) return;
        if(m_mp(gamemode))
        {
            int seq = (player1->lifesequence<<16)|((lastmillis/1000)&0xFFFF);
            if(player1->respawned!=seq) { addmsg(N_TRYSPAWN, "rc", player1); player1->respawned = seq; }
        }
        else
        {
            spawnplayer(player1);
            showscores(false);
            lasthit = 0;
            if(cmode) cmode->respawned(player1);
        }
    }

    fpsent *pointatplayer()
    {
        loopv(players) if(players[i] != player1 && intersect(players[i], player1->o, worldpos)) return players[i];
        return NULL;
    }

    void stopfollowing()
    {
        if(following<0) return;
        following = -1;
        followdir = 0;
        clearfragmessages();
        conoutf("follow off");
    }

    fpsent *followingplayer(fpsent *fallback)
    {
        if(player1->state!=CS_SPECTATOR || following<0) return fallback;
        fpsent *target = getclient(following);
        if(target && target->state!=CS_SPECTATOR) return target;
        return fallback;
    }

    fpsent *hudplayer()
    {
        if(thirdperson && allowthirdperson()) return player1;
        return followingplayer(player1);
    }

    void setupcamera()
    {
        fpsent *target = followingplayer();
        bool hd = target && hdplaybackcamera(target);
        if(target && !hd)
        {
            player1->yaw = target->yaw;
            player1->pitch = target->state==CS_DEAD ? 0 : target->pitch;
            player1->o = target->o;
            player1->resetinterp();
        }
        // Only apply HD where an exact player-owned track exists. The
        // existing Cowbraten HiFi aim decoder remains authoritative otherwise.
        hdplaybackothers(target);
    }

    bool allowthirdperson(bool msg)
    {
        return player1->state==CS_SPECTATOR || player1->state==CS_EDITING || m_edit || !multiplayer(msg);
    }
    ICOMMAND(allowthirdperson, "b", (int *msg), intret(allowthirdperson(*msg!=0) ? 1 : 0));

    bool detachcamera()
    {
        fpsent *d = hudplayer();
        return d->state==CS_DEAD;
    }

    bool collidecamera()
    {
        switch(player1->state)
        {
            case CS_EDITING: return false;
            case CS_SPECTATOR: return followingplayer()!=NULL;
        }
        return true;
    }

    VARP(smoothmove, 0, 75, 100);
    VARP(smoothdist, 0, 32, 64);

    void predictplayer(fpsent *d, bool move)
    {
        d->o = d->newpos;
        d->yaw = d->newyaw;
        d->pitch = d->newpitch;
        d->roll = d->newroll;
        if(move)
        {
            moveplayer(d, 1, false);
            d->newpos = d->o;
        }
        float k = 1.0f - float(lastmillis - d->smoothmillis)/smoothmove;
        if(k>0)
        {
            d->o.add(vec(d->deltapos).mul(k));
            d->yaw += d->deltayaw*k;
            if(d->yaw<0) d->yaw += 360;
            else if(d->yaw>=360) d->yaw -= 360;
            d->pitch += d->deltapitch*k;
            d->roll += d->deltaroll*k;
        }
    }

    void otherplayers(int curtime)
    {
        loopv(players)
        {
            fpsent *d = players[i];
            if(d == player1 || d->ai) continue;

            if(d->state==CS_DEAD && d->ragdoll) moveragdoll(d);
            else if(!intermission)
            {
                if(lastmillis - d->lastaction >= d->gunwait) d->gunwait = 0;
                if(d->quadmillis) entities::checkquad(curtime, d);
            }

            const int lagtime = totalmillis-d->lastupdate;
            if(!lagtime || intermission) continue;
            else if(lagtime>1000 && d->state==CS_ALIVE)
            {
                d->state = CS_LAGGED;
                continue;
            }
            if(d->state==CS_ALIVE || d->state==CS_EDITING)
            {
                if(smoothmove && d->smoothmillis>0) predictplayer(d, true);
                else moveplayer(d, 1, false);
            }
            else if(d->state==CS_DEAD && !d->ragdoll && lastmillis-d->lastpain<2000) moveplayer(d, 1, true);
        }
    }

    VARFP(slowmosp, 0, 0, 1, { if(m_sp && !slowmosp) server::forcegamespeed(100); });

    void checkslowmo()
    {
        static int lastslowmohealth = 0;
        server::forcegamespeed(intermission ? 100 : clamp(player1->health, 25, 200));
        if(player1->health<player1->maxhealth && lastmillis-max(maptime, lastslowmohealth)>player1->health*player1->health/2)
        {
            lastslowmohealth = lastmillis;
            player1->health++;
        }
    }

    VAR(playerspeed, 0, 0, -1);

    void updateworld()        // main game update loop
    {
        if(!maptime) { maptime = lastmillis; maprealtime = totalmillis; return; }
        if(!curtime || ispaused()) {
            gets2c();
            hdupdatespecqueue();
            if(curtime && player1->state==CS_SPECTATOR) { fakephysicsframe(); moveplayer(player1, 10, true); }
            if(player1->clientnum>=0) c2sinfo();
            return;
        }

        physicsframe();
        ai::navigate();
        if(player1->state != CS_DEAD && !intermission)
        {
            if(player1->quadmillis) entities::checkquad(curtime, player1);
        }
        updateweapons(curtime);
        otherplayers(curtime);
        ai::update();
        moveragdolls();
        gets2c();
        hdupdatespecqueue();
        updatemovables(curtime);
        updatemonsters(curtime);
        if(connected)
        {
            if(player1->state == CS_DEAD)
            {
                if(player1->ragdoll) moveragdoll(player1);
                else if(lastmillis-player1->lastpain<2000)
                {
                    player1->move = player1->strafe = 0;
                    moveplayer(player1, 10, true);
                }
            }
            else if(!intermission)
            {
                if(player1->ragdoll) cleanragdoll(player1);
                moveplayer(player1, 10, true);
                swayhudgun(curtime);
                entities::checkitems(player1);
                if(m_sp)
                {
                    if(slowmosp) checkslowmo();
                    if(m_classicsp) entities::checktriggers();
                }
                else if(cmode) cmode->checkitems(player1);
            }
        }
        playerspeed = int(hudplayer()->vel.magnitude2());
        if(player1->clientnum>=0) c2sinfo();   // do this last, to reduce the effective frame lag
    }

    float proximityscore(float x, float lower, float upper)
    {
        if(x <= lower) return 1.0f;
        if(x >= upper) return 0.0f;
        float a = x - lower, b = x - upper;
        return (b * b) / (a * a + b * b);
    }

    static inline float harmonicmean(float a, float b) { return a + b > 0 ? 2 * a * b / (a + b) : 0.0f; }

    // avoid spawning near other players
    float ratespawn(dynent *d, const extentity &e)
    {
        fpsent *p = (fpsent *)d;
        vec loc = vec(e.o).addz(p->eyeheight);
        float maxrange = !m_noitems ? 400.0f : (cmode ? 300.0f : 110.0f);
        float minplayerdist = maxrange;
        loopv(players)
        {
            const fpsent *o = players[i];
            if(o == p)
            {
                if(m_noitems || (o->state != CS_ALIVE && lastmillis - o->lastpain > 3000)) continue;
            }
            else if(o->state != CS_ALIVE || isteam(o->team, p->team)) continue;

            vec dir = vec(o->o).sub(loc);
            float dist = dir.squaredlen();
            if(dist >= minplayerdist*minplayerdist) continue;
            dist = sqrtf(dist);
            dir.mul(1/dist);

            // scale actual distance if not in line of sight
            if(raycube(loc, dir, dist) < dist) dist *= 1.5f;
            minplayerdist = min(minplayerdist, dist);
        }
        float rating = 1.0f - proximityscore(minplayerdist, 80.0f, maxrange);
        return cmode ? harmonicmean(rating, cmode->ratespawn(p, e)) : rating;
    }

    void pickgamespawn(fpsent *d)
    {
        int ent = m_classicsp && d == player1 && respawnent >= 0 ? respawnent : -1;
        int tag = cmode ? cmode->getspawngroup(d) : 0;
        findplayerspawn(d, ent, tag);
    }

    void spawnplayer(fpsent *d)   // place at random spawn
    {
        pickgamespawn(d);
        spawnstate(d);
        if(d==player1)
        {
            if(editmode) d->state = CS_EDITING;
            else if(d->state != CS_SPECTATOR) d->state = CS_ALIVE;
        }
        else d->state = CS_ALIVE;
    }

    VARP(spawnwait, 0, 0, 1000);

    void respawn()
    {
        if(player1->state==CS_DEAD)
        {
            player1->attacking = false;
            int wait = cmode ? cmode->respawnwait(player1) : 0;
            if(wait>0)
            {
                lastspawnattempt = lastmillis;
                //conoutf(CON_GAMEINFO, "\f2you must wait %d second%s before respawn!", wait, wait!=1 ? "s" : "");
                return;
            }
            if(lastmillis < player1->lastpain + spawnwait) return;
            if(m_dmsp) { changemap(clientmap, gamemode); return; }    // if we die in SP we try the same map again
            respawnself();
            if(m_classicsp)
            {
                conoutf(CON_GAMEINFO, "\f2You wasted another life! The monsters stole your armour and some ammo...");
                loopi(NUMGUNS) if(i!=GUN_PISTOL && (player1->ammo[i] = savedammo[i]) > 5) player1->ammo[i] = max(player1->ammo[i]/3, 5);
            }
        }
    }
    COMMAND(respawn, "");

    // inputs

    VARP(attackspawn, 0, 1, 1);

    void doattack(bool on)
    {
        if(!connected || intermission) return;
        if((player1->attacking = on) && attackspawn) respawn();
    }

    VARP(jumpspawn, 0, 1, 1);

    bool canjump()
    {
        if(!connected || intermission) return false;
        if(jumpspawn) respawn();
        return player1->state!=CS_DEAD;
    }

    bool canhover()
    {
        return player1->state==CS_SPECTATOR || player1->state==CS_EDITING;
    }

    bool allowmove(physent *d)
    {
        if(d->type!=ENT_PLAYER) return true;
        return !((fpsent *)d)->lasttaunt || lastmillis-((fpsent *)d)->lasttaunt>=1000;
    }

    VARP(hitsound, 0, 0, 1);

    void damaged(int damage, fpsent *d, fpsent *actor, bool local)
    {
        if((d->state!=CS_ALIVE && d->state != CS_LAGGED && d->state != CS_SPAWNING) || intermission) return;

        recorddamage(actor, d, damage);

        if(local) damage = d->dodamage(damage);
        else if(actor==player1) return;

        fpsent *h = hudplayer();
        if(h!=player1 && actor==h && d!=actor)
        {
            if(hitsound && lasthit != lastmillis) playsound(S_HIT);
            lasthit = lastmillis;
        }
        if(d==h)
        {
            damageblend(damage);
            damagecompass(damage, actor->o);
        }
        damageeffect(damage, d, d!=h);

		ai::damaged(d, actor);

        if(m_sp && slowmosp && d==player1 && d->health < 1) d->health = 1;

        if(d->health<=0) { if(local) killed(d, actor); }
        else if(d==h) playsound(S_PAIN6);
        else playsound(S_PAIN1+rnd(5), &d->o);
    }

    VARP(deathscore, 0, 1, 1);

    void deathstate(fpsent *d, bool restore)
    {
        d->state = CS_DEAD;
        d->lastpain = lastmillis;
        if(!restore)
        {
            gibeffect(max(-d->health, 0), d->vel, d);
            d->deaths++;
        }
        if(d==player1)
        {
            if(deathscore) showscores(true);
            disablezoom();
            if(!restore) loopi(NUMGUNS) savedammo[i] = player1->ammo[i];
            d->attacking = false;
            //d->pitch = 0;
            d->roll = 0;
            playsound(S_DIE1+rnd(2));
        }
        else
        {
            d->move = d->strafe = d->vertical = 0;
            d->resetinterp();
            d->smoothmillis = 0;
            playsound(S_DIE1+rnd(2), &d->o);
        }
    }

    VARP(teamcolorfrags, 0, 1, 1);

    // Local player's current kill streak.

    static int killstreak = 0;
    static bool killstreaklifeactive = false;
    static int streakmilestonevalue = 0;
    static int streakmilestonemillis = 0;

    // Reuse the existing frag-message HUD settings.
    extern float hudfragmessageduration;
    extern float hudfragmessagex;
    extern float hudfragmessagey;
    extern float hudfragmessagescale;
    extern int hudfragmessagefade;

    FVARP(streakmilestonescale, 1.0f, 1.25f, 2.0f);
    VARP(modernfragfeedback, 0, 1, 1);

    static bool killstreakmilestone(int streak)
    {
        switch(streak)
        {
            case 5:
            case 10:
            case 15:
            case 20:
            case 25:
                return true;

            default:
                return false;
        }
    }

    void resetkillstreak()
    {
        killstreak = 0;
        streakmilestonevalue = 0;
        streakmilestonemillis = 0;
    }

    void openkillstreaklife()
    {
        killstreaklifeactive = false;
        resetkillstreak();
        killstreaklifeactive = true;
    }

    void closekillstreaklife()
    {
        killstreaklifeactive = false;
        resetkillstreak();
    }

    static int updatekillstreak(fpsent *victim, fpsent *actor, int fragdelta)
    {
        // Any death of the local player ends the current streak.
        if(victim == player1)
        {
            // Multiplayer deaths are closed by the authoritative N_DIED path.
            // Local modes retain their existing direct death reset behavior.
            if(!m_mp(gamemode)) resetkillstreak();
            return 0;
        }

        // Only enemy kills made by the local player count.
        if(!actor || actor != player1 || victim == actor || actor->type == ENT_INANIMATE)
            return -1;

        // Team kills do not count toward the streak.
        if(isteam(victim->team, actor->team))
            return -1;

        // In multiplayer, only count the kill if the server actually
        // increased the actor's authoritative frag score.
        if(fragdelta <= 0)
            return -1;

        // In multiplayer, streak credit belongs only to the confirmed local
        // life opened by N_SPAWNSTATE and closed by authoritative lifecycle events.
        if(m_mp(gamemode) && !killstreaklifeactive)
            return -1;

        return ++killstreak;
    }

    static bool drawstreakmilestone(int w, int h)
    {
        if(!streakmilestonevalue || !streakmilestonemillis)
            return false;

        int showmillis = int(hudfragmessageduration * 1000.0f);
        int elapsed = lastmillis - streakmilestonemillis;

        if(elapsed > showmillis + (hudfragmessagefade ? 255 : 0))
        {
            streakmilestonevalue = 0;
            streakmilestonemillis = 0;
            return false;
        }

        int alpha = 255 - max(0, elapsed - showmillis);

        defformatstring(text, "\fs\f2%d STREAK\fr", streakmilestonevalue);

        float scale = hudfragmessagescale * streakmilestonescale;

        int tw = 0, th = 0;
        text_bounds(text, tw, th);

        vec2 pos = vec2(hudfragmessagex, hudfragmessagey)
            .mul(vec2(w, h).div(scale));

        pos.x -= tw / 2.0f;
        pos.y -= th / 2.0f;

        pushhudmatrix();
        hudmatrix.scale(scale, scale, 1);
        flushhudmatrix();

        draw_text(
            text,
            int(pos.x),
            int(pos.y),
            0xFF, 0xFF, 0xFF,
            alpha
        );

        pophudmatrix();

        return true;
    }

    static MatchDuels duels;

    DuelScore duelscore(int opponent)
    {
        fpsent *viewer = hudplayer();
        const int cn = viewer->clientnum;
        DuelScore result = { "-" };
        if(viewer->state != CS_SPECTATOR && cn != opponent &&
           MatchDuels::valid(cn) && MatchDuels::valid(opponent))
            formatstring(result.text, "%d-%d", duels.kills[cn][opponent], duels.kills[opponent][cn]);
        return result;
    }

    void killed(fpsent *d, fpsent *actor, int fragdelta)
    {
        if(d->state==CS_EDITING)
        {
            d->editstate = CS_DEAD;
            d->deaths++;
            if(d!=player1) d->resetinterp();
            return;
        }
        else if((d->state!=CS_ALIVE && d->state != CS_LAGGED && d->state != CS_SPAWNING) || intermission) return;

        if(actor->type == ENT_PLAYER && d->type == ENT_PLAYER && !isteam(actor->team, d->team))
            duels.record(actor->clientnum, d->clientnum);

        int streakfrag = updatekillstreak(d, actor, fragdelta);

        if(cmode) cmode->died(d, actor);

        fpsent *h = followingplayer(player1);
        int contype = d==h || actor==h ? CON_FRAG_SELF : CON_FRAG_OTHER;
        const char *dname = "", *aname = "";
        if(m_teammode && teamcolorfrags)
        {
            dname = teamcolorname(d, "you");
            aname = teamcolorname(actor, "you");
        }
        else
        {
            dname = colorname(d, NULL, "", "", "you");
            aname = colorname(actor, NULL, "", "", "you");
        }
        if(actor->type==ENT_AI)
            conoutf(contype, "\f2%s got killed by %s!", dname, aname);
        else if(d==actor || actor->type==ENT_INANIMATE)
        {
            d->suicides++;
            conoutf(contype, "\f2%s suicided%s", dname, d==player1 ? "!" : "");
        }
        else if(isteam(d->team, actor->team))
        {
            contype |= CON_TEAMKILL;
            if(actor==player1) conoutf(contype, "\f6%s fragged a teammate (%s)", aname, dname);
            else if(d==player1) conoutf(contype, "\f6%s got fragged by a teammate (%s)", dname, aname);
            else conoutf(contype, "\f2%s fragged a teammate (%s)", aname, dname);
        }
        else
        {
            if(d==player1) conoutf(contype, "\f2%s got fragged by %s", dname, aname);
            else conoutf(contype, "\f2%s fragged %s", aname, dname);
        }
        if(hudfragmessageforcecolors && !m_teammode)
        {
            dname = colorname(d, NULL, d==h ? "\fs\f1" : "\fs\f3", "\fr", NULL);
            aname = colorname(actor, NULL, actor==h ? "\fs\f1" : "\fs\f3", "\fr", NULL);
        }
        if(h==player1 && d==player1) dname = "\fs\f2you\fr";
        if(h==player1 && actor==player1) aname = "\fs\f2you\fr";

        // Capture presentation roles once, at event time, rather than
        // guessing from stripped player names in RmlUi. Respect the legacy
        // force-colour and team-colour settings.
        const auto frag_tone = [h](const fpsent *p) -> int
        {
            if(p == h) return FRAG_TONE_SELF;
            if(m_teammode && teamcolorfrags)
                return isteam(p->team, h->team) ? FRAG_TONE_ALLY : FRAG_TONE_ENEMY;
            return (hudfragmessageforcecolors && !m_teammode)
                ? FRAG_TONE_ENEMY : FRAG_TONE_NEUTRAL;
        };
        const int victim_tone = frag_tone(d);
        const int attacker_tone = frag_tone(actor);
        if(d==actor)
        {
            addfragmessage(contype, NULL, dname, HICON_TOKEN-HICON_FIST,
                           FRAG_TONE_NEUTRAL, victim_tone);
        }
        else if(streakfrag >= 2)
        {
            if(killstreakmilestone(streakfrag))
            {
                // Milestones replace the regular frag message.
                clearfragmessages();

                streakmilestonevalue = streakfrag;
                streakmilestonemillis = lastmillis;
            }
            else
            {
                // A regular streak frag immediately replaces any active milestone.
                streakmilestonevalue = 0;
                streakmilestonemillis = 0;

                string streakname;

                // Use Sauerbraten's built-in yellow for streak counters.
                // Intentional improvement shared with vanilla: always YOU xN.
                formatstring(streakname, "\fs\f2YOU x%d\fr", streakfrag);

                addfragmessage(
                    contype,
                    streakname,
                    dname,
                    d->lasthitpushgun,
                    FRAG_TONE_SELF, victim_tone, streakfrag
                );
            }
        }
        else
        {
            addfragmessage(contype, aname, dname, d->lasthitpushgun,
                           attacker_tone, victim_tone);
        }
        // RmlUi observes the SAME filtered fragmessages queue as vanilla.
        // No separate submit-on-kill path (which showed third-party kills
        // regardless of hudfragmessagefilter and replaced earlier rows).
        deathstate(d);
		ai::killed(d, actor);
    }

    void timeupdate(int secs)
    {
        server::timeupdate(secs);
        if(secs > 0)
        {
            maplimit = lastmillis + secs*1000;
        }
        else
        {
            intermission = true;
            player1->attacking = false;
            if(cmode) cmode->gameover();
            conoutf(CON_GAMEINFO, "\f2intermission:");
            conoutf(CON_GAMEINFO, "\f2game has ended!");
            if(m_ctf) conoutf(CON_GAMEINFO, "\f2player frags: %d, flags: %d, deaths: %d", player1->frags, player1->flags, player1->deaths);
            else if(m_collect) conoutf(CON_GAMEINFO, "\f2player frags: %d, skulls: %d, deaths: %d", player1->frags, player1->flags, player1->deaths);
            else conoutf(CON_GAMEINFO, "\f2player frags: %d, deaths: %d", player1->frags, player1->deaths);
            int accuracy = (player1->totaldamage*100)/max(player1->totalshots, 1);
            conoutf(CON_GAMEINFO, "\f2player total damage dealt: %d, damage wasted: %d, accuracy(%%): %d", player1->totaldamage, player1->totalshots-player1->totaldamage, accuracy);
            if(m_sp) spsummary(accuracy);

            showscores(true);
            disablezoom();

            execident("intermission");
        }
    }

    PLAYER_VARGS_ICOMMAND(getfrags, intret(p->frags));
    PLAYER_VARGS_ICOMMAND(getflags, intret(p->flags));
    PLAYER_VARGS_ICOMMAND(getdeaths, intret(p->deaths));
    PLAYER_VARGS_ICOMMAND(gettotaldamage, intret(playerdamage(p, DMG_DEALT)));
    PLAYER_VARGS_ICOMMAND(gettotalshots, intret(playerdamage(p, DMG_POTENTIAL)));

    vector<fpsent *> clients;

    fpsent *newclient(int cn)   // ensure valid entity
    {
        if(cn < 0 || cn > max(0xFF, MAXCLIENTS + MAXBOTS))
        {
            neterr("clientnum", false);
            return NULL;
        }

        if(cn == player1->clientnum) return player1;

        while(cn >= clients.length()) clients.add(NULL);
        if(!clients[cn])
        {
            fpsent *d = new fpsent;
            static unsigned nextserial = 0;
            d->clientnum = cn;
            d->clientserial = ++nextserial;
            clients[cn] = d;
            players.add(d);
        }
        return clients[cn];
    }

    fpsent *getclient(int cn)   // ensure valid entity
    {
        if(cn == player1->clientnum) return player1;
        return clients.inrange(cn) ? clients[cn] : NULL;
    }

    void clientdisconnected(int cn, bool notify)
    {
        if(!clients.inrange(cn)) return;
        if(following==cn)
        {
            if(followdir) nextfollow(followdir);
            else stopfollowing();
        }
        duels.forget(cn);
        unignore(cn);
        fpsent *d = clients[cn];
        if(!d) return;
        if(notify && d->name[0]) conoutf("\f4leave:\f7 %s", colorname(d));
        removeweapons(d);
        removetrackedparticles(d);
        removetrackeddynlights(d);
        if(cmode) cmode->removeplayer(d);
        players.removeobj(d);
        DELETEP(clients[cn]);
        cleardynentcache();
    }

    void clearclients(bool notify)
    {
        loopv(clients) if(clients[i]) clientdisconnected(i, notify);
    }

    void initclient()
    {
        player1 = spawnstate(new fpsent);
        filtertext(player1->name, "unnamed", false, false, MAXNAMELEN);
        players.add(player1);
    }

    VARP(showmodeinfo, 0, 1, 1);

    void startgame()
    {
        clearmovables();
        clearmonsters();

        clearprojectiles();
        clearbouncers();
        clearragdolls();

        clearteaminfo();

        duels.reset();
        clearfragmessages();

        // reset perma-state
        loopv(players)
        {
            fpsent *d = players[i];
            d->frags = d->flags = 0;
            d->deaths = 0;
            d->totaldamage = 0;
            d->totalshots = 0;
            d->suicides = 0;
            d->maxhealth = 100;
            d->lifesequence = -1;
            d->respawned = d->suicided = -2;
            d->stats.reset();
        }

        setclientmode();

        intermission = false;
        maptime = maprealtime = 0;
        maplimit = -1;

        if(cmode)
        {
            cmode->preload();
            cmode->setup();
        }

        conoutf(CON_GAMEINFO, "\f2game mode is %s", server::modename(gamemode));

        if(m_sp)
        {
            defformatstring(scorename, "bestscore_%s", getclientmap());
            const char *best = getalias(scorename);
            if(*best) conoutf(CON_GAMEINFO, "\f2try to beat your best score so far: %s", best);
        }
        else
        {
            const char *info = m_valid(gamemode) ? gamemodes[gamemode - STARTGAMEMODE].info : NULL;
            if(showmodeinfo && info) conoutf(CON_GAMEINFO, "\f0%s", info);
        }

        if(player1->playermodel != playermodel) switchplayermodel(playermodel);

        showscores(false);
        disablezoom();
        lasthit = 0;
        closekillstreaklife();
    }

    void loadingmap(const char *name)
    {
        execident("playsong");
    }

    void startmap(const char *name)   // called just after a map load
    {
        ai::savewaypoints();
        ai::clearwaypoints(true);

        respawnent = -1; // so we don't respawn at an old spot
        if(!m_mp(gamemode)) spawnplayer(player1);
        else findplayerspawn(player1, -1);
        entities::resetspawns();
        copystring(clientmap, name ? name : "");

        sendmapinfo();
    }

    const char *getmapinfo()
    {
        return showmodeinfo && m_valid(gamemode) ? gamemodes[gamemode - STARTGAMEMODE].info : NULL;
    }

    const char *getscreenshotinfo()
    {
        return server::modename(gamemode, NULL);
    }

    void physicstrigger(physent *d, bool local, int floorlevel, int waterlevel, int material)
    {
        if(d->type==ENT_INANIMATE) return;
        if     (waterlevel>0) { if(material!=MAT_LAVA) playsound(S_SPLASH1, d==player1 ? NULL : &d->o); }
        else if(waterlevel<0) playsound(material==MAT_LAVA ? S_BURN : S_SPLASH2, d==player1 ? NULL : &d->o);
        if     (floorlevel>0) { if(d==player1 || d->type!=ENT_PLAYER || ((fpsent *)d)->ai) msgsound(S_JUMP, d); }
        else if(floorlevel<0) { if(d==player1 || d->type!=ENT_PLAYER || ((fpsent *)d)->ai) msgsound(S_LAND, d); }
    }

    void dynentcollide(physent *d, physent *o, const vec &dir)
    {
        switch(d->type)
        {
            case ENT_AI: if(dir.z > 0) stackmonster((monster *)d, o); break;
            case ENT_INANIMATE: if(dir.z > 0) stackmovable((movable *)d, o); break;
        }
    }

    void msgsound(int n, physent *d)
    {
        if(!d || d==player1)
        {
            addmsg(N_SOUND, "ci", d, n);
            if(demorecord) recordmsg(N_SOUND, "ci", d, n);
            playsound(n);
        }
        else
        {
            if(d->type==ENT_PLAYER && ((fpsent *)d)->ai)
            {
                addmsg(N_SOUND, "ci", d, n);
                if(demorecord) recordmsg(N_SOUND, "ci", d, n);
            }
            playsound(n, &d->o);
        }
    }

    int numdynents() { return players.length()+monsters.length()+movables.length(); }

    dynent *iterdynents(int i)
    {
        if(i<players.length()) return players[i];
        i -= players.length();
        if(i<monsters.length()) return (dynent *)monsters[i];
        i -= monsters.length();
        if(i<movables.length()) return (dynent *)movables[i];
        return NULL;
    }

    bool duplicatename(fpsent *d, const char *name = NULL, const char *alt = NULL)
    {
        if(!name) name = d->name;
        if(alt && d != player1 && !strcmp(name, alt)) return true;
        loopv(players) if(d!=players[i] && !strcmp(name, players[i]->name)) return true;
        return false;
    }

    static string cname[3];
    static int cidx = 0;

    const char *colorname(fpsent *d, const char *name, const char *prefix, const char *suffix, const char *alt)
    {
        if(!name) name = alt && d == player1 ? alt : d->name;
        bool dup = !name[0] || duplicatename(d, name, alt) || d->aitype != AI_NONE;
        if(dup || prefix[0] || suffix[0])
        {
            cidx = (cidx+1)%3;
            if(dup) formatstring(cname[cidx], d->aitype == AI_NONE ? "%s%s \fs\f5(%d)\fr%s" : "%s%s \fs\f5[%d]\fr%s", prefix, name, d->clientnum, suffix);
            else formatstring(cname[cidx], "%s%s%s", prefix, name, suffix);
            return cname[cidx];
        }
        return name;
    }

    VARP(teamcolortext, 0, 1, 1);

    const char *teamcolorname(fpsent *d, const char *alt)
    {
        if(!teamcolortext || !m_teammode || d->state==CS_SPECTATOR) return colorname(d, NULL, "", "", alt);
        return colorname(d, NULL, isteam(d->team, player1->team) ? "\fs\f1" : "\fs\f3", "\fr", alt);
    }

    const char *teamcolor(const char *name, bool sameteam, const char *alt)
    {
        if(!teamcolortext || !m_teammode) return sameteam || !alt ? name : alt;
        cidx = (cidx+1)%3;
        formatstring(cname[cidx], sameteam ? "\fs\f1%s\fr" : "\fs\f3%s\fr", sameteam || !alt ? name : alt);
        return cname[cidx];
    }

    const char *teamcolor(const char *name, const char *team, const char *alt)
    {
        return teamcolor(name, team && isteam(team, player1->team), alt);
    }

    VARP(teamsounds, 0, 1, 1);

    void teamsound(bool sameteam, int n, const vec *loc)
    {
        playsound(n, loc, NULL, teamsounds ? (m_teammode && sameteam ? SND_USE_ALT : SND_NO_ALT) : 0);
    }

    void teamsound(fpsent *d, int n, const vec *loc)
    {
        teamsound(isteam(d->team, player1->team), n, loc);
    }

    void suicide(physent *d)
    {
        if(d==player1 || (d->type==ENT_PLAYER && ((fpsent *)d)->ai))
        {
            if(d->state!=CS_ALIVE) return;
            fpsent *pl = (fpsent *)d;
            if(!m_mp(gamemode)) killed(pl, pl);
            else
            {
                int seq = (pl->lifesequence<<16)|((lastmillis/1000)&0xFFFF);
                if(pl->suicided!=seq) { addmsg(N_SUICIDE, "rc", pl); pl->suicided = seq; }
            }
        }
        else if(d->type==ENT_AI) suicidemonster((monster *)d);
        else if(d->type==ENT_INANIMATE) suicidemovable((movable *)d);
    }
    ICOMMAND(suicide, "", (), suicide(player1));

    bool needminimap() { return m_ctf || m_protect || m_hold || m_capture || m_collect; }

    void drawicon(int icon, float x, float y, float sz)
    {
        settexture("packages/hud/items.png");
        float tsz = 0.25f, tx = tsz*(icon%4), ty = tsz*(icon/4);
        gle::defvertex(2);
        gle::deftexcoord0();
        gle::begin(GL_TRIANGLE_STRIP);
        gle::attribf(x,    y);    gle::attribf(tx,     ty);
        gle::attribf(x+sz, y);    gle::attribf(tx+tsz, ty);
        gle::attribf(x,    y+sz); gle::attribf(tx,     ty+tsz);
        gle::attribf(x+sz, y+sz); gle::attribf(tx+tsz, ty+tsz);
        gle::end();
    }

    float abovegameplayhud(int w, int h)
    {
        switch(hudplayer()->state)
        {
            case CS_EDITING:
            case CS_SPECTATOR:
                return 1;
            default:
                return 1650.0f/1800.0f;
        }
    }

    int ammohudup[3] = { GUN_CG, GUN_RL, GUN_GL },
        ammohuddown[3] = { GUN_RIFLE, GUN_SG, GUN_PISTOL },
        ammohudcycle[7] = { -1, -1, -1, -1, -1, -1, -1 };

    ICOMMAND(ammohudup, "V", (tagval *args, int numargs),
    {
        loopi(3) ammohudup[i] = i < numargs ? getweapon(args[i].getstr()) : -1;
    });

    ICOMMAND(ammohuddown, "V", (tagval *args, int numargs),
    {
        loopi(3) ammohuddown[i] = i < numargs ? getweapon(args[i].getstr()) : -1;
    });

    ICOMMAND(ammohudcycle, "V", (tagval *args, int numargs),
    {
        loopi(7) ammohudcycle[i] = i < numargs ? getweapon(args[i].getstr()) : -1;
    });

    VARP(ammohud, 0, 1, 1);

    static const float STATUS_ICON_SIZE = 92.0f;
    static const float STATUS_BLOCK_WIDTH = 300.0f;
    static const float STATUS_DOCK_Y = 1662.0f;

    static float statusdockcenter(int w, int h)
    {
        const float virtual_width = h > 0 ? 1800.0f*w/h : 3200.0f;
        const float half_width = 1.5f*STATUS_BLOCK_WIDTH;
        const float clear_of_chat = 0.46f*virtual_width + half_width + 30.0f;
        return min(virtual_width - half_width - 30.0f,
            max(0.60f*virtual_width, clear_of_chat));
    }

    static void drawstatusvalue(int icon, const char *value, float x,
        const bvec &color, int alpha = 0xFF)
    {
        gle::color(bvec(0xFF, 0xFF, 0xFF), alpha);
        drawicon(icon, x, STATUS_DOCK_Y, STATUS_ICON_SIZE);
        gle::colorf(1, 1, 1);

        const float scale = 1.35f;
        pushhudmatrix();
        hudmatrix.scale(scale, scale, 1);
        flushhudmatrix();
        draw_text(value, (x + STATUS_ICON_SIZE + 18.0f)/scale,
            (STATUS_DOCK_Y + 18.0f)/scale,
            color.r, color.g, color.b, alpha);
        pophudmatrix();
    }

    static void drawammohud(fpsent *d, float x, float y, float size)
    {
        const float small_scale = 1.0f/3.2f;
        pushhudmatrix();
        hudmatrix.scale(small_scale, small_scale, 1);
        flushhudmatrix();

        float xup = (x + size)*3.2f;
        float yup = y*3.2f + 0.1f*size;
        loopi(3)
        {
            const int gun = ammohudup[i];
            if(gun < GUN_FIST || gun > GUN_PISTOL ||
               gun == d->gunselect || !d->ammo[gun]) continue;
            drawicon(HICON_FIST+gun, xup, yup, size);
            yup += size;
        }

        float xdown = x*3.2f - size;
        float ydown = (y + size)*3.2f - 0.1f*size;
        for(int i = 2; i >= 0; --i)
        {
            const int gun = ammohuddown[i];
            if(gun < GUN_FIST || gun > GUN_PISTOL ||
               gun == d->gunselect || !d->ammo[gun]) continue;
            ydown -= size;
            drawicon(HICON_FIST+gun, xdown, ydown, size);
        }

        int offset = 0, num = 0;
        loopi(7)
        {
            const int gun = ammohudcycle[i];
            if(gun < GUN_FIST || gun > GUN_PISTOL) continue;
            if(gun == d->gunselect) offset = i + 1;
            else if(d->ammo[gun]) ++num;
        }
        float xcycle = (x + size/2.0f)*3.2f + 0.5f*num*size;
        const float ycycle = y*3.2f - size;
        loopi(7)
        {
            const int gun = ammohudcycle[(i + offset)%7];
            if(gun < GUN_FIST || gun > GUN_PISTOL ||
               gun == d->gunselect || !d->ammo[gun]) continue;
            xcycle -= size;
            drawicon(HICON_FIST+gun, xcycle, ycycle, size);
        }

        pophudmatrix();
    }

    VARP(healthcolors, 0, 1, 1);
    VARP(cowgameplayhud, 0, 1, 1); // 0 = original OpenGL status, 1 = RmlUi

    bool nativegameplayhud()
    {
        return cowgameplayhud && cowui::gameplayhudactive();
    }

    extern int ammobar;

    float statushudy() { return STATUS_DOCK_Y; }
    float statushudiconsize() { return STATUS_ICON_SIZE; }
    float statushudtexty() { return STATUS_DOCK_Y + 18.0f; }

    float statushudnextx(int w, int h, const fpsent *d)
    {
        return statusdockcenter(w, h) + 1.5f*STATUS_BLOCK_WIDTH +
            (d && d->quadmillis ? STATUS_ICON_SIZE + 24.0f : 0.0f);
    }

    void drawhudicons(fpsent *d, int w, int h)
    {
        const float center = statusdockcenter(w, h);
        const float start = center - 1.5f*STATUS_BLOCK_WIDTH;
        defformatstring(health, "%d", d->state==CS_DEAD ? 0 : d->health);
        const bvec healthcolor = bvec::hexcolor(healthcolors && !m_insta
            ? (d->state==CS_DEAD ? COL_GRAY : (d->health<=25 ? COL_RED
                : (d->health<=50 ? COL_ORANGE : (d->health<=100
                    ? COL_WHITE : COL_CYAN)))) : COL_WHITE);
        if(d->state != CS_DEAD && d->maxhealth > 100)
            formatstring(health, "%d/%d", d->health, d->maxhealth);
        drawstatusvalue(HICON_HEALTH, health, start, healthcolor);

        if(d->state!=CS_DEAD)
        {
            defformatstring(armour, "%d", d->armour);
            drawstatusvalue(HICON_BLUE_ARMOUR+d->armourtype, armour,
                start + STATUS_BLOCK_WIDTH, bvec(0xFF, 0xFF, 0xFF),
                d->armour ? 0xFF : 0x68);

            defformatstring(ammo, "%d", d->ammo[d->gunselect]);
            const float ratio = d->gunselect >= GUN_SG &&
                d->gunselect <= GUN_PISTOL
                ? float(d->ammo[d->gunselect])/
                    max(itemstats[d->gunselect-GUN_SG].add, 1)
                : 1.0f;
            const bvec ammocolor = bvec::hexcolor(
                d->ammo[d->gunselect] == 0 ? COL_RED :
                (ratio < 0.5f ? COL_ORANGE : COL_WHITE));
            drawstatusvalue(HICON_FIST+d->gunselect, ammo,
                start + 2.0f*STATUS_BLOCK_WIDTH, ammocolor);

            if(d->quadmillis)
                drawicon(HICON_QUAD, start + 3.0f*STATUS_BLOCK_WIDTH + 12.0f,
                    STATUS_DOCK_Y, STATUS_ICON_SIZE);
            if(ammohud && !ammobar)
                drawammohud(d, start + 2.0f*STATUS_BLOCK_WIDTH,
                    STATUS_DOCK_Y, STATUS_ICON_SIZE);
        }
    }

    VARP(gameclock, 0, 0, 1);
    FVARP(gameclockscale, 0.5, 1.0, 2.0);
    HVARP(gameclockcolour, 0, COL_WHITE, COL_WHITE);
    VARP(gameclockalpha, 0, 255, 255);
    HVARP(gameclocklowcolour, 0, COL_ORANGE, COL_WHITE);
    VARP(gameclockalign, -1, 0, 1);
    FVARP(gameclockx, 0.0, 0.50, 1.0);
    FVARP(gameclocky, 0.0, 0.03, 1.0);

    void drawgameclock(int w, int h)
    {
        int secs = max(maplimit-lastmillis + 999, 0)/1000, mins = secs/60;
        secs %= 60;

        defformatstring(buf, "%d:%02d", mins, secs);
        int tw = 0, th = 0;
        text_bounds(buf, tw, th);

        vec2 offset = vec2(gameclockx, gameclocky).mul(vec2(w, h).div(gameclockscale));
        if(gameclockalign == 1) offset.x -= tw;
        else if(gameclockalign == 0) offset.x -= tw/2.0f;
        offset.y -= th/2.0f;

        pushhudmatrix();
        hudmatrix.scale(gameclockscale, gameclockscale, 1);
        flushhudmatrix();

        int color = mins < 1 ? gameclocklowcolour : gameclockcolour;
        draw_text(buf, int(offset.x), int(offset.y), (color>>16)&0xFF, (color>>8)&0xFF, color&0xFF, gameclockalpha);

        pophudmatrix();
    }

    extern int hudscore;
    extern void drawhudscore(int w, int h);

    VARP(ammobar, 0, 0, 1);
    VARP(ammobaralign, -1, 0, 1);
    VARP(ammobarhorizontal, 0, 0, 1);
    VARP(ammobarflip, 0, 0, 1);
    VARP(ammobarhideempty, 0, 1, 1);
    VARP(ammobarsep, 0, 20, 500);
    VARP(ammobarcountsep, 0, 20, 500);
    FVARP(ammobarcountscale, 0.5, 1.5, 2);
    FVARP(ammobarx, 0, 0.025f, 1.0f);
    FVARP(ammobary, 0, 0.5f, 1.0f);
    FVARP(ammobarscale, 0.1f, 0.5f, 1.0f);

    void drawammobarcounter(const vec2 &center, const fpsent *p, int gun)
    {
        vec2 icondrawpos = vec2(center).sub(HICON_SIZE / 2);
        int alpha = p->ammo[gun] ? 0xFF : 0x7F;
        gle::color(bvec(0xFF, 0xFF, 0xFF), alpha);
        drawicon(HICON_FIST + gun, icondrawpos.x, icondrawpos.y);

        int fw, fh; text_bounds("000", fw, fh);
        float labeloffset = HICON_SIZE / 2.0f + ammobarcountsep + ammobarcountscale * (ammobarhorizontal ? fh : fw) / 2.0f;
        vec2 offsetdir = (ammobarhorizontal ? vec2(0, 1) : vec2(1, 0)).mul(ammobarflip ? -1 : 1);
        vec2 labelorigin = vec2(offsetdir).mul(labeloffset).add(center);

        pushhudmatrix();
        hudmatrix.translate(labelorigin.x, labelorigin.y, 0);
        hudmatrix.scale(ammobarcountscale, ammobarcountscale, 1);
        flushhudmatrix();

        defformatstring(label, "%d", p->ammo[gun]);
        int tw, th; text_bounds(label, tw, th);
        vec2 textdrawpos = vec2(-tw, -th).div(2);
        float ammoratio = (float)p->ammo[gun] / itemstats[gun-GUN_SG].add;
        bvec color = bvec::hexcolor(p->ammo[gun] == 0 || ammoratio >= 1.0f ? COL_WHITE : (ammoratio >= 0.5f ? COL_ORANGE : COL_RED));
        draw_text(label, textdrawpos.x, textdrawpos.y, color.r, color.g, color.b, alpha);

        pophudmatrix();
    }

    static inline bool ammobargunvisible(const fpsent *d, int gun, bool hideempty)
    {
        if(d->ammo[gun] > 0 || d->gunselect == gun) return true;
        if(hideempty) return false;
        if(m_efficiency) return gun!=GUN_PISTOL;
        if(m_insta) return gun==GUN_RIFLE;
        return true;
    }

    void drawammobar(int w, int h, fpsent *p)
    {
        if(m_insta) return;

        int NUMPLAYERGUNS = GUN_PISTOL - GUN_SG + 1;
        int numvisibleguns = NUMPLAYERGUNS;
        loopi(NUMPLAYERGUNS) if(!ammobargunvisible(p, GUN_SG + i, ammobarhideempty!=0)) numvisibleguns--;

        vec2 origin = vec2(ammobarx, ammobary).mul(vec2(w, h).div(ammobarscale));
        vec2 offsetdir = ammobarhorizontal ? vec2(1, 0) : vec2(0, 1);
        float stepsize = HICON_SIZE + ammobarsep;
        float initialoffset = (ammobaralign - 1) * (numvisibleguns - 1) * stepsize / 2;

        pushhudmatrix();
        hudmatrix.scale(ammobarscale, ammobarscale, 1);
        flushhudmatrix();

        int numskippedguns = 0;
        loopi(NUMPLAYERGUNS) if(ammobargunvisible(p, GUN_SG + i, ammobarhideempty!=0))
        {
            float offset = initialoffset + (i - numskippedguns) * stepsize;
            vec2 drawpos = vec2(offsetdir).mul(offset).add(origin);
            drawammobarcounter(drawpos, p, GUN_SG + i);
        }
        else numskippedguns++;

        pophudmatrix();
    }

    VARP(huddemorecording, 0, 1, 1);

    static void drawdemorecording(int w, int h)
        {
            if(!huddemorecording || !demorecord) return;

            const char *text = "\fs\f3REC\fr";

            int tw = 0, th = 0;
            text_bounds(text, tw, th);

            const float scale = 0.5f;

            // Place the indicator near the top-right corner.
            vec2 pos = vec2(0.98f, 0.035f).mul(vec2(w, h).div(scale));

            // Right-align the text.
            pos.x -= tw;
            pos.y -= th / 2.0f;

            // Blink between full and reduced opacity.
            int alpha = ((totalmillis / 500) % 2) ? 120 : 255;

            pushhudmatrix();
            hudmatrix.scale(scale, scale, 1);
            flushhudmatrix();

            draw_text(
                text,
                int(pos.x),
                int(pos.y),
                0xFF, 0xFF, 0xFF,
                alpha
            );

            pophudmatrix();
        }

        VARP(huddemoplayback, 0, 1, 1);
        FVARP(huddemoplaybackscale, 0.25f, 0.50f, 1.0f);
        VARP(demoplaybackkeys, 0, 1, 1);

        ICOMMAND(demoplaybackhelp, "", (),
        {
            conoutf("demo playback controls:");
            conoutf("  Space: play/pause");
            conoutf("  Left/Right: rewind/forward 5 seconds (Shift: 30 seconds)");
            conoutf("  Home/End: beginning/end");
            conoutf("  Alt+Left/Right: previous/next recorded frame");
            conoutf("  Alt+Up/Down: increase/decrease playback speed");
            conoutf("  Hold Alt: interact with the RmlUi playback controls");
            conoutf("set demoplaybackkeys to 0 to replace keyboard shortcuts with custom binds");
            conoutf("bind commands: demoplaypause, demoforward, demorewind, demoseek,");
            conoutf("               demostep, demospeed, demospeedup, demospeeddown");
        });

        ICOMMAND(demoplaypause, "", (),
        {
            server::toggledemopause();
        });

        ICOMMAND(demoforward, "i", (int *seconds),
        {
            server::demoforward(min(max(*seconds, 1), INT_MAX / 1000) * 1000);
        });

        ICOMMAND(demorewind, "i", (int *seconds),
        {
            server::demorewind(min(max(*seconds, 1), INT_MAX / 1000) * 1000);
        });

        ICOMMAND(demoseek, "i", (int *millis),
        {
            server::demoseekabsolute(*millis);
        });

        ICOMMAND(demostep, "i", (int *direction),
        {
            server::demostep(*direction);
        });

        static const int demospeeds[] = { 25, 50, 100, 200, 400 };

        static void cycledemospeed(int direction)
        {
            if(!server::demoplaybackactive() || !direction) return;

            if(direction > 0)
            {
                loopi(sizeof(demospeeds) / sizeof(demospeeds[0]))
                    if(demospeeds[i] > gamespeed)
                    {
                        server::setdemoplaybackspeed(demospeeds[i]);
                        return;
                    }
                server::setdemoplaybackspeed(demospeeds[0]);
            }
            else
            {
                for(int i = int(sizeof(demospeeds) / sizeof(demospeeds[0])) - 1; i >= 0; --i)
                    if(demospeeds[i] < gamespeed)
                    {
                        server::setdemoplaybackspeed(demospeeds[i]);
                        return;
                    }
                server::setdemoplaybackspeed(demospeeds[sizeof(demospeeds) / sizeof(demospeeds[0]) - 1]);
            }
        }

        ICOMMAND(demospeed, "i", (int *speed),
        {
            server::setdemoplaybackspeed(*speed);
        });

        ICOMMAND(demospeedup, "", (), cycledemospeed(1));
        ICOMMAND(demospeeddown, "", (), cycledemospeed(-1));

        bool cursoractive()
        {
            return huddemoplayback && server::demoplaybackactive() && (SDL_GetModState() & KMOD_ALT);
        }

        bool keyevent(int code, bool isdown, int modstate)
        {
            if(!server::demoplaybackactive()) return false;

            if(code == SDLK_LALT || code == SDLK_RALT) return true;
            if(modstate & KMOD_GUI) return false;

            if(code < 0 && cursoractive()) return true;
            if(!demoplaybackkeys) return false;

            switch(code)
            {
                case SDLK_SPACE:
                    if(isdown) server::toggledemopause();
                    return true;

                case SDLK_RIGHT:
                    if(isdown)
                    {
                        if(modstate & KMOD_ALT) server::demostep(1);
                        else server::demoforward((modstate & KMOD_SHIFT) ? 30000 : 5000);
                    }
                    return true;

                case SDLK_LEFT:
                    if(isdown)
                    {
                        if(modstate & KMOD_ALT) server::demostep(-1);
                        else server::demorewind((modstate & KMOD_SHIFT) ? 30000 : 5000);
                    }
                    return true;

                case SDLK_HOME:
                    if(isdown) server::demoseekabsolute(0);
                    return true;

                case SDLK_END:
                    if(isdown) server::demoseekabsolute(INT_MAX);
                    return true;

                case SDLK_UP:
                    if(!(modstate & KMOD_ALT)) break;
                    if(isdown) cycledemospeed(1);
                    return true;

                case SDLK_DOWN:
                    if(!(modstate & KMOD_ALT)) break;
                    if(isdown) cycledemospeed(-1);
                    return true;
            }

            return false;
        }

    void gameplayhud(int w, int h)
    {
        const bool use_modern_frag = modernfragfeedback && !m_edit && !m_sp &&
            (hudfragmessages == 1 || (hudfragmessages == 2 && !m_insta));
        cowui::setfragfeedbackallowed(use_modern_frag);
        if(use_modern_frag && cowui::fragfeedbackactive())
        {
            cowui::FragFeedbackSnapshot snapshot;
            snapshot.x = hudfragmessagex;
            snapshot.y = hudfragmessagey;
            snapshot.scale = hudfragmessagescale;
            snapshot.stack_direction = hudfragmessagestackdir;
            snapshot.duration_ms = int(hudfragmessageduration * 1000.0f);
            snapshot.fade = hudfragmessagefade != 0;
            snapshot.milestone_scale = streakmilestonescale;

            // Reproduce drawstreakmilestone() precedence and expiry.
            if(streakmilestonevalue && streakmilestonemillis)
            {
                if(lastmillis - streakmilestonemillis <=
                   snapshot.duration_ms + (snapshot.fade ? 255 : 0))
                {
                    snapshot.milestone = streakmilestonevalue;
                    snapshot.milestone_timestamp = streakmilestonemillis;
                }
                else
                {
                    streakmilestonevalue = 0;
                    streakmilestonemillis = 0;
                }
            }

            expirefragmessages();
            for(int i = fragmessages.length() - 1;
                i >= 0 && snapshot.count < cowui::MaxFragFeedbackRows; --i)
            {
                const fragmessage &message = fragmessages[i];
                cowui::FragFeedbackRow &row = snapshot.rows[snapshot.count++];
                copystring(row.attacker, message.attackername, sizeof(row.attacker));
                copystring(row.victim, message.victimname, sizeof(row.victim));
                row.weapon = message.weapon;
                row.flag = message.flag;
                row.timestamp = message.fragtime;
                row.combo = message.combo;
                row.attacker_tone = message.attacker_tone;
                row.victim_tone = message.victim_tone;
            }
            cowui::syncfragfeedback(snapshot);
        }
        if(cowui::matchhudactive() && (m_edit || m_sp))
            cowui::submitmatchhud(false, false, false, false, 0, 0, true, nullptr);
        pushhudmatrix();
        hudmatrix.scale(h/1800.0f, h/1800.0f, 1);
        flushhudmatrix();

        fpsent *d = hudplayer();
        const bool modern_status = cowgameplayhud && cowui::gameplayhudactive();
        cowui::GameplayHudSnapshot status;
        status.enabled = modern_status;
        status.demo_recording = huddemorecording && demorecord;
        status.demo_recording_bright = ((totalmillis / 500) % 2) == 0;
        status.show = d && d->state != CS_EDITING && d->state != CS_SPECTATOR;
        if(status.show)
        {
            status.alive = d->state != CS_DEAD;
            status.health = status.alive ? d->health : 0;
            status.max_health = d->maxhealth;
            status.armour = d->armour;
            status.armour_type = d->armourtype;
            status.ammo = d->ammo[d->gunselect];
            status.gun = d->gunselect;
            status.quad = d->quadmillis > 0;
            const float virtual_width = h > 0 ? 1800.0f*w/h : 3200.0f;
            status.x = statusdockcenter(w, h) / virtual_width;
            status.y = STATUS_DOCK_Y / 1800.0f;
            status.health_tone = healthcolors && !m_insta ?
                (!status.alive || status.health <= 25 ? 2 :
                 (status.health <= 50 ? 1 : (status.health > 100 ? 3 : 0))) : 0;
            const float ratio = d->gunselect >= GUN_SG &&
                d->gunselect <= GUN_PISTOL
                ? float(status.ammo) / max(itemstats[d->gunselect-GUN_SG].add, 1)
                : 1.0f;
            status.ammo_tone = status.ammo == 0 ? 2 : (ratio < 0.5f ? 1 : 0);
            status.show_secondary_ammo = status.alive && ammohud && !ammobar;
            if(status.show_secondary_ammo)
            {
                int count = 0;
                loopi(3)
                {
                    const int gun = ammohudup[i];
                    if(gun < GUN_FIST || gun > GUN_PISTOL ||
                       gun == d->gunselect || !d->ammo[gun]) continue;
                    status.secondary_up[count++] = gun;
                }

                count = 0;
                for(int i = 2; i >= 0; --i)
                {
                    const int gun = ammohuddown[i];
                    if(gun < GUN_FIST || gun > GUN_PISTOL ||
                       gun == d->gunselect || !d->ammo[gun]) continue;
                    status.secondary_down[count++] = gun;
                }

                int offset = 0;
                loopi(7) if(ammohudcycle[i] == d->gunselect) offset = i + 1;
                count = 0;
                loopi(7)
                {
                    const int gun = ammohudcycle[(i + offset)%7];
                    if(gun < GUN_FIST || gun > GUN_PISTOL ||
                       gun == d->gunselect || !d->ammo[gun]) continue;
                    if(count < cowui::GameplayHudSnapshot::SecondaryCycleSlots)
                        status.secondary_cycle[count++] = gun;
                }
            }
            status.show_ammo_bar = status.alive && ammobar && !m_insta;
            if(status.show_ammo_bar)
            {
                const int numguns = GUN_PISTOL - GUN_SG + 1;
                int visibleguns = numguns;
                loopi(numguns) if(!ammobargunvisible(d, GUN_SG + i,
                    ammobarhideempty != 0)) --visibleguns;
                const float stepsize = HICON_SIZE + ammobarsep;
                const float initialoffset = (ammobaralign - 1) *
                    (visibleguns - 1) * stepsize / 2.0f;
                int skipped = 0;
                loopi(numguns)
                {
                    const int gun = GUN_SG + i;
                    const bool visible = ammobargunvisible(d, gun,
                        ammobarhideempty != 0);
                    status.ammo_bar_visible[i] = visible;
                    status.ammo_bar_count[i] = d->ammo[gun];
                    const float ratio = float(d->ammo[gun]) /
                        itemstats[gun-GUN_SG].add;
                    status.ammo_bar_tone[i] = d->ammo[gun] == 0 || ratio >= 1.0f
                        ? 0 : (ratio >= 0.5f ? 1 : 2);
                    if(!visible) { ++skipped; continue; }
                    const float offset = initialoffset +
                        (i - skipped) * stepsize;
                    status.ammo_bar_x[i] = ammobarx*w +
                        (ammobarhorizontal ? offset*ammobarscale : 0.0f);
                    status.ammo_bar_y[i] = ammobary*h +
                        (ammobarhorizontal ? 0.0f : offset*ammobarscale);
                }
                status.ammo_bar_horizontal = ammobarhorizontal != 0;
                status.ammo_bar_flip = ammobarflip != 0;
                status.ammo_bar_icon_size = HICON_SIZE*ammobarscale;
                status.ammo_bar_label_gap = ammobarcountsep*ammobarscale;
                status.ammo_bar_label_size = 64.0f*ammobarcountscale*
                    ammobarscale;
            }
        }
        if(cmode) cmode->gameplayhud(d, status);
        cowui::syncgameplayhud(status);
        if(d->state!=CS_EDITING)
        {
            if(d->state!=CS_SPECTATOR)
            {
                if(!modern_status) drawhudicons(d, w, h);
            }
            if(cmode) cmode->drawhud(d, w, h);
        }

        pophudmatrix();

        drawdemohitboxes(w, h);

        if(d->state!=CS_EDITING && d->state!=CS_SPECTATOR && d->state!=CS_DEAD)
        {
            if(ammobar && !modern_status) drawammobar(w, h, d);
        }

                if(!m_edit && !m_sp)
        {
            if(cowui::matchhudactive())
            {
                int left_score = 0, right_score = 0;
                bool score_available = false;
                bool blue_on_left = true;
                if(hudscore)
                {
                    const int numgroups = groupplayers();
                    if(m_teammode)
                    {
                        int found = 0;
                        int good_score = 0, evil_score = 0;
                        loopi(numgroups)
                        {
                            const scoregroup &sg = *groups[i];
                            if(!sg.team || !sg.players.length()) continue;
                            if(!strcmp(sg.team, "good")) { good_score = sg.score; found |= 1; }
                            else if(!strcmp(sg.team, "evil")) { evil_score = sg.score; found |= 2; }
                        }
                        // Use the same viewpoint as TAB (hudplayer/followed player).
                        const bool good_left = cowui::teamperspective::good_on_left(
                            cowui::teamperspective::identify(d ? d->team : nullptr));
                        left_score = good_left ? good_score : evil_score;
                        right_score = good_left ? evil_score : good_score;
                        // Only display a 2-sided result when BOTH teams exist.
                        score_available = found == 3;
                    }
                    else if(numgroups && groups[0]->players.length() >= 2)
                    {
                        // Legacy drawhudscore keeps the leading score in the
                        // first slot. Only the slot colours follow the player
                        // being observed; the two slots do not swap.
                        fpsent *observed = followingplayer(player1);
                        scoregroup *group = groups[0];
                        left_score = group->players[0]->frags;
                        const bool watching_leader = observed == group->players[0];
                        right_score = watching_leader || observed->state == CS_SPECTATOR
                            ? group->players[1]->frags : observed->frags;
                        blue_on_left = cowui::teamperspective::blue_on_left_in_ffa(
                            watching_leader, left_score, right_score);
                        score_available = true;
                    }
                }
                const bool clock_available = maplimit >= 0;
                const int match_seconds = clock_available
                    ? max(maplimit - lastmillis + 999, 0) / 1000 : 0;
                defformatstring(match_clock_text, "%d:%02d",
                    match_seconds / 60, match_seconds % 60);
                cowui::submitmatchhud(hudscore != 0, gameclock != 0,
                    score_available, clock_available, left_score, right_score,
                    blue_on_left, match_clock_text);
            }
            else
            {
                if(gameclock) drawgameclock(w, h);
                if(hudscore) drawhudscore(w, h);
            }

            if(hudfragmessages==1 || (hudfragmessages==2 && !m_insta))
            {
                // Native RmlUi notification takes over only after successful init.
                if(!modernfragfeedback || !cowui::fragfeedbackactive())
                {
                    // Legacy fallback keeps every old setting and queue intact.
                    if(!drawstreakmilestone(w, h))
                        drawfragmessages(w, h);
                }
            }
        }
        if(!modern_status) drawdemorecording(w, h);
    }

    int clipconsole(int w, int h)
    {
        if(cmode) return cmode->clipconsole(w, h);
        return 0;
    }

    VARP(teamcrosshair, 0, 1, 1);
    VARP(hitcrosshair, 0, 425, 1000);

    const char *defaultcrosshair(int index)
    {
        switch(index)
        {
            case 2: return "data/hit.png";
            case 1: return "data/teammate.png";
            default: return "data/crosshair.png";
        }
    }
  
    MOD(VARP, crosshairreloadfade, 0, 1, 1);
    MOD(VARP, crosshairreloadrotate, 0, 1, 1);

    int selectcrosshair(vec &color)
    {
        fpsent *d = hudplayer();
        if(d->state==CS_SPECTATOR || d->state==CS_DEAD) return -1;

        if(d->state!=CS_ALIVE) return 0;

        int crosshair = 0;
        if(lasthit && lastmillis - lasthit < hitcrosshair) crosshair = 2;
        else if(teamcrosshair)
        {
            dynent *o = intersectclosest(d->o, worldpos, d);
            if(o && o->type==ENT_PLAYER && isteam(((fpsent *)o)->team, d->team))
            {
                crosshair = 1;
                color = vec(0, 0, 1);
            }
        }

        if(crosshair!=1 && !editmode && !m_insta)
        {
            if(d->health<=25) color = vec(1, 0, 0);
            else if(d->health<=50) color = vec(1, 0.5f, 0);
        }
        if(crosshairreloadfade && m_insta && d->lastattackgun == GUN_RIFLE)
	  {
	    int elapsed = lastmillis - d->lastaction;

	    if(elapsed >= 0 && elapsed < d->gunwait)
	      {
		float progress = clamp(elapsed / float(d->gunwait), 0.0f, 1.0f);

		vec readycolor(color);

		color = vec(1.0f, 0.0f, 0.0f);
		color.mul(1.0f - progress);
		color.add(vec(readycolor).mul(progress));
	      }
	  }
	
        return crosshair;
    }

  float crosshairangle()
  {
    if(!crosshairreloadrotate || !m_insta) return 0.0f;

    fpsent *d = hudplayer();

    if(d->state != CS_ALIVE ||
       d->lastattackgun != GUN_RIFLE ||
       d->gunwait <= 0)
      return 0.0f;

    int elapsed = lastmillis - d->lastaction;

    if(elapsed < 0 || elapsed >= d->gunwait)
        return 0.0f;

    float progress = clamp(
        elapsed / float(d->gunwait),
        0.0f,
        1.0f
    );

    return 45.0f * (1.0f - progress);
}

    void lighteffects(dynent *e, vec &color, vec &dir)
    {
#if 0
        fpsent *d = (fpsent *)e;
        if(d->state!=CS_DEAD && d->quadmillis)
        {
            float t = 0.5f + 0.5f*sinf(2*M_PI*lastmillis/1000.0f);
            color.y = color.y*(1-t) + t;
        }
#endif
    }

    int maxsoundradius(int n)
    {
        switch(n)
        {
            case S_JUMP:
            case S_LAND:
            case S_WEAPLOAD:
            case S_ITEMAMMO:
            case S_ITEMHEALTH:
            case S_ITEMARMOUR:
            case S_ITEMPUP:
            case S_ITEMSPAWN:
            case S_NOAMMO:
            case S_PUPOUT:
                return 340;
            default:
                return 500;
        }
    }

    bool serverinfostartcolumn(g3d_gui *g, int i)
    {
        static const char * const names[] = { "ping ", "players ", "mode ", "map ", "time ", "master ", "host ", "port ", "description " };
        static const float struts[] =       { 7,       7,          12.5f,   14,      7,      8,         14,      7,       24.5f };
        if(size_t(i) >= sizeof(names)/sizeof(names[0])) return false;
        g->pushlist();
        g->text(names[i], COL_GRAY, !i ? " " : NULL);
        if(struts[i]) g->strut(struts[i]);
        g->mergehits(true);
        return true;
    }

    void serverinfoendcolumn(g3d_gui *g, int i)
    {
        g->mergehits(false);
        g->column(i);
        g->poplist();
    }

    const char *mastermodecolor(int n, const char *unknown)
    {
        return (n>=MM_START && size_t(n-MM_START)<sizeof(mastermodecolors)/sizeof(mastermodecolors[0])) ? mastermodecolors[n-MM_START] : unknown;
    }

    const char *mastermodeicon(int n, const char *unknown)
    {
        return (n>=MM_START && size_t(n-MM_START)<sizeof(mastermodeicons)/sizeof(mastermodeicons[0])) ? mastermodeicons[n-MM_START] : unknown;
    }

    bool serverinfoentry(g3d_gui *g, int i, const char *name, int port, const char *sdesc, const char *map, int ping, const vector<int> &attr, int np)
    {
        if(ping < 0 || attr.empty() || attr[0]!=PROTOCOL_VERSION)
        {
            switch(i)
            {
                case 0:
                    if(g->button(" ", COL_WHITE, "serverunk")&G3D_UP) return true;
                    break;

                case 1:
                case 2:
                case 3:
                case 4:
                case 5:
                    if(g->button(" ", COL_WHITE)&G3D_UP) return true;
                    break;

                case 6:
                    if(g->buttonf("%s ", COL_WHITE, NULL, name)&G3D_UP) return true;
                    break;

                case 7:
                    if(g->buttonf("%d ", COL_WHITE, NULL, port)&G3D_UP) return true;
                    break;

                case 8:
                    if(ping < 0)
                    {
                        if(g->button(sdesc, COL_WHITE)&G3D_UP) return true;
                    }
                    else if(g->buttonf("[%s protocol] ", COL_WHITE, NULL, attr.empty() ? "unknown" : (attr[0] < PROTOCOL_VERSION ? "older" : "newer"))&G3D_UP) return true;
                    break;
            }
            return false;
        }

        switch(i)
        {
            case 0:
            {
                const char *icon = attr.inrange(3) && np >= attr[3] ? "serverfull" : (attr.inrange(4) ? mastermodeicon(attr[4], "serverunk") : "serverunk");
                if(g->buttonf("%d ", COL_WHITE, icon, ping)&G3D_UP) return true;
                break;
            }

            case 1:
                if(attr.length()>=4)
                {
                    if(g->buttonf(np >= attr[3] ? "\f3%d/%d " : "%d/%d ", COL_WHITE, NULL, np, attr[3])&G3D_UP) return true;
                }
                else if(g->buttonf("%d ", COL_WHITE, NULL, np)&G3D_UP) return true;
                break;

            case 2:
                if(g->buttonf("%s ", COL_WHITE, NULL, attr.length()>=2 ? server::modename(attr[1], "") : "")&G3D_UP) return true;
                break;

            case 3:
                if(g->buttonf("%.25s ", COL_WHITE, NULL, map)&G3D_UP) return true;
                break;

            case 4:
                if(attr.length()>=3 && attr[2] > 0)
                {
                    int secs = clamp(attr[2], 0, 59*60+59),
                        mins = secs/60;
                    secs %= 60;
                    if(g->buttonf("%d:%02d ", COL_WHITE, NULL, mins, secs)&G3D_UP) return true;
                }
                else if(g->buttonf(" ", COL_WHITE)&G3D_UP) return true;
                break;
            case 5:
                if(g->buttonf("%s%s ", COL_WHITE, NULL, attr.length()>=5 ? mastermodecolor(attr[4], "") : "", attr.length()>=5 ? server::mastermodename(attr[4], "") : "")&G3D_UP) return true;
                break;

            case 6:
                if(g->buttonf("%s ", COL_WHITE, NULL, name)&G3D_UP) return true;
                break;

            case 7:
                if(g->buttonf("%d ", COL_WHITE, NULL, port)&G3D_UP) return true;
                break;

            case 8:
                if(g->buttonf("%.25s", COL_WHITE, NULL, sdesc)&G3D_UP) return true;
                break;
        }
        return false;
    }

    // any data written into this vector will get saved with the map data. Must take care to do own versioning, and endianess if applicable. Will not get called when loading maps from other games, so provide defaults.
    void writegamedata(vector<char> &extras) {}
    void readgamedata(vector<char> &extras) {}

    const char *savedconfig() { return "config.cfg"; }
    const char *restoreconfig() { return "restore.cfg"; }
    const char *defaultconfig() { return "data/defaults.cfg"; }
    const char *modconfig() { return "cowbraten.cfg"; }
    SVARP(autoexecprofile, "original");

    // Older clients sharing this home directory discard unknown variables
    // when rewriting config.cfg. Keep the profile choice in a separate file,
    // while accepting config.cfg as the migration source on the first run.
    static const char *autoexecprofileconfig = "autoexec-profile.cfg";

    void loadautoexecprofile()
    {
        execfile(autoexecprofileconfig, false);
    }

    void saveautoexecprofile()
    {
        stream *f = openutf8file(autoexecprofileconfig, "w");
        if(!f)
        {
            conoutf(CON_ERROR, "could not save autoexec profile selection");
            return;
        }
        f->printf("// Autoexec selection kept separately for compatibility with older clients.\n");
        f->printf("autoexecprofile %s\n", escapestring(autoexecprofile));
        delete f;
    }

    static bool validautoexecprofile(const char *name)
    {
        if(!name || !name[0]) return false;
        for(const char *c = name; *c; ++c)
        {
            if(!isalnum(static_cast<unsigned char>(*c)) &&
               *c != '_' && *c != '-')
                return false;
        }
        return true;
    }

    const char *autoexec()
    {
        if(!strcmp(autoexecprofile, "none")) return "";
        if(!strcmp(autoexecprofile, "original") ||
           !validautoexecprofile(autoexecprofile))
        {
            return "autoexec.cfg";
        }

        static string selected;
        formatstring(selected, "autoexecs/%s.cfg", autoexecprofile);
        return selected;
    }
    const char *savedservers() { return "servers.cfg"; }

    void loadconfigs()
    {
        // The menu music bridge starts the configured track when visible.
        execfile("auth.cfg", false);
    }
}
