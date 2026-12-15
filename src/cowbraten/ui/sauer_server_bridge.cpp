#include "game.h"
#include "serverbrowser.h"
#include "../friends.h"
#include "sauer_server_bridge.h"

extern vector<serverinfo *> servers;
extern void refreshservers();
extern void initservers();
extern void updatefrommaster();

namespace cowui
{
    namespace sauerservers
    {
        static vector<Entry> snapshot;
        static unsigned long long snapshot_revision = 0;
        static int last_snapshot_check = -1;

        static void makeid(
            char *destination,
            size_t capacity,
            const char *host,
            int port)
        {
            snprintf(
                destination,
                capacity,
                "%s:%d",
                host,
                port
            );
        }

        static void buildentry(
            const serverinfo &server_info,
            Entry &entry)
        {
            memset(&entry, 0, sizeof(entry));

            makeid(
                entry.id,
                sizeof(entry.id),
                server_info.name,
                server_info.port
            );

            copystring(entry.host, server_info.name);
            copystring(
                entry.description,
                server_info.sdesc[0]
                    ? server_info.sdesc
                    : server_info.name
            );
            copystring(entry.map, server_info.map);

            entry.port = server_info.port;
            entry.players = server_info.numplayers;
            entry.capacity = server_info.attr.inrange(3)
                ? server_info.attr[3]
                : -1;
            entry.ping = server_info.ping == serverinfo::WAITING
                ? -1
                : server_info.ping;

            const bool resolved =
                server_info.address.host != ENET_HOST_ANY;
            const bool responded =
                resolved &&
                server_info.ping != serverinfo::WAITING &&
                !server_info.attr.empty();
            const bool compatible =
                responded &&
                server_info.attr[0] == PROTOCOL_VERSION;

            entry.selectable = compatible;
            entry.compatible = compatible;
            entry.full = compatible &&
                entry.capacity >= 0 &&
                entry.players >= entry.capacity;
            entry.passworded = compatible &&
                server_info.attr.inrange(4) &&
                server_info.attr[4] == MM_PASSWORD;
            entry.waiting = !responded;
            entry.incompatible = responded && !compatible;

            if(server_info.attr.inrange(1))
            {
                copystring(
                    entry.mode,
                    server::modename(server_info.attr[1], "")
                );
            }

            if(!resolved)
            {
                copystring(entry.status, "Unknown host");
            }
            else if(!responded)
            {
                copystring(entry.status, "Waiting");
            }
            else if(!compatible)
            {
                copystring(
                    entry.status,
                    server_info.attr[0] < PROTOCOL_VERSION
                        ? "Older protocol"
                        : "Newer protocol"
                );
            }
            else if(entry.full)
            {
                copystring(entry.status, "Full");
            }
            else if(server_info.attr.inrange(4))
            {
                copystring(
                    entry.status,
                    server::mastermodename(
                        server_info.attr[4],
                        "Available"
                    )
                );
            }
            else
            {
                copystring(entry.status, "Available");
            }
        }

        static unsigned long long hashbytes(
            unsigned long long hash,
            const void *data,
            size_t size)
        {
            const uchar *bytes = static_cast<const uchar *>(data);

            loopi(size)
            {
                hash ^= bytes[i];
                hash *= 1099511628211ULL;
            }

            return hash;
        }

        static unsigned long long currentfingerprint()
        {
            unsigned long long hash = 1469598103934665603ULL;

            loopv(servers)
            {
                Entry entry;
                buildentry(*servers[i], entry);
                hash = hashbytes(hash, &entry, sizeof(entry));
            }

            const int count = servers.length();
            return hashbytes(hash, &count, sizeof(count));
        }

        static void rebuildsnapshot()
        {
            snapshot.shrink(0);

            loopv(servers)
            {
                Entry &entry = snapshot.add();
                buildentry(*servers[i], entry);
            }

            if(++snapshot_revision == 0)
                snapshot_revision = 1;
        }

        static unsigned long long synchronise(bool force)
        {
            if(!force &&
               last_snapshot_check >= 0 &&
               totalmillis >= last_snapshot_check &&
               totalmillis - last_snapshot_check < 100)
            {
                return snapshot_revision;
            }

            last_snapshot_check = totalmillis;

            const unsigned long long fingerprint =
                currentfingerprint();

            static unsigned long long previous_fingerprint = 0;

            if(force ||
               !snapshot_revision ||
               fingerprint != previous_fingerprint)
            {
                rebuildsnapshot();
                previous_fingerprint = fingerprint;
            }

            return snapshot_revision;
        }

        void initialise()
        {
            initservers();
            last_snapshot_check = -1;
            synchronise(true);
        }

        unsigned long long update()
        {
            refreshservers();
            return synchronise(false);
        }

        void visit(EntryVisitor visitor, void *user)
        {
            if(!visitor)
                return;

            loopv(snapshot)
                visitor(snapshot[i], user);
        }

        void refreshfrommaster()
        {
            updatefrommaster();
            last_snapshot_check = -1;
            synchronise(true);
        }

