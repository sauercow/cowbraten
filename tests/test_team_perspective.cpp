#include "../src/cowbraten/ui/team_perspective.h"
#include <cassert>

int main()
{
    using namespace cowui::teamperspective;
    assert(identify("good") == GOOD);
    assert(identify("evil") == EVIL);
    assert(identify(nullptr) == UNKNOWN);
    assert(identify("") == UNKNOWN);
    assert(identify("other") == UNKNOWN);
    assert(good_on_left(GOOD));
    assert(!good_on_left(EVIL));
    assert(good_on_left(UNKNOWN));
    assert(blue_on_left_in_ffa(true, 35, 29));
    assert(!blue_on_left_in_ffa(false, 35, 29));
    assert(blue_on_left_in_ffa(false, 29, 29));
    return 0;
}
