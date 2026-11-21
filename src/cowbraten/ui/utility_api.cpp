#include "utility_api.h"
#include "sauer_utility_bridge.h"
#include "sauer_text_bridge.h"

namespace cowui
{
    namespace utility
    {
        static void copytext(const char *text, void *data)
        {
            *static_cast<std::string *>(data) = text ? text : "";
        }

        static void copycubetext(const char *text, void *data)
        {
            *static_cast<std::string *>(data) = sauertext::utf8(text);
        }

        bool loadtext(const char *filename, std::string &text)
        {
            text.clear();
            return sauerutility::loadtext(filename, copycubetext, &text);
        }
        bool savetext(const char *filename, const char *text)
        {
            const std::string legacy = sauertext::cube(text);
            return sauerutility::savetext(filename, legacy.c_str());
        }
        bool executecommands(const char *text)
        {
            const std::string legacy = sauertext::cube(text);
            return sauerutility::executecommands(legacy.c_str());
        }
        bool readclipboard(std::string &text)
        {
            text.clear();
            return sauerutility::readclipboard(copytext, &text);
        }
        bool writeclipboard(const char *text)
        {
            return sauerutility::writeclipboard(text);
        }
    }
}