        bool connect(const char *id)
        {
            if(!id || !id[0])
                return false;

            loopv(servers)
            {
                serverinfo &server_info = *servers[i];
                char current_id[ID_CAPACITY];

                makeid(
                    current_id,
                    sizeof(current_id),
                    server_info.name,
                    server_info.port
                );

                if(strcmp(id, current_id))
                    continue;

                string host;
                string password;
                copystring(host, server_info.name);
                copystring(
                    password,
                    server_info.password
                        ? server_info.password
                        : ""
                );

                connectserv(
                    host,
                    server_info.port,
                    password[0] ? password : nullptr
                );
                return true;
            }

            return false;
        }
    }
}

extern ENetSocket pingsock;

namespace social
{
    enum { QueryInterval = 10000, ReplyWindow = 4000, Expiry = 16000 };

    static bool eligible(const serverinfo &si)
    {
        const ENetAddress *peer = connectedpeer();
        return si.numplayers > 0 && si.ping != serverinfo::WAITING &&
            si.attr.inrange(1) && si.attr[0] == PROTOCOL_VERSION &&
            (!peer || si.address.host != peer->host || si.port != peer->port);
    }

    void query()
    {
        // Reuse the browser's nonblocking socket, resolver and validated endpoints.
        refreshservers();
        if(pingsock == ENET_SOCKET_NULL) return;
        static int next = 0;
        if(totalmillis < next) return;
        next = totalmillis + 100;
        int budget = 3;
        loopv(servers)
        {
            serverinfo &si = *servers[i];
            if(!eligible(si) || (si.rosterrequest >= 0 && totalmillis-si.rosterrequest < QueryInterval)) continue;
            uchar request[] = { 0, 1, 0xFF }; // EXT_PLAYERSTATS, all clients
            ENetBuffer buffer;
            buffer.data = request;
            buffer.dataLength = sizeof(request);
            if(enet_socket_send(pingsock, &si.address, &buffer, 1) > 0) si.rosterrequest = totalmillis;
            if(!--budget) break;
        }
    }

    void receive(serverinfo &si, ucharbuf &p)
    {
        // The leading zero was consumed by checkpings. See fpsgame/extinfo.h.
        if(si.rosterrequest < 0 || totalmillis-si.rosterrequest > ReplyWindow ||
           !eligible(si) || getint(p) != 1 || getint(p) != -1 || getint(p) != -1 ||
           getint(p) != 105 || getint(p) != 0) return;
        int type = getint(p);
        if(type == -10)
        {
            bool present[MAXCLIENTS] = {};
            while(p.remaining())
            {
                int cn = getint(p);
                if(p.overread()) return;
                if(cn >= 0 && cn < MAXCLIENTS) present[cn] = true;
            }
            loopvrev(si.roster) if(!present[si.roster[i].cn]) si.roster.remove(i);
            return;
        }
        if(type != -11 || p.overread()) return;
        serverinfo::Player row = {};
        row.cn = getint(p);
        row.ping = getint(p);
        if(row.cn < 0 || row.cn >= MAXCLIENTS || row.ping < 0 || row.ping > 65535) return;
        char raw[MAXNAMELEN+2];
        getstring(raw, p);
        filtertext(row.name, raw, false);
        // Require the team terminator, ten stat fields and three address bytes.
        // Neither address data nor gameplay stats are used as identity.
        if(p.overread() || p.remaining() < 14 || !row.name[0] || strcmp(raw, row.name)) return;
        row.received = totalmillis;
        seen(row.name);
        loopv(si.roster) if(si.roster[i].cn == row.cn) { si.roster[i] = row; return; }
        si.roster.add(row);
    }

    void visit(void (*saved)(const Preference &, void *), void (*online)(const Presence &, void *), void *data)
    {
        visitsaved(saved, data);
        if(game::connected && !game::demoplayback)
        {
            loopv(game::players)
            {
                fpsent *d = game::players[i];
                if(d == game::player1 || !d->name[0] || d->aitype != AI_NONE) continue;
                online({d->name, game::servdesc[0] ? game::servdesc : "Current match",
                    game::getclientmap(), server::modename(game::gamemode, ""), "",
                    d->ping, d->clientnum, true}, data);
            }
        }
        loopv(servers)
        {
            const serverinfo &si = *servers[i];
            if(!eligible(si) || si.roster.empty()) continue;
            cowui::sauerservers::Entry entry;
            cowui::sauerservers::buildentry(si, entry);
            loopvj(si.roster)
            {
                const auto &player = si.roster[j];
                if(totalmillis-player.received > Expiry) continue;
                online({player.name, entry.description, entry.map, entry.mode, entry.id,
                    player.ping, player.cn, false}, data);
            }
        }
    }

    bool join(const char *name, const char *id)
    {
        loopv(servers)
        {
            const serverinfo &si = *servers[i];
            if(!eligible(si)) continue;
            cowui::sauerservers::Entry entry;
            cowui::sauerservers::buildentry(si, entry);
            if(strcmp(id, entry.id)) continue;
            loopvj(si.roster) if(!strcmp(name, si.roster[j].name) && totalmillis-si.roster[j].received <= Expiry)
                return cowui::sauerservers::connect(id);
        }
        return false;
    }
}
