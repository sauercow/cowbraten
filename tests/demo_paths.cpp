// Keep the engine headers separate from the standard library test harness.
#include "cube.h"

bool write_demo_fixture(const char *profile, const char *directory, const char *expected)
{
    if(!sethomedir(profile)) return false;
    string resolved;
    resolveprofilepath(resolved, directory);
    if(strcmp(resolved, expected)) return false;

    defformatstring(filename, "%s/recording.dmo", directory);
    stream *output = openconfiguredoutput(filename, "w+b");
    if(!output) return false;
    output->write("test", 4);
    delete output;

    stream *input = openrawfile(filename, "rb");
    if(!input) return false;
    char data[4];
    bool ok = input->read(data, sizeof(data)) == sizeof(data) && !memcmp(data, "test", 4);
    delete input;
    return ok;
}
