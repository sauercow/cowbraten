#include "rml_scoreboard.h"

#include "../friends.h"
#include "cube_text.h"
#include "rml_action.h"
#include "scoreboard_api.h"
#include "ui.h"
#include "sauer_input_bridge.h"
#include <algorithm>

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/ElementDocument.h>

#include <cmath>
#include <cstdio>
#include <cstring>

namespace cowui
{
    bool RmlScoreboard::Row::operator==(const Row &other) const
    {
        return group_index == other.group_index &&
            group_first == other.group_first && local == other.local &&
            spectator == other.spectator && dead == other.dead &&
            privileged == other.privileged && good_team == other.good_team &&
            evil_team == other.evil_team && group_title == other.group_title &&
            starred == other.starred && ignored == other.ignored &&
            name == other.name && role == other.role && flags == other.flags &&
            frags == other.frags && vs == other.vs && deaths == other.deaths &&
            suicides == other.suicides && kpd == other.kpd &&
            accuracy == other.accuracy && damage == other.damage &&
            damage_received == other.damage_received && ping == other.ping &&
            pj == other.pj && client_num == other.client_num;
    }

    bool RmlScoreboard::init(Rml::Context *new_context,
        RmlActionRouter &)
    {
        if(!new_context) return false;
        Rml::DataModelConstructor constructor =
            new_context->CreateDataModel("live_scoreboard");
        if(!constructor) return false;
        bool valid = true;
        if(auto row = constructor.RegisterStruct<Row>())
            valid = row.RegisterMember("group_index", &Row::group_index) &&
                row.RegisterMember("group_first", &Row::group_first) &&
                row.RegisterMember("local", &Row::local) &&
                row.RegisterMember("spectator", &Row::spectator) &&
                row.RegisterMember("dead", &Row::dead) &&
                row.RegisterMember("privileged", &Row::privileged) &&
                row.RegisterMember("good_team", &Row::good_team) &&
                row.RegisterMember("evil_team", &Row::evil_team) &&
                row.RegisterMember("group_title", &Row::group_title) &&
                row.RegisterMember("ignored", &Row::ignored) &&
                row.RegisterMember("starred", &Row::starred) &&
                row.RegisterMember("name", &Row::name) &&
                row.RegisterMember("role", &Row::role) &&
                row.RegisterMember("flags", &Row::flags) &&
                row.RegisterMember("frags", &Row::frags) &&
                row.RegisterMember("vs", &Row::vs) &&
                row.RegisterMember("deaths", &Row::deaths) &&
                row.RegisterMember("suicides", &Row::suicides) &&
                row.RegisterMember("kpd", &Row::kpd) &&
                row.RegisterMember("accuracy", &Row::accuracy) &&
                row.RegisterMember("damage", &Row::damage) &&
                row.RegisterMember("damage_received", &Row::damage_received) &&
                row.RegisterMember("ping", &Row::ping) &&
                row.RegisterMember("pj", &Row::pj) &&
                row.RegisterMember("client_num", &Row::client_num);
        else valid = false;
        if(auto item = constructor.RegisterStruct<Choice>())
            valid = valid && item.RegisterMember("index", &Choice::index) &&
                item.RegisterMember("label", &Choice::label) &&
                item.RegisterMember("icon", &Choice::icon) &&
                item.RegisterMember("danger", &Choice::danger);
        else valid = false;
        valid = valid && constructor.RegisterArray<std::vector<Choice>>() &&
            constructor.Bind("choices", &choices) &&
            constructor.Bind("pinned", &fixed) &&
            constructor.Bind("popup", &popup) &&
            constructor.Bind("selected_cn", &selected_cn) &&
            constructor.Bind("composing", &composing) &&
            constructor.Bind("target_title", &target_title) &&
            constructor.Bind("target_detail", &target_detail) &&
            constructor.RegisterArray<std::vector<Row>>() &&
            constructor.Bind("rows", &rows) &&
            constructor.Bind("left_team_rows", &left_team_rows) &&
            constructor.Bind("right_team_rows", &right_team_rows) &&
            constructor.Bind("spectator_rows", &spectator_rows) &&
            constructor.Bind("server_name", &server_name) &&
            constructor.Bind("match_line", &match_line) &&
            constructor.Bind("time_text", &time_text) &&
            constructor.Bind("left_team_title", &left_team_title) &&
            constructor.Bind("right_team_title", &right_team_title) &&
            constructor.Bind("team_mode", &team_mode) &&
            constructor.Bind("has_spectators", &has_spectators) &&
            constructor.Bind("show_flags", &show_flags) &&
            constructor.Bind("show_frags", &show_frags) &&
            constructor.Bind("show_vs", &show_vs) &&
            constructor.Bind("show_deaths", &show_deaths) &&
            constructor.Bind("show_suicides", &show_suicides) &&
            constructor.Bind("show_kpd", &show_kpd) &&
            constructor.Bind("show_accuracy", &show_accuracy) &&
            constructor.Bind("show_damage", &show_damage) &&
            constructor.Bind("show_damage_received", &show_damage_received) &&
            constructor.Bind("show_ping", &show_ping) &&
            constructor.Bind("show_pj", &show_pj) &&
            constructor.Bind("show_client_num", &show_client_num);
        if(!valid)
        {
            new_context->RemoveDataModel("live_scoreboard");
            return false;
        }
        context = new_context;
        model = constructor.GetModelHandle();
        return true;
    }

