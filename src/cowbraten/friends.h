#pragma once

// Engine boundary: names are exact, case-sensitive Cube bytes.
namespace social
{
    enum Mark { Friend = 1, Highlight = 2, TemporaryHighlight = 4 };
    constexpr int SavedMarks = Friend | Highlight;
    struct Preference
    {
        char name[16];
        int marks;
        long long seen;
    };
    struct Presence
    {
        const char *name, *server, *map, *mode, *id;
        int ping, cn;
        bool current;
    };
    void load();
    bool save();
    void tick();
    int marks(const char *name);
    int clientmarks(int cn);
    bool ignored(int cn);
    bool toggleclient(int cn, const char *name, int mark);
    bool toggle(const char *name, int mark);
    bool rename(const char *name, const char *replacement);
    void changedname(int cn, const char *replacement);
    void seen(const char *name);
    void visitsaved(void (*visitor)(const Preference &, void *), void *data);
    void visit(void (*saved)(const Preference &, void *), void (*online)(const Presence &, void *), void *data);
    void query();
    bool join(const char *name, const char *id);
    bool highlights();
    void sethighlights(bool enabled);
}
