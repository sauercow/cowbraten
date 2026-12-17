#include <RmlUi/Core.h>
#include "null_renderer.h"
#include "../src/cowbraten/ui/rml_action.h"
#include "../src/cowbraten/ui/rml_scoreboard.h"
#include "../src/cowbraten/ui/scoreboard_api.h"
#include "../src/cowbraten/ui/sauer_text_bridge.h"
#include "../src/cowbraten/friends.h"
#include <cassert>
#include <cstring>
#include <filesystem>
#include <iostream>

namespace
{
    cowui::RmlScoreboard board;
    cowui::sauerscoreboard::Draft draft;
    bool cursor = false, master = false, typing = false;
    unsigned serial = 1;
    int marks = 0;
}

namespace social
{
    int clientmarks(int) { return 0; }
    int ignored_cn = -1;
    bool ignored(int cn) { return cn == ignored_cn; }
}

namespace cowui
{
    bool applytheme(Rml::ElementDocument *) { return true; }
    void applyinterfacepreferences(Rml::ElementDocument *) {}
    namespace sauertext
    {
        std::string utf8(const char *text, std::size_t length) { return {text, length}; }
    }
    namespace sauerinput
    {
        void beginmenu() { cursor = true; }
        void endmenu() { cursor = false; }
        bool commandlineactive() { return typing; }
        bool canclosemenu() { return true; }
    }
    namespace sauerscoreboard
    {
        void show(bool visible) { board.request(visible); }
        void prepare(const Draft &value) { draft = value; typing = true; }
        bool current(const Target &target) { return target.serial == serial; }
        bool targetinfo(int cn, Target &target)
        {
            target.cn = cn;
            target.marks = marks;
            target.serial = serial;
            target.self = cn == 1;
            target.human = target.teams = true;
            target.spectator = cn == 3;
            target.can_manage = master && !target.self;
            std::strcpy(target.name, "Player");
            return true;
        }
    }
    namespace scoreboard
    {
        bool readstate(State &) { return true; }
        void readplayers(std::vector<Player> &players)
        {
            for(int cn = 1; cn <= 3; ++cn)
            {
                Player player;
                player.name = "Player";
                player.group_first = true;
                player.group_index = cn - 1;
                player.group_name = cn == 1 ? "jade" : "ruby";
                player.spectator = cn == 3;
                player.client_num = cn;
                players.push_back(player);
            }
        }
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
    auto *ctx = Rml::CreateContext("scoreboard", {1280, 720});
    cowui::RmlActionRouter router;
    assert(board.init(ctx, router));
    auto update = [&] {
        board.update(false);
        ctx->Update();
        board.positionmenu();
    };
    assert(!board.tab(100));
    board.request(true);
    update();
    assert(board.visible() && !cursor);
    board.request(false);
    assert(!board.visible());
    assert(!board.tab(500));
    assert(board.tab(700));
    update();
    assert(board.pinned() && cursor && board.visible());
    board.request(false);
    update();
    assert(board.pinned() && board.visible());
    auto *doc = ctx->GetDocument(0);
    auto click = [&](Rml::Element *element, bool right = false) {
        assert(element && element->IsVisible());
        auto pos = element->GetAbsoluteOffset(Rml::BoxArea::Border);
        int x = int(pos.x + element->GetOffsetWidth()/2);
        int y = int(pos.y + element->GetOffsetHeight()/2);
        board.button(x, y, true, right);
        board.button(x, y, false, right);
        update();
    };
    auto option = [&](const char *text) -> Rml::Element * {
        Rml::ElementList rows;
        doc->QuerySelectorAll(rows, ".score-action");
        for(auto *row : rows)
            if(row->IsVisible(true) && row->QuerySelector("span")->GetInnerRML() == text) return row;
        return nullptr;
    };
    auto *own = doc->QuerySelector(".scoreboard-player.is-own-team");
    click(own);
    assert(own->IsClassSet("is-selected") && !option("Stats"));
    click(own, true);
    assert(option("Stats") && !option("Private message") && !option("Ignore"));
    board.button(1, 1, true, false);
    board.button(1, 1, false, false);
    update();
    assert(!option("Stats") && board.pinned());
    auto *row = doc->QuerySelector(".scoreboard-player.is-opponent-team");
    social::ignored_cn = 2;
    update();
    assert(row->QuerySelector(".cb-ico-volume-x") && own->QuerySelector(".cb-ico-user-round"));
    social::ignored_cn = 3;
    update();
    assert(row->QuerySelector(".cb-ico-user-round"));
    assert(doc->QuerySelector(".scoreboard-spectator .cb-ico-volume-x"));
    social::ignored_cn = -1;
    update();
    assert(!doc->QuerySelector(".scoreboard-spectator .cb-ico-volume-x"));
    click(row);
    click(row);
    assert(row->IsClassSet("is-selected") && !option("Private message"));
    click(row, true);
    assert(!option("Administration"));
    click(option("Private message"));
    assert(cursor && board.visible() && board.pinned() && !option("Private message"));
    assert(typing && !std::strcmp(draft.prefix, "/#pm 2 "));
    auto *spectator = doc->QuerySelector(".scoreboard-spectator");
    click(spectator, true);
    assert(row->IsClassSet("is-selected") && !option("Private message"));
    typing = false;
    master = true;
    update();
    click(spectator);
    assert(spectator->IsClassSet("is-selected") && !row->IsClassSet("is-selected"));
    click(spectator, true);
    assert(option("Administration"));
    ++serial;
    update();
    assert(!option("Administration") && board.pinned() && !spectator->IsClassSet("is-selected"));
    click(spectator, true);
    click(option("Administration"));
    click(option("Unspectate"));
    assert(cursor && board.pinned() && !std::strcmp(draft.prefix, "/spectator 0 3"));
    typing = false;
    update();
    click(row, true);
    click(option("Add friend"));
    assert(cursor && board.pinned() && !std::strcmp(draft.prefix, "/addfriend 2"));
    typing = false;
    update();
    click(row, true);
    click(option("Temporary highlight"));
    assert(board.pinned() && !std::strcmp(draft.prefix, "/temphighlight 2"));
    typing = false;
    marks = social::TemporaryHighlight;
    update();
    click(row, true);
    assert(option("Highlight") && option("Add friend"));
    click(option("Clear temporary highlight"));
    assert(!std::strcmp(draft.prefix, "/untemphighlight 2"));
    typing = false;
    marks = social::Highlight;
    update();
    click(row, true);
    assert(option("Unhighlight") && !option("Temporary highlight"));
    board.close();
    assert(!cursor && !board.visible());
    board.shutdown(ctx);
    Rml::Shutdown();
    std::cout << "PASS  Hold, pin, player drafts, spectator actions and client replacement\n";
}