    void RmlScoreboard::shutdown(Rml::Context *old_context)
    {
        close();
        last_tab = 0;
        if(document) document->Close();
        document = nullptr;
        document_visible = requested = false;
        if(old_context && model) old_context->RemoveDataModel("live_scoreboard");
        model = Rml::DataModelHandle();
        context = nullptr;
        rows.clear();
        left_team_rows.clear();
        right_team_rows.clear();
        spectator_rows.clear();
    }

    bool RmlScoreboard::loaddocument()
    {
        if(document) return true;
        if(load_attempted || !context) return false;
        load_attempted = true;
        document = context->LoadDocument(
            "data/cowbraten/ui/default/screens/scoreboard.rml");
        if(document && !applytheme(document))
        {
            document->Close();
            document = nullptr;
        }
        if(document) applyinterfacepreferences(document);
        if(!document)
            std::fprintf(stderr, "Cowbraten UI: failed to load scoreboard overlay\n");
        return document != nullptr;
    }

    void RmlScoreboard::setvisible(bool value)
    {
        if(value == document_visible) return;
        if(value)
        {
            if(!loaddocument()) return;
            document->Show();
        }
        else if(document) document->Hide();
        document_visible = value;
    }

    void RmlScoreboard::request(bool value)
    {
        // Respawns close the hold-to-view overlay, not a manually pinned one.
        if(fixed && !value) return;
        requested = value;
        if(!value) setvisible(false);
    }

    bool RmlScoreboard::tab(unsigned now)
    {
        const bool twice = last_tab && now - last_tab <= 300;
        last_tab = twice ? 0 : now;
        if(!twice || !loaddocument()) return false;
        context->PullDocumentToFront(document);
        sauerinput::beginmenu();
        fixed = true;
        model.DirtyVariable("pinned");
        sauerscoreboard::show(true);
        return true;
    }

    void RmlScoreboard::close()
    {
        if(!fixed) return;
        fixed = false;
        model.DirtyVariable("pinned");
        dismiss();
        context->ProcessMouseLeave();
        sauerinput::endmenu();
        sauerscoreboard::show(false);
    }

    void RmlScoreboard::dismiss(bool clear_selection)
    {
        if(clear_selection)
        {
            target = {};
            selected_cn.clear();
            model.DirtyVariable("selected_cn");
        }
        last_x = last_y = -1;
        pressed = -1;
        popup = false;
        model.DirtyVariable("popup");
    }

