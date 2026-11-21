#include "../src/cowbraten/ui/sauer_text_bridge.h"

#include <ft2build.h>
#include FT_FREETYPE_H

#include <cstdarg>
#include <cstring>
#include <iostream>
#include <string>

using uchar = unsigned char;
extern const uchar cubectype[256];
extern const int cube2unichars[256];

namespace
{
    constexpr int CT_PRINT = 1 << 0;
    constexpr int CT_SPACE = 1 << 1;
    int passed = 0, failed = 0;

    void check(bool condition, const char *name)
    {
        if(condition) { ++passed; std::cout << "PASS  " << name << '\n'; }
        else { ++failed; std::cout << "FAIL  " << name << '\n'; }
    }

    bool font_covers_cube(const char *path, int &covered)
    {
        FT_Library library = nullptr;
        FT_Face face = nullptr;
        covered = 0;
        if(FT_Init_FreeType(&library)) return false;
        if(FT_New_Face(library, path, 0, &face))
        {
            FT_Done_FreeType(library);
            return false;
        }
        for(int value = 1; value < 256; ++value)
            if((cubectype[value] & CT_PRINT) &&
               FT_Get_Char_Index(face, FT_ULong(cube2unichars[value])) != 0)
                ++covered;
        FT_Done_Face(face);
        FT_Done_FreeType(library);
        return true;
    }
}

void conoutfv(int, const char *, va_list) {}

int main()
{
    int printable = 0, spaces = 0, cyrillic = 0;
    bool roundtrip = true;
    for(int value = 1; value < 256; ++value)
    {
        if(cubectype[value] & CT_PRINT) ++printable;
        if(cubectype[value] & CT_SPACE) ++spaces;
        if(cube2unichars[value] >= 0x0400 && cube2unichars[value] <= 0x04FF) ++cyrillic;
        const char source[] = {char(value), '\0'};
        const std::string utf8 = cowui::sauertext::utf8(source, 1);
        const std::string cube = cowui::sauertext::cube(utf8.c_str(), utf8.size());
        roundtrip = roundtrip && cube.size() == 1 && uchar(cube[0]) == value;
    }
    check(printable == 249, "Cube repertoire has 249 printable bytes");
    check(spaces == 6, "Cube repertoire has six whitespace bytes");
    check(roundtrip, "all non-NUL Cube bytes round-trip through UTF-8");
    check(cyrillic == 50, "all 50 native Cyrillic output code points are exercised");

    check(cowui::sauertext::utf8(cowui::sauertext::cube(u8"áè").c_str()) == u8"áè",
        "Latin regression round-trips exactly");
    check(cowui::sauertext::utf8(cowui::sauertext::cube(u8"##áè").c_str()) == u8"##áè",
        "symbols and extended Latin round-trip together");
    check(cowui::sauertext::utf8(cowui::sauertext::cube(u8"Привет").c_str()) == u8"Пpивeт",
        "Cyrillic input follows legacy visual canonicalization");
    check(cowui::sauertext::utf8(cowui::sauertext::cube(u8"Ёжик").c_str()) == u8"Ëжик",
        "Cyrillic Yo follows legacy alias");
    check(cowui::sauertext::utf8(cowui::sauertext::cube(u8"TestРус áРусè").c_str()) == u8"TestPyc áPycè",
        "ASCII, Latin and Cyrillic mixtures follow legacy canonicalization");
    check(cowui::sauertext::cube(u8"¿¡Αθήνα").empty(),
        "unsupported punctuation and Greek are rejected");
    check(cowui::sauertext::utf8(cowui::sauertext::cube(u8"a\u0301 A😀B").c_str()) == "a AB",
        "combining marks and emoji are rejected without damaging neighbors");
    check(cowui::sauertext::cube("<>&\"'") == "<>&\"'",
        "RML metacharacters remain valid literal Cube content");

    const std::string fourteen = u8"áááááááááááááá";
    const std::string fifteen = fourteen + u8"è";
    const std::string sixteen = fifteen + u8"ñ";
    check(cowui::sauertext::cube(fourteen.c_str()).size() == 14 &&
          cowui::sauertext::cube(fifteen.c_str()).size() == 15 &&
          cowui::sauertext::cube(sixteen.c_str()).size() == 16,
        "UTF-8 to Cube conversion preserves the unit used by name limits");

    std::string colored = "A";
    for(char code = '0'; code <= '9'; ++code) colored += std::string("\f") + code + char(0x83);
    colored += "\fsB\fr";
    const std::string colored_utf8 = cowui::sauertext::utf8(colored.c_str(), colored.size());
    bool colors_survive = colored_utf8.find("\fs") != std::string::npos &&
                          colored_utf8.find("\fr") != std::string::npos;
    for(char code = '0'; code <= '9'; ++code)
        colors_survive = colors_survive && colored_utf8.find(std::string("\f") + code) != std::string::npos;
    check(colors_survive && colored_utf8.find(u8"á") != std::string::npos,
        "legacy color escapes 0-9, save and restore survive text conversion");

    int covered = 0;
    const bool loaded = font_covers_cube(
        "../data/cowbraten/ui/default/fonts/CubeFallback-Regular.ttf", covered);
    check(loaded, "bundled Cube fallback font can be inspected");
    check(covered == 249, "bundled fallback covers all 249 printable Cube glyphs");

    std::cout << passed << " passed, " << failed << " failed\n";
    return failed ? 1 : 0;
}
