#include "rml_friends.h"
#include "../friends.h"
#include "sauer_server_bridge.h"
#include "cube_text.h"
#include "ui.h"
#include <RmlUi/Core.h>
#include <SDL_timer.h>
#include <algorithm>
#include <ctime>
#include <map>
#include <tuple>

namespace cowui
{
    using String = Rml::String;

    bool RmlFriends::Row::operator==(const Row &r) const
    {
        return std::tie(name, server, detail, ping, last, endpoint, status, saved, marked, duplicate) ==
               std::tie(r.name, r.server, r.detail, r.ping, r.last, r.endpoint, r.status, r.saved, r.marked, r.duplicate);
    }

    bool RmlFriends::init(Rml::Context *context)
    {
        auto c = context->CreateDataModel("friends_list");
        if(!c) return false;
        auto row = c.RegisterStruct<Row>();
        if(!row || !row.RegisterMember("name", &Row::name) ||
           !row.RegisterMember("server", &Row::server) ||
           !row.RegisterMember("detail", &Row::detail) ||
           !row.RegisterMember("ping", &Row::ping) ||
           !row.RegisterMember("last", &Row::last) ||
           !row.RegisterMember("endpoint", &Row::endpoint) ||
           !row.RegisterMember("status", &Row::status) ||
           !row.RegisterMember("online", &Row::online) ||
           !row.RegisterMember("saved", &Row::saved) ||
           !row.RegisterMember("marked", &Row::marked) ||
           !row.RegisterMember("duplicate", &Row::duplicate) ||
           !c.RegisterArray<std::vector<Row>>() ||
           !c.Bind("people", &rows) || !c.Bind("search", &search) ||
           !c.Bind("editing", &editing) || !c.Bind("message", &message) ||
           !c.Bind("counts", &counts) || !c.Bind("browse", &all) ||
           !c.Bind("enabled", &enabled) || !c.Bind("empty", &empty) ||
           !c.BindEventCallback("social", &RmlFriends::action, this)) return false;
        model = c.GetModelHandle();
        return true;
    }

    void RmlFriends::shutdown(Rml::Context *context)
    {
        if(context && model) context->RemoveDataModel("friends_list");
        *this = RmlFriends();
    }

    void RmlFriends::activate()
    {
        message.clear();
        editing.clear();
        search.clear();
        all = false;
        sauerservers::initialise();
        next = 0;
        update();
        model.DirtyAllVariables();
    }

    void RmlFriends::update()
    {
        const unsigned now = SDL_GetTicks();
        if(next && int(now-next) < 0) return;
        next = now + 200;
        social::query();
        rebuild();
    }

    static String lastseen(long long value)
    {
        if(!value) return "Never seen";
        std::time_t stamp = value;
        char result[32] = {};
        auto *local = std::localtime(&stamp);
        return local && std::strftime(result, sizeof(result), "%Y-%m-%d  %H:%M", local) ? result : "Unknown";
    }

    void RmlFriends::rebuild()
    {
        struct Group
        {
            social::Preference pref = {};
            std::vector<Row> matches;
        };
        using Directory = std::map<String, Group>;
        Directory directory;
        social::visit([](const social::Preference &p, void *data) {
            (*static_cast<Directory *>(data))[p.name].pref = p;
        }, [](const social::Presence &p, void *data) {
            Row row;
            row.online = true;
            row.current = p.current;
            row.server = plain_cube_text(p.server);
            row.detail = plain_cube_text(p.map) + "  /  " + plain_cube_text(p.mode);
            row.endpoint = p.id;
            if(!row.endpoint.empty() && row.server.empty()) row.server = row.endpoint;
            row.ping = std::to_string(p.ping) + " ms";
            (*static_cast<Directory *>(data))[p.name].matches.push_back(row);
        }, &directory);

        std::vector<Row> result;
        int total = 0, online = 0;
        const String needle = Rml::StringUtilities::ToLower(search);
        for(auto &pair : directory)
        {
            const String name = plain_cube_text(pair.first);
            Group &g = pair.second;
            bool saved = g.pref.marks & social::Friend;
            if(saved) { ++total; if(!g.matches.empty()) ++online; }
            if(!all && search.empty() && !g.pref.marks) continue;
            if(!needle.empty() && Rml::StringUtilities::ToLower(name).find(needle) == String::npos) continue;
            if(g.matches.empty()) g.matches.emplace_back();
            for(auto &row : g.matches)
            {
                row.name = name;
                row.saved = saved;
                row.marked = g.pref.marks & social::Highlight;
                row.duplicate = g.matches.size() > 1;
                row.status = row.duplicate ? "Same nickname" : row.current ? "In match" : row.online ? "Online" : "Offline";
                row.last = row.online ? "Now" : lastseen(g.pref.seen);
                result.push_back(row);
            }
        }
        std::stable_sort(result.begin(), result.end(), [](const Row &a, const Row &b) {
            return std::tie(a.current, a.online, a.saved) > std::tie(b.current, b.online, b.saved);
        });
        if(rows != result)
        {
            rows.swap(result);
            model.DirtyVariable("people");
        }
        String summary = Rml::CreateString("%d online  /  %d %s", online, total, total == 1 ? "friend" : "friends");
        if(counts != summary) { counts = summary; model.DirtyVariable("counts"); }
        if(empty != rows.empty()) { empty = rows.empty(); model.DirtyVariable("empty"); }
        if(enabled != social::highlights()) { enabled = social::highlights(); model.DirtyVariable("enabled"); }
    }

    void RmlFriends::action(Rml::DataModelHandle, Rml::Event &event, const Rml::VariantList &args)
    {
        event.StopPropagation();
        if(args.empty()) return;
        const String op = args[0].Get<String>();
        const String value = args.size() > 1 ? args[1].Get<String>() : search;
        const String raw = sauertext::cube(value.c_str());
        message.clear();
        if(op == "search") search = value;
        else if(op == "saved" || op == "browse" || op == "cancel")
        {
            if(op != "cancel") all = op == "browse";
            search.clear();
            editing.clear();
        }
        else if(op == "refresh") { sauerservers::refreshfrommaster(); next = 0; }
        else if(op == "enable") social::sethighlights(!enabled);
        else if(op == "edit") { editing = value; search = value; }
        else if(op == "join" && args.size() == 3)
        {
            if(social::join(raw.c_str(), args[2].Get<String>().c_str())) { close(); return; }
            message = "Player or server no longer available.";
        }
        else if(raw.empty() || raw.size() > 15 || plain_cube_text(raw) != value)
            message = "Enter a valid Cube nickname (1-15 characters).";
        else
        {
            bool ok = false;
            if(op == "rename") ok = social::rename(sauertext::cube(editing.c_str()).c_str(), raw.c_str());
            else if(op == "add" && (social::marks(raw.c_str()) & social::Friend))
                message = "Already in your friends list.";
            else if(op == "add" || op == "friend" || op == "highlight")
                ok = social::toggle(raw.c_str(), op == "highlight" ? social::Highlight : social::Friend);
            if(ok)
            {
                for(const Row &row : rows) if(row.online && row.name == value)
                {
                    social::seen(raw.c_str());
                    break;
                }
            }
            if(!ok && message.empty()) message = "Could not save. Check the nickname and try again.";
            if(ok && (op == "add" || op == "rename")) { editing.clear(); search.clear(); all = false; }
        }
        for(const char *key : {"editing", "message", "browse", "search"}) model.DirtyVariable(key);
        rebuild();
    }
}
