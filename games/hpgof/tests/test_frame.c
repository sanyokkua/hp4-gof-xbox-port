/* SPDX-License-Identifier: MIT */
/* The menus' gold frame in a wide picture: which tiles are its sides, and where they go. Boxes from a run's menus. */
#undef NDEBUG
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include "../frame_logic.h"

static void is(float x0, float x1, float y0, float y1, FramePart want, int side)
{
    int s = 0;
    FramePart got = frame_part(x0, x1, y0, y1, &s);
    if (got != want || (want != FRAME_NONE && s != side)) {
        printf("x %.1f..%.1f y %.1f..%.1f: part %d side %d, expected %d %d\n", x0, x1, y0, y1, got, s, want, side);
        assert(0);
    }
}

int main(void)
{
    is(-18.3f, 35.0f, 13.9f, 67.3f, FRAME_MOVE, -1);      /* corner, three tiles a side */
    is(-18.3f, 35.0f, 67.3f, 120.6f, FRAME_MOVE, -1);
    is(35.0f, 141.7f, 13.9f, 120.6f, FRAME_MOVE, -1);
    is(604.2f, 657.5f, 67.3f, 120.6f, FRAME_MOVE, 1);
    is(497.5f, 604.2f, 13.9f, 120.6f, FRAME_MOVE, 1);
    is(-18.3f, 35.0f, -61.0f, -7.6f, FRAME_MOVE, -1);     /* sliding in */
    is(-0.6f, 53.9f, 0.0f, 53.3f, FRAME_BEAM, 0);      /* the beam; sliding, a little narrower */
    is(586.1f, 640.6f, 0.0f, 53.3f, FRAME_BEAM, 0);
    is(0.0f, 53.3f, -77.0f, -23.6f, FRAME_BEAM, 0);
    is(586.7f, 640.0f, -77.0f, -23.6f, FRAME_BEAM, 0);
    is(0.0f, 106.7f, 371.2f, 477.8f, FRAME_MOVE, -1);     /* ornaments and rods */
    is(532.9f, 639.6f, 458.0f, 564.6f, FRAME_MOVE, 1);
    is(52.7f, 79.3f, 419.3f, 432.7f, FRAME_ROD, -1);
    is(561.0f, 587.7f, 419.3f, 432.7f, FRAME_ROD, 1);
    is(40.2f, 94.8f, 0.0f, 53.3f, FRAME_BEAM, 0);
    is(292.7f, 347.3f, 0.0f, 53.3f, FRAME_BEAM, 0);
    is(107.8f, 161.2f, 12.2f, 38.8f, FRAME_NONE, 0);     /* the band, the text bar */
    is(69.2f, 122.5f, 399.9f, 453.2f, FRAME_NONE, 0);
    is(517.5f, 570.8f, 399.9f, 453.2f, FRAME_NONE, 0);
    is(76.2f, 563.7f, 413.7f, 439.4f, FRAME_NONE, 0);
    is(509.6f, 616.2f, 52.0f, 158.6f, FRAME_NONE, 0);     /* the card screen's plates, icons, slots; a full-screen fill */
    is(535.8f, 589.1f, 77.0f, 130.3f, FRAME_NONE, 0);
    is(59.8f, 86.5f, 286.0f, 312.7f, FRAME_NONE, 0);
    is(43.7f, 221.7f, 92.0f, 402.4f, FRAME_NONE, 0);
    is(0.0f, 640.0f, 0.0f, 480.0f, FRAME_NONE, 0);

    assert(frame_x(100.0f, -1, 1.0f) == 100.0f && frame_x(100.0f, 0, 1.0f) == 100.0f && frame_x(100.0f, 1, 1.0f) == 100.0f);
    assert(fabsf(frame_x(0.0f, -1, 4.0f / 3)) < 1e-4f && fabsf(frame_x(640.0f, 1, 4.0f / 3) - 640.0f) < 1e-4f);
    assert(fabsf(frame_x(0.0f, 0, 4.0f / 3) - 80.0f) < 1e-3f);
    /* a rod's ends stay under the ornament (its edge is at 62.6) and the bar (from 69.9) */
    assert(52.7f + FRAME_ROD_INSET < 62.0f && 79.3f - FRAME_ROD_INSET > 70.5f);
    {   /* a card turned by 6 degrees: only the screen x moves */
        float c = cosf(0.105f), n = sinf(0.105f), m[16] = { c, n, 0, 0, -n, c, 0, 0, 0, 0, 1, 0, 40, -12, 0, 1 };
        float x = 120, y = 160, xs = x * m[0] + y * m[4] + m[12], ys = x * m[1] + y * m[5] + m[13];
        frame_middle_local(m, 4.0f / 3, &x, &y);
        assert(fabsf(x * m[0] + y * m[4] + m[12] - frame_x(xs, 0, 4.0f / 3)) < 1e-3f);
        assert(fabsf(x * m[1] + y * m[5] + m[13] - ys) < 1e-3f);
    }
    {   /* a bean picked up at x = 320 flies to a counter at the left and at the right: no jump on the way */
        static const float counter[2] = { 90, 560 };
        float w = 4.0f / 3;
        for (int k = 0; k < 2; k++) {
            float last = bean_x(320, counter[k], 0, w);
            assert(fabsf(last - 320) < 1e-3f);
            for (int i = 1; i <= 100; i++) {
                float x = bean_x(320 + (counter[k] - 320) * i / 100, counter[k], i / 100.0f, w);
                assert(fabsf(x - last) < 8 && (x < last) == (k == 0));
                last = x;
            }
            assert(fabsf(last - frame_x(counter[k], k ? 1 : -1, w)) < 1e-3f);
        }
        assert(fabsf(bean_x(100, 90, 0, w) - frame_x(100, 0, w)) < 1e-3f);   /* starts on a character at the side */
        assert(bean_x(100, 90, 0.5f, 1) == 100 && bean_x(50, 90, 7, w) == frame_x(50, -1, w));
    }
    puts("frame: ok");
    return 0;
}
