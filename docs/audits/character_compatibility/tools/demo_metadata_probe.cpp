#include "demo_library.h"

#include <zlib.h>

#include <array>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace fs = std::filesystem;

static void putint(std::vector<unsigned char> &output, int value)
{
    if(value < 128 && value > -127)
        output.push_back(static_cast<unsigned char>(value));
    else
    {
        output.push_back(0x80);
        output.push_back(value & 255);
        output.push_back((value >> 8) & 255);
    }
}

static void putstring(std::vector<unsigned char> &output, const std::string &value)
{
    for(unsigned char c : value) putint(output, c);
    putint(output, 0);
}

static void little32(std::vector<unsigned char> &output, int value)
{
    for(int shift = 0; shift < 32; shift += 8)
        output.push_back((value >> shift) & 255);
}

static void fixture(const fs::path &path, const std::string &name)
{
    std::vector<unsigned char> welcome;
    putint(welcome, 2); // N_WELCOME
    putint(welcome, 22); putstring(welcome, "complex"); putint(welcome, 0); putint(welcome, 0);
    putint(welcome, 33); putint(welcome, 600);
    putint(welcome, 36); putint(welcome, -1);
    putint(welcome, 37); putint(welcome, 0); putint(welcome, 0);
    for(int i = 0; i < 17; ++i) putint(welcome, 0);
    putint(welcome, -1);
    putint(welcome, 3); putint(welcome, 0); putstring(welcome, name);
    putstring(welcome, ""); putint(welcome, 0);

    std::vector<unsigned char> bytes;
    const char magic[] = "SAUERBRATEN_DEMO";
    bytes.insert(bytes.end(), magic, magic + 16);
    little32(bytes, 1); little32(bytes, 260);
    little32(bytes, 0); little32(bytes, 1); little32(bytes, int(welcome.size()));
    bytes.insert(bytes.end(), welcome.begin(), welcome.end());
    little32(bytes, 1000); little32(bytes, 0); little32(bytes, 1); bytes.push_back(0);

    gzFile file = gzopen(path.string().c_str(), "wb9");
    if(!file || gzwrite(file, bytes.data(), unsigned(bytes.size())) != int(bytes.size()))
        throw std::runtime_error("fixture write failed");
    gzclose(file);
}

static bool valid_utf8(const std::string &value)
{
    std::size_t i = 0;
    while(i < value.size())
    {
        const unsigned char c = value[i++];
        if(c < 0x80) continue;
        int remaining = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC2 ? 1 : -1;
        if(remaining < 0 || i + remaining > value.size()) return false;
        while(remaining-- > 0)
            if((static_cast<unsigned char>(value[i++]) & 0xC0) != 0x80) return false;
    }
    return true;
}

int main()
{
    const fs::path root = fs::temp_directory_path() / "cowbraten-demo-character-audit";
    fs::remove_all(root);
    fs::create_directories(root);
    const std::string cube_name("\x83\x8A", 2); // áè in Cube encoding.
    fixture(root / "character-probe.dmo", cube_name);

    cowui::demos::Library library;
    std::string error;
    if(!library.open(root.string(), &error)) throw std::runtime_error(error);
    while(!library.refresh_step(1)) {}
    if(library.entries().empty() || library.entries()[0].participants.empty())
        throw std::runtime_error("participant not indexed");

    const std::string &stored = library.entries()[0].participants[0].name;
    std::cout << "stored_size=" << stored.size()
              << " stored_hex=" << std::hex
              << int(static_cast<unsigned char>(stored[0])) << ' '
              << int(static_cast<unsigned char>(stored[1]))
              << " valid_utf8=" << std::boolalpha << valid_utf8(stored) << '\n';
    fs::remove_all(root);
    return valid_utf8(stored) ? 1 : 0;
}
