#include "game.h"
#include "friends.h"

namespace social
{
    static_assert(sizeof(Preference::name) == MAXNAMELEN+1, "Update the friends file format when the name limit changes");
    static vector<Preference> records;
    static bool dirty = false;
    static const char *filename = "cowbraten-friends.dat";
    VARP(playerhighlight, 0, 1, 1);

    // Keep the hot path (one lookup per rendered player) allocation-free.
    static int position(const char *name)
    {
        int lo = 0, hi = records.length();
        while(lo < hi)
        {
            int mid = lo + (hi-lo)/2;
            if(strcmp(records[mid].name, name) < 0) lo = mid+1;
            else hi = mid;
        }
        return lo;
    }

    static int find(const char *name)
    {
        int i = position(name);
        return records.inrange(i) && !strcmp(records[i].name, name) ? i : -1;
    }

    static bool valid(const char *name)
    {
        char filtered[MAXNAMELEN+1];
        filtertext(filtered, name, false);
        return filtered[0] && !strcmp(filtered, name);
    }

    void load()
    {
        stream *file = openfile(filename, "rb");
        if(!file) return;
        string line;
        records.shrink(0);
        while(file->getline(line, sizeof(line)))
        {
            Preference p = {};
            if(sscanf(line, "%d %lld %15s", &p.marks, &p.seen, p.name) == 3 &&
               p.marks > 0 && p.marks <= SavedMarks && p.seen >= 0 &&
               valid(p.name) && find(p.name) < 0) records.insert(position(p.name), p);
        }
        delete file;
    }

    bool save()
    {
        if(!dirty) return true;
        stream *file = openfile(filename, "wb");
        if(!file) { conoutf(CON_ERROR, "Could not save friends"); return false; }
        bool ok = true;
        loopv(records)
        {
            const Preference &p = records[i];
            if(file->printf("%d %lld %s\n", p.marks, p.seen, p.name) <= 0) ok = false;
        }
        delete file;
        dirty = !ok;
        return ok;
    }

    int marks(const char *name)
    {
        int i = find(name);
        return i < 0 ? 0 : records[i].marks;
    }

    static int matches(const char *name)
    {
        int count = 0;
        loopv(game::players) if(!strcmp(game::players[i]->name, name)) ++count;
        return count;
    }

    bool ignored(int cn) { return game::isignored(cn); }

    int clientmarks(int cn)
    {
        fpsent *d = game::getclient(cn);
        if(!d || d == game::player1 || d->aitype != AI_NONE) return 0;
        const int value = marks(d->name);
        const int saved = value && matches(d->name) == 1 ? value : 0;
        return saved | (d->temporaryhighlight ? TemporaryHighlight : 0);
    }

    bool toggleclient(int cn, const char *name, int mark)
    {
        fpsent *d = game::getclient(cn);
        if(!d || d == game::player1 || d->aitype != AI_NONE || strcmp(name, d->name)) return false;
        if(mark == TemporaryHighlight)
        {
            if(game::demoplayback || (clientmarks(cn) & Highlight)) return false;
            d->temporaryhighlight = !d->temporaryhighlight;
            return true;
        }
        if(matches(name) != 1 || !toggle(name, mark)) return false;
        if(game::remote && !game::demoplayback) seen(name);
        return true;
    }

    bool toggle(const char *name, int mark)
    {
        if(!valid(name) || (mark != Friend && mark != Highlight)) return false;
        int i = find(name);
        if(i < 0)
        {
            Preference p = {};
            copystring(p.name, name);
            i = position(name);
            records.insert(i, p);
        }
        records[i].marks ^= mark;
        // Promoting a temporary highlight replaces it, including from the Friends screen.
        if(mark == Highlight && (records[i].marks & Highlight))
            loopv(game::players) if(!strcmp(game::players[i]->name, name))
                game::players[i]->temporaryhighlight = false;
        if(!records[i].marks) records.remove(i);
        dirty = true;
        return save();
    }

    bool rename(const char *name, const char *replacement)
    {
        int i = find(name);
        if(i < 0 || !valid(replacement) || find(replacement) >= 0) return false;
        Preference updated = records[i];
        copystring(updated.name, replacement);
        records.remove(i);
        records.insert(position(replacement), updated);
        dirty = true;
        return save();
    }

    void changedname(int cn, const char *replacement)
    {
        // Only a continuous live connection is evidence of a name change.
        // Never link players by a recycled CN, IP prefix or a demo recording.
        if(!game::remote || game::demoplayback || !(clientmarks(cn) & SavedMarks) || matches(replacement)) return;
        seen(game::getclient(cn)->name);
        rename(game::getclient(cn)->name, replacement);
    }

    void seen(const char *name)
    {
        int i = find(name);
        if(i < 0) return;
        long long now = time(NULL);
        if(now > records[i].seen) { records[i].seen = now; dirty = true; }
    }

    void tick()
    {
        static int last = -5000, flushed = 0;
        if(records.empty() || totalmillis-last < 5000) return;
        last = totalmillis;
        if(game::remote && !game::demoplayback)
            loopv(game::players)
            {
                fpsent *d = game::players[i];
                if(d->aitype == AI_NONE && (clientmarks(d->clientnum) & SavedMarks)) seen(d->name);
            }
        if(dirty && totalmillis-flushed >= 60000) { save(); flushed = totalmillis; }
    }

    bool highlights() { return playerhighlight != 0; }
    void sethighlights(bool enabled) { playerhighlight = enabled; }

    void visitsaved(void (*visitor)(const Preference &, void *), void *data)
    {
        loopv(records) visitor(records[i], data);
    }
}
