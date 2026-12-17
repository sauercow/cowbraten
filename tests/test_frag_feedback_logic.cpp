#include "../src/cowbraten/ui/frag_feedback_logic.h"
#include "../src/cowbraten/ui/frag_feedback_snapshot.h"
#include <cassert>

int main()
{
    using namespace cowui;
    using namespace cowui::fragfeedback;

    // Original stack direction follows the nearest edge unless overridden.
    assert(stackdirection(0, 0.25f) == -1);
    assert(stackdirection(0, 0.75f) == 1);
    assert(stackdirection(-1, 0.75f) == -1);
    assert(stackdirection(1, 0.25f) == 1);

    assert(!frame(1000, 1000, 2000, true, false).visible);
    assert(frame(1000, 1000, 2000, true, true).opacity == 1.0f);
    assert(frame(3000, 1000, 2000, true, true).opacity == 1.0f);
    assert(frame(3128, 1000, 2000, true, true).opacity < 0.5f);
    assert(!frame(3256, 1000, 2000, true, true).visible);
    assert(!frame(3001, 1000, 2000, false, true).visible);
    assert(!frame(0, -1, 2000, true, true).visible);

    FragFeedbackSnapshot snapshot;
    assert(MaxFragFeedbackRows == 10);
    assert(snapshot.x == 0.5f && snapshot.y == 0.25f);
    assert(snapshot.rows[0].combo == 0);
    snapshot.rows[0].combo = 3;
    assert(snapshot.rows[0].combo == 3);
}
