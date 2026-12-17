#include "engine.h"
#include "game.h"
#include "../cowbraten/match_duels.h"
#include "weaponstats.h"
#include "sauer_scoreboard_bridge.h"
#include "../friends.h"

namespace game
{
    extern int showclientnum, showpj, showping, showspectators;
    extern int hidefrags, showvs, showdeaths;
    namespace mod
    {
        extern int showsuicides, showflags, showkpd, showaccuracy;
        extern int showdamage, showdamagereceived;
    }
}

namespace cowui
{
    namespace sauerscoreboard
    {
        void show(bool visible) { game::showscores(visible); }

        bool targetinfo(int cn, Target &target)
        {
            fpsent *d = game::getclient(cn);
            if(!game::connected || !d || !d->name[0]) return false;
            target.cn = cn;
            target.self = d == game::player1;
            copystring(target.team, d->team);
            target.serial = d->clientserial;
            copystring(target.name, d->name);
            target.spectator = d->state == CS_SPECTATOR;
            target.master = d->privilege != PRIV_NONE;
            target.ignored = game::isignored(cn);
            target.can_follow = game::player1->state == CS_SPECTATOR && !target.spectator;
            target.can_manage = !target.self && !game::demoplayback && game::player1->privilege != PRIV_NONE;
            target.teams = m_check(game::gamemode, M_TEAM) != 0;
            target.human = d->aitype == AI_NONE && !game::demoplayback;
            target.marks = social::clientmarks(cn);
            return true;
        }

        bool current(const Target &target)
        {
            fpsent *d = game::getclient(target.cn);
            return game::connected && d && target.self == (d == game::player1) &&
                d->clientserial == target.serial && !strcmp(d->name, target.name);
        }

        static void setmark(int cn, int mark, bool enabled)
        {
            fpsent *d = game::getclient(cn);
            if(!d || d == game::player1 || d->aitype != AI_NONE || game::demoplayback)
                return;
            if(bool(social::clientmarks(cn) & mark) == enabled) return;
            if(!social::toggleclient(cn, d->name, mark))
                conoutf(CON_ERROR, "Cannot change preferences for an ambiguous or invalid name.");
        }

        ICOMMAND(addfriend, "i", (int *cn), setmark(*cn, social::Friend, true));
        ICOMMAND(removefriend, "i", (int *cn), setmark(*cn, social::Friend, false));
        ICOMMAND(highlight, "i", (int *cn), setmark(*cn, social::Highlight, true));
        ICOMMAND(unhighlight, "i", (int *cn), setmark(*cn, social::Highlight, false));

        ICOMMAND(temphighlight, "i", (int *cn), setmark(*cn, social::TemporaryHighlight, true));
        ICOMMAND(untemphighlight, "i", (int *cn), setmark(*cn, social::TemporaryHighlight, false));

        bool submit(const Draft &draft, const char *line)
        {
            const int cn = draft.target.cn;
            if(!current(draft.target))
            {
                conoutf(CON_ERROR, "Player changed or disconnected. Command cancelled.");
                return true;
            }

            // Only the argument is editable. Never evaluate a message or reason as CubeScript.
            const size_t len = strlen(draft.prefix);
            if(!len || strncmp(line, draft.prefix, len) ||
               (draft.prefix[len-1] != ' ' && line[len]))
            {
                conoutf(CON_ERROR, "Player command changed. Press Esc to cancel.");
                return false;
            }
            const char *arg = line + len;
            while(iscubespace(*arg)) ++arg;
            if((!strncmp(line, "/#pm ", 5) || !strncmp(line, "/setteam ", 9)) && !*arg)
            {
                conoutf(CON_ERROR, "Enter a message or team first.");
                return false;
            }
            if((!strncmp(line, "/spectator ", 11) || !strncmp(line, "/setmaster ", 11) ||
                !strncmp(line, "/kick ", 6) || !strncmp(line, "/setteam ", 9)) &&
               (game::player1->privilege == PRIV_NONE || game::demoplayback))
            {
                conoutf(CON_ERROR, "Master privileges are required.");
                return true;
            }
            if(line[1] == '#')
            {
                // N_SERVCMD takes the command without the chat prefix. Never leak PMs to N_TEXT.
                game::addmsg(N_SERVCMD, "rs", line + 2);
            }
            else if(!strncmp(line, "/kick ", 6)) game::addmsg(N_KICK, "ris", cn, arg);
            else if(!strncmp(line, "/setteam ", 9))
            {
                if(strlen(arg) > MAXTEAMLEN)
                {
                    conoutf(CON_ERROR, "Team names are limited to %d characters.", MAXTEAMLEN);
                    return false;
                }
                else game::addmsg(N_SETTEAM, "ris", cn, arg);
            }
            else execute(draft.prefix + 1);
            return true;
        }