    void RmlScoreboard::buildchoices(bool administration)
    {
        choices.clear();
        auto add = [&](const char *label, const char *icon, const char *command, bool danger = false)
        {
            choices.push_back({int(choices.size()), label,
                Rml::String("cb-ico cb-ico--sm cb-ico-") + icon, command, danger});
        };
        if(administration)
        {
            add("Back", "arrow-left", "back");
            add(target.spectator ? "Unspectate" : "Spectate", "eye",
                target.spectator ? "/spectator 0 %d" : "/spectator 1 %d");
            if(target.teams) add("Change team", "team-switch", "/setteam %d ");
            add(target.master ? "Take master" : "Give master", "crown",
                target.master ? "/setmaster 0 %d" : "/setmaster 1 %d");
            add("Kick", "user-x", "/kick %d ", true);
        }
        else
        {
            if(target.human)
            {
                if(!target.self) add("Private message", "pencil", "/#pm %d ");
                add("Stats", "activity", "/#stats %d");
                add("GeoIP", "globe", "/#geoip %d");
                add("WhoIs", "info", "/#whois %d");
            }
            if(target.can_follow) add("Follow", "eye", "/follow %d");
            if(target.human && !target.self)
            {
                const bool saved = target.marks & social::Friend;
                const bool marked = target.marks & social::Highlight;
                add(saved ? "Remove friend" : "Add friend", saved ? "user-minus" : "user-plus",
                    saved ? "/removefriend %d" : "/addfriend %d");
                add(marked ? "Unhighlight" : "Highlight", marked ? "star-off" : "star",
                    marked ? "/unhighlight %d" : "/highlight %d");
                if(!marked)
                {
                    const bool temporary = target.marks & social::TemporaryHighlight;
                    add(temporary ? "Clear temporary highlight" : "Temporary highlight", "timer",
                        temporary ? "/untemphighlight %d" : "/temphighlight %d");
                }
                add(target.ignored ? "Unignore" : "Ignore", target.ignored ? "volume-2" : "volume-x",
                    target.ignored ? "/unignore %d" : "/ignore %d");
            }
            if(target.can_manage) add("Administration", "shield", "admin");
        }
        popup = !choices.empty();
        model.DirtyVariable("choices");
        model.DirtyVariable("popup");
    }

    void RmlScoreboard::choose(int index)
    {
        if(index < 0 || index >= int(choices.size()) || !sauerscoreboard::current(target))
        {
            dismiss();
            return;
        }
        const auto &command = choices[index].command;
        if(command == "admin" || command == "back")
        {
            buildchoices(command == "admin");
            return;
        }
        sauerscoreboard::Draft draft;
        draft.target = target;
        std::snprintf(draft.prefix, sizeof(draft.prefix), command.c_str(), target.cn);
        dismiss(false);
        sauerscoreboard::prepare(draft);
    }

    // Resolve the whole row, including nested icons, names and stat cells.
    int RmlScoreboard::hit(int x, int y, bool &choice) const
    {
        auto *element = context->GetElementAtPoint({float(x), float(y)}, nullptr, document);
        for(; element && element != document; element = element->GetParentNode())
        {
            if(popup && element->HasAttribute("choice"))
            {
                choice = true;
                return element->GetAttribute<int>("choice", -1);
            }
            if(element->HasAttribute("cn"))
                return element->GetAttribute<int>("cn", -1);
        }
        return -1;
    }

    void RmlScoreboard::button(int x, int y, bool down, bool right)
    {
        // Keep the draft tied to the highlighted player until Enter or Esc.
        if(!fixed || !document_visible || sauerinput::commandlineactive()) return;
        bool choice = false;
        const int item = hit(x, y, choice);
        if(down)
        {
            pressed = item;
            pressed_right = right;
            pressed_choice = choice;
            return;
        }
        const bool clicked = pressed == item && pressed_right == right && pressed_choice == choice;
        pressed = -1;
        if(!clicked) return;
        if(choice)
        {
            if(!right) choose(item);
            return;
        }
        dismiss();
        if(item < 0 || !sauerscoreboard::targetinfo(item, target)) return;
        selected_cn = std::to_string(item);
        model.DirtyVariable("selected_cn");
        if(!right) return;

        menu_x = x;
        menu_y = y;
        target_title = plain_cube_text(target.name) + "   /   CN " + selected_cn;
        target_detail = target.spectator ? "Spectator" : "Player";
        if(target.teams && !target.spectator && *target.team)
            target_detail += "   /   " + plain_cube_text(target.team);
        if(target.master) target_detail += "   /   Master";
        if(target.ignored) target_detail += "   /   Ignored";
        model.DirtyVariable("target_title");
        model.DirtyVariable("target_detail");
        buildchoices(false);
    }

