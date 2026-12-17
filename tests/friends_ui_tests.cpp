#include <RmlUi/Core.h>
#include "null_renderer.h"
#include "../src/cowbraten/ui/rml_action.h"
#include "../src/cowbraten/ui/rml_system.h"
#include "../src/cowbraten/ui/rml_friends.h"
#include "../src/cowbraten/ui/sauer_server_bridge.h"
#include "../src/cowbraten/ui/sauer_text_bridge.h"
#include "../src/cowbraten/friends.h"
#include <cassert>
#include <cstring>
#include <filesystem>
#include <iostream>

// Exercise the production document, bindings and click handlers offline.
namespace
{
    bool joined = false, enabled = true, master = false;
    std::string moderation_action;
    social::Preference player = {"Touche'", social::Friend, 0};
}

namespace cowui
{
    void close() {}
    namespace sauertext
    {
        std::string utf8(const char *s, std::size_t n) { return std::string(s, n); }
        std::string cube(const char *s) { return s; }
    }
    namespace admin
    {
        bool readstate(State &state)
        {
            state.connected = state.team_mode = true;
            state.local_master = master;
            return true;
        }
        const char *clientversion() { return "test"; }
        void readclients(std::vector<Client> &clients) { clients.push_back({7, player.name, "good", "test"}); }
        bool setlocalmaster(bool) { return false; }
        bool setmastermode(int) { return false; }
        bool kick(int cn) { assert(cn == 7); moderation_action = "kick"; return true; }
        bool togglespectator(int cn) { assert(cn == 7); moderation_action = "togglespectator"; return true; }
        bool switchteam(int cn) { assert(cn == 7); moderation_action = "switchteam"; return true; }
        bool togglemaster(int cn) { assert(cn == 7); moderation_action = "togglemaster"; return true; }
    }
    namespace sauerservers
    {
        void initialise() {}
        void refreshfrommaster() {}
        unsigned long long update() { return 0; }
    }
}

namespace social
{
    void seen(const char *) {}
    void query() {}
    bool highlights() { return enabled; }
    void sethighlights(bool on) { enabled = on; }
    int marks(const char *name) { return !strcmp(name, player.name) ? player.marks : 0; }
    bool toggle(const char *name, int flag)
    {
        if(strcmp(name, player.name)) return false;
        player.marks ^= flag;
        return true;
    }
    bool ignored(int cn) { return cn == 7; }
    int clientmarks(int cn) { return cn == 7 ? player.marks : 0; }
    bool toggleclient(int cn, const char *name, int flag) { return cn == 7 && toggle(name, flag); }
    bool rename(const char *name, const char *replacement)
    {
        if(strcmp(name, player.name) || strlen(replacement) >= sizeof(player.name)) return false;
        strcpy(player.name, replacement);
        return true;
    }
    bool join(const char *name, const char *id)
    {
        return joined = !strcmp(name, player.name) && !strcmp(id, "test:1234");
    }
    void visit(void (*saved)(const Preference &, void *), void (*online)(const Presence &, void *), void *data)
    {
        saved(player, data);
        online({player.name, "Test", "complex", "ctf", "test:1234", 41, 7, false}, data);
        online({"Another", "Here", "face", "ctf", "", 0, 1, true}, data);
    }
}

int main()
{
    std::filesystem::current_path("..");
    NullRenderer renderer;
    Rml::SetRenderInterface(&renderer);
    assert(Rml::Initialise());
    assert(Rml::LoadFontFace("data/cowbraten/ui/default/fonts/LatoLatin-Regular.ttf",
        "Lato", Rml::Style::FontStyle::Normal, Rml::Style::FontWeight::Normal));
    auto *context = Rml::CreateContext("friends", {1280, 720});
    cowui::RmlFriends friends;
    assert(friends.init(context));
    friends.activate();
    auto *doc = context->LoadDocument("data/cowbraten/ui/default/screens/friends.rml");
    assert(doc);
    doc->Show();
    context->Update();
    auto click = [&](const char *selector) {
        auto *button = doc->QuerySelector(selector);
        assert(button && button->IsVisible());
        button->Click();
        context->Update();
    };
    assert(doc->QuerySelector(".friend-name strong")->GetInnerRML() == "Touche'");
    click(".friends-scroll .friend-actions button:nth-child(2)");
    assert(player.marks == (social::Friend | social::Highlight));
    click(".friends-scroll .friend-actions button:first-child");
    assert(player.marks == social::Highlight);
    click(".friend-join");
    assert(joined);
    click(".friends-top button");
    assert(!enabled && player.marks == social::Highlight);
    click(".friends-tabs button:nth-child(2)");
    assert(doc->QuerySelector(".friend-name strong")->GetInnerRML() == "Another");
    auto search = [&](const char *name) {
        doc->QuerySelector(".friends-search input")->DispatchEvent("change", {{"value", Rml::Variant(Rml::String(name))}});
        context->Update();
    };
    search("touch");
    assert(doc->QuerySelector(".friend-name strong")->GetInnerRML() == "Touche'");
    click(".friend-edit");
    search("NewNick");
    click(".friend-rename");
    assert(!strcmp(player.name, "NewNick") && player.marks == social::Highlight);
    search("NewNick");
    click(".friends-search .button-primary");
    assert(player.marks == (social::Highlight | social::Friend));
    search("NewNick");
    click(".friends-search .button-primary");
    assert(player.marks == (social::Highlight | social::Friend));
    click(".friends-scroll .friend-actions button:first-child");
    assert(player.marks == social::Highlight);
    std::cout << "PASS  Rename preserves selection and adding a friend twice does not remove it\n";
    doc->Close();
    context->Update();
    friends.shutdown(context);
    cowui::RmlActionRouter router;
    cowui::RmlSystem system;
    assert(system.init(context, router));
    system.activate(0);
    doc = context->LoadDocument("data/cowbraten/ui/default/screens/system.rml");
    assert(doc);
    doc->Show();
    context->Update();
    auto *client = doc->QuerySelector(".admin-client");
    assert(client && client->QuerySelector(".admin-client-name .cb-ico-volume-x")->IsVisible(true));
    client->DispatchEvent("mousedown", {{"button", Rml::Variant(1)}});
    context->Update();
    click(".admin-client-actions .admin-client-actions button:first-child");
    assert(player.marks == (social::Friend | social::Highlight));
    click(".admin-client-actions .admin-client-actions button:nth-child(2)");
    assert(player.marks == social::Friend);
    click(".admin-client-actions .admin-client-actions button:nth-child(3)");
    assert(player.marks == (social::Friend | social::TemporaryHighlight));
    click(".admin-client-actions .admin-client-actions button:nth-child(3)");
    assert(player.marks == social::Friend);
    click(".admin-more");
    master = true;
    system.activate(0);
    context->Update();
    click(".admin-spectate");
    assert(moderation_action == "togglespectator");
    click(".admin-team");
    assert(moderation_action == "switchteam");
    click(".admin-privilege");
    assert(moderation_action == "togglemaster");
    click(".admin-danger");
    assert(moderation_action == "kick");
    assert(doc->QuerySelector(".admin-status")->GetInnerRML() == "Kick request sent.");
    std::cout << "PASS  Moderation buttons target the selected player and display feedback\n";
    doc->Close();
    context->Update();
    system.shutdown(context);
    std::cout << "PASS  Player context menu changes friendship and highlight without master privileges\n";
    Rml::Shutdown();
    std::cout << "PASS  Friends search, independent marks, master toggle and join route\n";
}
