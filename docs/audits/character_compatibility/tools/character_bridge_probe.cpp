#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "sauer_text_bridge.h"

using uchar = unsigned char;
extern const uchar cubectype[256];
extern const int cube2unichars[256];

enum
{
    CT_PRINT = 1 << 0,
    CT_SPACE = 1 << 1
};

static int iscubeprint(uchar value) { return cubectype[value] & CT_PRINT; }
static int iscubespace(uchar value) { return cubectype[value] & CT_SPACE; }

void conoutfv(int, const char *, va_list) {}

static std::string hexbytes(const std::string &value)
{
    std::ostringstream output;
    for(std::size_t i = 0; i < value.size(); ++i)
    {
        if(i) output << ' ';
        output << std::uppercase << std::hex << std::setfill('0')
               << std::setw(2) << int(static_cast<unsigned char>(value[i]));
    }
    return output.str();
}

static std::string csv(const std::string &value)
{
    std::string result = "\"";
    for(char c : value)
    {
        if(c == '"') result += "\"\"";
        else result.push_back(c);
    }
    result.push_back('"');
    return result;
}

static std::string codepoint(int value)
{
    std::ostringstream output;
    output << "U+" << std::uppercase << std::hex << std::setfill('0')
           << std::setw(value <= 0xFFFF ? 4 : 6) << value;
    return output.str();
}

static int emit_table()
{
    std::cout << "Carácter o secuencia,Valor interno,Unicode,Legacy compatible,"
                 "Entrada de nombre,Visualización,Conversión,Fuente legacy,"
                 "Fuente RmlUi,Observaciones\n";
    for(int value = 0; value < 256; ++value)
    {
        const uchar byte = static_cast<uchar>(value);
        const int unicode = cube2unichars[value];
        const char source[2] = {static_cast<char>(byte), '\0'};
        const std::string visible = value == 0 ? "<NUL>" :
            (iscubespace(byte) ? (value == 9 ? "<TAB>" :
             value == 10 ? "<LF>" : value == 11 ? "<VT>" :
             value == 12 ? "<FF>" : value == 13 ? "<CR>" : "<SPACE>") :
             cowui::sauertext::utf8(source, 1));
        const bool printable = iscubeprint(byte);
        const bool space = iscubespace(byte);
        std::ostringstream internal;
        internal << "0x" << std::uppercase << std::hex << std::setfill('0')
                 << std::setw(2) << value << " (" << std::dec << value << ")";
        const std::string compatibility = value == 0 ? "No (terminador)" :
            (printable ? "Sí" : (space ? "Condicional" : "No"));
        const std::string name = printable ? "Admitida" : "Rechazada";
        const std::string display = printable ? "Glifo " + codepoint(unicode) :
            (space ? "Espacio/control según contexto" : "No visible");
        const std::string observations = value == 0 ?
            "Terminador de cadena; no puede formar parte del contenido." :
            (value == 12 ? "Además inicia escapes de formato como byte 0x0C seguido de un código." :
             (space ? "filtertext la conserva solo con whitespace=true; nombres usan false." :
              "Byte CT_PRINT; cuenta como una unidad del límite MAXNAMELEN=15."));
        std::cout << csv(visible) << ',' << csv(internal.str()) << ','
                  << csv(codepoint(unicode)) << ',' << csv(compatibility) << ','
                  << csv(name) << ',' << csv(display) << ','
                  << csv("cube2uni/encodeutf8; uni2cube/decodeutf8") << ','
                  << csv("src/shared/stream.cpp:49-77; src/shared/tools.cpp:191-209") << ','
                  << csv("src/cowbraten/ui/sauer_text_bridge.cpp:26-100") << ','
                  << csv(observations) << '\n';
    }
    return 0;
}

static void candidate(const char *label, const char *utf8)
{
    const std::string cube = cowui::sauertext::cube(utf8);
    const std::string canonical = cowui::sauertext::utf8(cube.c_str(), cube.size());
    std::cout << "CANDIDATE|" << label << "|input=" << utf8
              << "|cube=" << hexbytes(cube)
              << "|bytes=" << std::dec << cube.size()
              << "|canonical=" << canonical << '\n';
}

int main(int argc, char **argv)
{
    if(argc == 2 && std::strcmp(argv[1], "--csv") == 0)
        return emit_table();
    int printable = 0, spaces = 0, roundtrip_failures = 0;
    for(int value = 1; value < 256; ++value)
    {
        const unsigned char byte = static_cast<unsigned char>(value);
        if(iscubeprint(byte)) ++printable;
        if(iscubespace(byte)) ++spaces;

        const char source[2] = {static_cast<char>(byte), '\0'};
        const std::string utf8 = cowui::sauertext::utf8(source, 1);
        const std::string decoded = cowui::sauertext::cube(utf8.c_str(), utf8.size());
        if(decoded.size() != 1 || static_cast<unsigned char>(decoded[0]) != byte)
        {
            ++roundtrip_failures;
            std::cout << "ROUNDTRIP_FAIL|" << value << "|utf8="
                      << hexbytes(utf8) << "|decoded=" << hexbytes(decoded) << '\n';
        }
    }

    std::cout << "SUMMARY|printable=" << printable << "|spaces=" << spaces
              << "|roundtrip_failures=" << roundtrip_failures << '\n';

    candidate("latin_regression", u8"áè");
    candidate("latin_mixed", u8"## áè");
    candidate("latin_lower_accents", u8"áéíóú");
    candidate("latin_upper_accents", u8"ÁÉÍÓÚ");
    candidate("latin_enye", u8"ñÑ");
    candidate("latin_umlaut", u8"üÜ");
    candidate("latin_cedilla", u8"çÇ");
    candidate("latin_grave", u8"àèìòù");
    candidate("latin_circumflex", u8"âêîôû");
    candidate("latin_diaeresis", u8"äëïöü");
    candidate("latin_slash", u8"øØ");
    candidate("latin_ring", u8"åÅ");
    candidate("latin_ae", u8"æÆ");
    candidate("latin_oe", u8"œŒ");
    candidate("latin_sharp_s", u8"ß");
    candidate("inverted_punctuation", u8"¿¡");
    candidate("russian_privet", u8"Привет");
    candidate("russian_player", u8"Игрок");
    candidate("russian_test", u8"Тест");
    candidate("russian_moscow", u8"Москва");
    candidate("russian_upper", u8"АБВГД");
    candidate("russian_lower", u8"абвгд");
    candidate("russian_yozhik", u8"Ёжик");
    candidate("russian_sniper", u8"Снайпер");
    candidate("russian_ascii_suffix", u8"Игрок123");
    candidate("ascii_russian", u8"TestРус");
    candidate("russian_ascii", u8"РусTest");
    candidate("mixed", u8"áРусè");
    candidate("greek", u8"Αθήνα");
    candidate("combining", u8"a\u0301");
    candidate("emoji", u8"A😀B");
    candidate("markup", "<tag>&\"");

    const std::string coloured = std::string("A\f3") + char(129) + "B\fsC\frD";
    const std::string coloured_utf8 = cowui::sauertext::utf8(
        coloured.c_str(), coloured.size());
    std::cout << "COLOR|source=" << hexbytes(coloured)
              << "|utf8=" << hexbytes(coloured_utf8) << '\n';

    return roundtrip_failures ? 1 : 0;
}
