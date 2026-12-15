#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

namespace
{
    int passed = 0, failed = 0;

    void check(bool condition, const std::string &name)
    {
        if(condition) { ++passed; std::cout << "PASS  " << name << '\n'; }
        else { ++failed; std::cout << "FAIL  " << name << '\n'; }
    }

    std::string readfile(const std::string &path)
    {
        std::ifstream input(path);
        std::ostringstream contents;
        contents << input.rdbuf();
        return contents.str();
    }
}

int main()
{
    const std::string root = "../data/cowbraten/ui/default/";
    const std::string shell = readfile(root + "templates/app_shell.rml");
    const std::string style = readfile(root + "styles/app_shell.rcss");
    const std::string base = readfile(root + "styles/base.rcss");
    const std::string ui = readfile("../src/cowbraten/ui/ui.cpp");
    const std::string icons = readfile(root + "icons/icons.rcss");
    const std::string atlas_1x = readfile(root + "icons/atlas/cowbraten-icons-24.png");
    const std::string atlas_2x = readfile(root + "icons/atlas/cowbraten-icons-48.png");
    const char *screen_names[] = { "games", "friends", "servers", "demos", "profile",
        "settings", "system", "utilities", "editor" };

    check(!shell.empty() && !style.empty(), "load shared application shell");
    check(base.find("--font-size-body: 0.8125rem") != std::string::npos &&
          base.find("--font-size-display: 2rem") != std::string::npos &&
          base.find("font-size: 16dp") != std::string::npos,
        "shared typography uses a rem scale rooted in density-independent pixels");
    check(ui.find("responsiveuiscale") != std::string::npos &&
          ui.find("float(window_width) / 1920.0f") != std::string::npos &&
          ui.find("float(window_height) / 1080.0f") != std::string::npos &&
          ui.find("responsiveuiscale(window_width, window_height)") !=
              std::string::npos &&
          ui.find("float(uiscale) / 100.0f") != std::string::npos &&
          ui.find("(viewport_scale - 1.0f) * 0.25f") !=
              std::string::npos &&
          ui.find("1.125f + (viewport_scale - 1.5f) * 0.75f") !=
              std::string::npos,
        "desktop scaling keeps QHD subtle and reserves stronger growth for 4K");
    check(ui.find("applyinterfacepreferences") != std::string::npos &&
          ui.find("16.0f * float(uitextscale) / 100.0f") !=
              std::string::npos &&
          ui.find("SetClass(\"ui-text-large\", uitextscale >= 115)") !=
              std::string::npos &&
          ui.find("context->GetNumDocuments()") != std::string::npos,
        "live text scaling updates rem and exposes a large-type layout breakpoint");
    check(ui.find("packages/fonts/default.ttf") != std::string::npos &&
          ui.find("RobotoMono-Regular.ttf") == std::string::npos &&
          ui.find("\"Legacy\"") != std::string::npos,
        "Legacy selection loads the Cowbraten 1.0.1 console typeface");
    check(ui.find("CubeFallback-Regular.ttf") != std::string::npos &&
          ui.find("LoadFontFace(cube_fallback, true") != std::string::npos &&
          ui.find("&&\n           !Rml::LoadFontFace(") != std::string::npos,
        "bundled Cube fallback covers missing glyphs and standalone installs");
    check(!icons.empty() && !atlas_1x.empty() && !atlas_2x.empty(),
        "load shared icon stylesheet and both sprite atlases");
    check(shell.find("href=\"../icons/icons.rcss\"") != std::string::npos &&
          icons.find("@spritesheet cowbraten-icons-1x") != std::string::npos &&
          icons.find("@media (min-resolution: 2x)") != std::string::npos,
        "shell loads the resolution-aware icon pack");
    check(icons.find(".cb-ico-play") != std::string::npos &&
          icons.find(".cb-ico-server") != std::string::npos &&
          icons.find(".cb-ico-settings") != std::string::npos,
        "icon pack exposes core production navigation glyphs");
    check(shell.find("<template name=\"app-shell\" content=\"app-content\">") != std::string::npos &&
          shell.find("id=\"app-content\"") != std::string::npos,
        "shell exposes one reusable content slot");

    bool all_screens_use_shell = true;
    bool all_screens_declare_state = true;
    for(const char *name : screen_names)
    {
        const std::string screen = readfile(root + "screens/" + name + ".rml");
        all_screens_use_shell = all_screens_use_shell &&
            screen.find("href=\"../templates/app_shell.rml\"") != std::string::npos &&
            screen.find("template=\"app-shell\"") != std::string::npos;
        all_screens_declare_state = all_screens_declare_state &&
            screen.find(std::string("app-page-") + name) != std::string::npos;
    }
    check(all_screens_use_shell, "all navigation modules use the same shell template");
    check(all_screens_declare_state, "all navigation modules declare an active navigation state");

    check(style.find("flex: 0 0 280dp") != std::string::npos &&
          style.find("min-width: 280dp") != std::string::npos &&
          style.find("max-width: 280dp") != std::string::npos,
        "sidebar width is fixed across screens");
    check(style.find(".app-sidebar .app-nav-item:hover") != std::string::npos &&
          style.find(".app-sidebar .app-nav-item:focus-visible") != std::string::npos,
        "global navigation defines hover and keyboard focus states");
    check(style.find("@media (max-height: 760dp)") != std::string::npos &&
          style.find("height: 38dp;") != std::string::npos &&
          base.find("scrollbarvertical sliderbar") != std::string::npos &&
          base.find("scrollbarhorizontal sliderbar") != std::string::npos,
        "short navigation compacts while overflowing content exposes scrollbars");
    check(style.find(".app-page-profile .app-nav-profile") != std::string::npos &&
          style.find(".app-page-settings .app-nav-settings") != std::string::npos &&
          style.find(".app-page-editor .app-nav-editor") != std::string::npos &&
          style.find(".app-page-utilities .app-nav-utilities") != std::string::npos,
        "global navigation exposes per-screen active states");

    const std::string profile = readfile(root + "screens/profile.rml");
    check(profile.find("navigation.settings") == std::string::npos &&
          profile.find("navigation.servers") == std::string::npos &&
          profile.find("navigation.demos") == std::string::npos,
        "Profile contains no unrelated local navigation");
    check(shell.find(">Home<") == std::string::npos &&
          shell.find(">Profile / Identity<") != std::string::npos,
        "Profile replaces the redundant Home destination");

    const char *global_actions[] =
    {
        "navigation.games", "navigation.friends", "navigation.servers", "navigation.demos",
        "navigation.profile", "navigation.settings", "navigation.about",
        "navigation.utilities", "navigation.editor", "navigation.close",
        "navigation.back", "navigation.exit"
    };
    bool all_global_actions = true;
    for(const char *action : global_actions)
        all_global_actions = all_global_actions && shell.find(action) != std::string::npos;
    check(all_global_actions, "shell owns all global navigation actions");
    check(shell.find("cb-ico-user") != std::string::npos &&
          shell.find("cb-ico-server") != std::string::npos &&
          shell.find("cb-ico-film") != std::string::npos &&
          shell.find("cb-ico-settings") != std::string::npos &&
          shell.find("cb-ico-hammer") != std::string::npos &&
          shell.find("cb-ico-code") != std::string::npos &&
          shell.find("cb-ico-power") != std::string::npos,
        "global navigation uses semantic icons instead of numeric markers");

    const char *standalone_screens[] = { "main", "game_menu", "demo_player" };
    bool standalone_screens_load_icons = true;
    for(const char *name : standalone_screens)
    {
        const std::string screen = readfile(root + "screens/" + name + ".rml");
        standalone_screens_load_icons = standalone_screens_load_icons &&
            screen.find("href=\"../icons/icons.rcss\"") != std::string::npos;
    }
    check(standalone_screens_load_icons,
        "standalone production screens load the shared icon pack");

    std::cout << '\n' << passed << " passed, " << failed << " failed\n";
    return failed ? 1 : 0;
}