        bool readstate(State &result)
        {
            result.server_name = game::servdesc[0] ? game::servdesc : "Local match";
            result.mode_name = server::modename(game::gamemode, "Unknown mode");
            result.map_name = game::getclientmap()[0] ? game::getclientmap() : "New map";
            result.intermission = game::intermission;
            result.paused = game::gamepaused;
            result.seconds_remaining = m_checknot(game::gamemode, M_DEMO|M_EDIT|M_LOCAL) && game::maplimit >= 0
                ? max(game::maplimit - lastmillis + 999, 0) / 1000 : -1;
            result.show_flags = m_check(game::gamemode, M_CTF) && game::mod::showflags;
            result.show_frags = !game::cmode || !game::cmode->hidefrags() ||
                !game::hidefrags;
            result.show_vs = game::showvs;
            result.show_deaths = game::showdeaths;
            result.show_suicides = game::mod::showsuicides;
            result.show_kpd = game::mod::showkpd;
            result.show_accuracy = game::mod::showaccuracy;
            result.show_damage = !m_check(game::gamemode, M_INSTA) && game::mod::showdamage;
            result.show_damage_received = !m_check(game::gamemode, M_INSTA) && game::mod::showdamagereceived;
            result.show_ping = (multiplayer(false) || game::demoplayback) && game::showping;
            result.show_pj = (multiplayer(false) || game::demoplayback) && game::showpj;
            result.show_client_num = game::showclientnum ||
                (game::player1 && game::player1->privilege >= PRIV_MASTER);
            return true;
        }

        static void visitplayer(fpsent *player, int group_index,
            bool group_first, const char *group_name, int group_score,
            bool spectator, PlayerVisitor visitor, void *data)
        {
            fpsent *network_player = player->ownernum >= 0
                ? game::getclient(player->ownernum) : player;
            if(!network_player) network_player = player;
            PlayerView row = {};
            row.group_index = group_index;
            row.group_first = group_first;
            row.group_name = group_name ? group_name : "Players";
            row.group_score = group_score;
            row.client_num = player->clientnum;
            row.name = player->name;
            row.team = player->team;
            row.local = player == game::hudplayer();
            row.spectator = spectator;
            row.dead = player->state == CS_DEAD;
            row.privilege = player->privilege;
            row.flags = player->flags;
            row.frags = player->frags;
            copystring(row.vs, game::duelscore(player->clientnum).text);
            row.deaths = player->deaths;
            row.suicides = player->suicides;
            row.ping = network_player->state == CS_LAGGED ? -1 : network_player->ping;
            row.pj = network_player == game::player1 ? 0 :
                (network_player->state == CS_LAGGED ? -1 : abs(33 - player->plag));
            row.kpd = float(player->frags) / max(1, player->deaths);
            row.accuracy = game::playeraccuracy(player);
            row.damage = game::mod::showdamage == 1
                ? game::playerdamage(player, DMG_DEALT)
                : game::playernetdamage(player);
            row.damage_received = game::playerdamage(player, DMG_RECEIVED);
            visitor(row, data);
        }

        void visitplayers(PlayerVisitor visitor, void *data)
        {
            if(!visitor) return;
            const int numgroups = game::groupplayers();
            loopi(numgroups)
            {
                game::scoregroup &group = *game::groups[i];
                const char *name = group.team ? group.team : "Players";
                loopvj(group.players)
                    visitplayer(group.players[j], i, j == 0, name,
                        group.score, false, visitor, data);
            }
            if(game::showspectators && game::spectators.length())
            {
                loopv(game::spectators)
                    visitplayer(game::spectators[i], numgroups, i == 0,
                        "Spectators", 0, true, visitor, data);
            }
        }
    }
}
