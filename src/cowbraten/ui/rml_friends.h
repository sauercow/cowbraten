#pragma once
#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Types.h>
#include <vector>

namespace Rml { class Context; class Event; }
namespace cowui
{
    class RmlFriends
    {
        struct Row
        {
            Rml::String name, server, detail, ping, last, endpoint, status;
            bool online = false, saved = false, marked = false, current = false, duplicate = false;
            bool operator==(const Row &r) const;
        };
        Rml::DataModelHandle model;
        std::vector<Row> rows;
        Rml::String search, editing, message, counts;
        bool all = false, enabled = true, empty = true;
        unsigned next = 0;
        void rebuild();
        void action(Rml::DataModelHandle, Rml::Event &, const Rml::VariantList &);
    public:
        bool init(Rml::Context *context);
        void shutdown(Rml::Context *context);
        void activate();
        void update();
    };
}