    void RmlScoreboard::positionmenu()
    {
        if(!popup || !document) return;
        auto *menu = document->GetElementById("score-actions");
        if(!menu) return;
        const auto size = context->GetDimensions();
        const int x = std::max(4, std::min(menu_x + 8, size.x - int(menu->GetOffsetWidth()) - 6));
        const int y = std::max(4, std::min(menu_y, size.y - int(menu->GetOffsetHeight()) - 6));
        if(x == last_x && y == last_y) return;
        menu->SetProperty("left", std::to_string(x) + "px");
        menu->SetProperty("top", std::to_string(y) + "px");
        last_x = x;
        last_y = y;
        document->UpdateDocument();
    }

    static Rml::String damage_text(float value)
    {
        if(std::fabs(value) >= 1000.0f)
            return Rml::CreateString("%.1fk", value / 1000.0f);
        return Rml::CreateString("%.0f", value);
    }

    void RmlScoreboard::sync()
    {
        scoreboard::State state;
        scoreboard::readstate(state);
        const Rml::String next_server_name = plain_cube_text(state.server_name);
        const Rml::String next_match_line = plain_cube_text(state.mode_name) +
            "  //  " + plain_cube_text(state.map_name);
        const Rml::String next_time_text = state.intermission ? "INTERMISSION" :
            (state.paused ? "PAUSED" :
                (state.seconds_remaining >= 0
                    ? Rml::CreateString("%d:%02d", state.seconds_remaining / 60,
                        state.seconds_remaining % 60)
                    : Rml::String("UNTIMED")));
#define SYNC_VALUE(variable, value) do { const auto &next_value = (value); \
        if(variable != next_value) { variable = next_value; \
        model.DirtyVariable(#variable); } } while(0)
        SYNC_VALUE(server_name, next_server_name);
        SYNC_VALUE(match_line, next_match_line);
        SYNC_VALUE(time_text, next_time_text);
        SYNC_VALUE(show_flags, state.show_flags);
        SYNC_VALUE(show_frags, state.show_frags);
        SYNC_VALUE(show_vs, state.show_vs);
        SYNC_VALUE(show_deaths, state.show_deaths);
        SYNC_VALUE(show_suicides, state.show_suicides);
        SYNC_VALUE(show_kpd, state.show_kpd);
        SYNC_VALUE(show_accuracy, state.show_accuracy);
        SYNC_VALUE(show_damage, state.show_damage);
        SYNC_VALUE(show_damage_received, state.show_damage_received);
        SYNC_VALUE(show_ping, state.show_ping);
        SYNC_VALUE(show_pj, state.show_pj);
        SYNC_VALUE(show_client_num, state.show_client_num);
#undef SYNC_VALUE

        std::vector<scoreboard::Player> players;
        scoreboard::readplayers(players);
        // The bridge emits ranked groups with contiguous zero-based indices.
        // Split exactly two teams, otherwise keep the full list and its headers.
        int group_count = 0, local_group = -1, default_left = 0;
        for(const scoreboard::Player &player : players)
        {
            if(player.spectator) continue;
            if(player.group_first) ++group_count;
            if(player.local) local_group = player.group_index;
            if(player.group_name == "good") default_left = player.group_index;
        }
        const bool next_team_mode = group_count == 2;
        const int left_group = local_group >= 0 ? local_group : default_left;
        std::vector<Row> next, next_left, next_right, next_spectators;
        Rml::String next_left_title, next_right_title;
        for(const scoreboard::Player &player : players)
        {
            Row row;
            row.group_index = player.group_index;
            row.group_first = player.group_first;
            row.group_title = player.spectator ? "Spectators" :
                (player.group_name == "Players" ? Rml::String("Players") :
                    Rml::CreateString("%s  //  %d", plain_cube_text(player.group_name).c_str(),
                        player.group_score));
            row.local = player.local;
            row.spectator = player.spectator;
            row.dead = player.dead;
            row.privileged = player.privilege != 0;
            row.good_team = player.group_name == "good";
            row.evil_team = player.group_name == "evil";
            row.ignored = social::ignored(player.client_num);
            row.starred = social::clientmarks(player.client_num) != 0;
            row.name = plain_cube_text(player.name);
            row.role = player.privilege >= 2 ? "ADMIN" :
                (player.privilege ? "MASTER" :
                    (player.spectator ? "SPECTATOR" : ""));
            row.flags = Rml::CreateString("%d", player.flags);
            row.frags = Rml::CreateString("%d", player.frags);
            row.vs = player.vs;
            row.deaths = Rml::CreateString("%d", player.deaths);
            row.suicides = Rml::CreateString("%d", player.suicides);
            row.kpd = Rml::CreateString("%.1f", player.kpd);
            row.accuracy = Rml::CreateString("%.0f%%", player.accuracy);
            row.damage = damage_text(player.damage);
            row.damage_received = damage_text(player.damage_received);
            row.ping = player.ping < 0 ? "LAG" : Rml::CreateString("%d", player.ping);
            row.pj = player.pj < 0 ? "LAG" : Rml::CreateString("%d", player.pj);
            row.client_num = Rml::CreateString("%d", player.client_num);
            if(player.spectator)
                next_spectators.push_back(row);
            else if(next_team_mode)
            {
                const bool left = player.group_index == left_group;
                if(player.group_first)
                {
                    if(left) next_left_title = row.group_title;
                    else next_right_title = row.group_title;
                }
                row.group_first = false;
                (left ? next_left : next_right).push_back(row);
            }
            else next.push_back(row);
        }
        if(next != rows)
        {
            rows.swap(next);
            model.DirtyVariable("rows");
        }
        if(next_left != left_team_rows)
        {
            left_team_rows = next_left;
            model.DirtyVariable("left_team_rows");
        }
        if(next_right != right_team_rows)
        {
            right_team_rows = next_right;
            model.DirtyVariable("right_team_rows");
        }
        if(next_spectators != spectator_rows)
        {
            spectator_rows.swap(next_spectators);
            model.DirtyVariable("spectator_rows");
        }
        const bool next_has_spectators = !spectator_rows.empty();
        if(has_spectators != next_has_spectators)
        {
            has_spectators = next_has_spectators;
            model.DirtyVariable("has_spectators");
        }
        if(team_mode != next_team_mode)
        {
            team_mode = next_team_mode;
            model.DirtyVariable("team_mode");
        }
        if(left_team_title != next_left_title)
        {
            left_team_title = next_left_title;
            model.DirtyVariable("left_team_title");
        }
        if(right_team_title != next_right_title)
        {
            right_team_title = next_right_title;
            model.DirtyVariable("right_team_title");
        }
    }

    void RmlScoreboard::update(bool menu_active)
    {
        if(fixed && (menu_active || !sauerinput::canclosemenu())) close();
        const bool typing = fixed && sauerinput::commandlineactive();
        if(composing != typing)
        {
            composing = typing;
            model.DirtyVariable("composing");
        }
        if(target.cn >= 0 && !sauerscoreboard::current(target)) dismiss();
        if(popup)
        {
            sauerscoreboard::Target live;
            if(!sauerscoreboard::targetinfo(target.cn, live) ||
               target.human != live.human || std::strcmp(target.team, live.team) ||
               target.can_manage != live.can_manage || target.spectator != live.spectator ||
               target.master != live.master || target.can_follow != live.can_follow ||
               target.teams != live.teams || target.marks != live.marks || target.ignored != live.ignored)
                dismiss();
        }
        const bool should_show = requested && !menu_active;
        if(should_show) sync();
        setvisible(should_show);
    }

    void RmlScoreboard::scroll(float wheel_delta)
    {
        if(!document_visible || !document || wheel_delta == 0.0f) return;
        if(popup)
        {
            if(auto *menu = document->GetElementById("score-actions"))
                menu->SetScrollTop(menu->GetScrollTop() - wheel_delta * 40.0f);
            return;
        }
        if(Rml::Element *list = document->GetElementById("scoreboard-scroll"))
            list->SetScrollTop(list->GetScrollTop() - wheel_delta * 64.0f);
    }
}
