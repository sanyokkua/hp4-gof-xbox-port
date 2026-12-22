/* SPDX-License-Identifier: MIT */
/* Copyright (c) 2026 sanyokkua and contributors. MIT License (see LICENSES/MIT.txt).
 * test_pad2.c -- controller 2's proof script (pad2_logic.h): what it reads, what it refuses, and when a step is on. */
#include <stdio.h>
#include "pad2_logic.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

int main(void)
{
    static P2Step s[P2_MAX];
    uint8_t p[18];

    CHECK(p2_parse("", s) == 0);
    CHECK(p2_parse("1:500:start:300,2:4000:a+sr:1000", s) == 2);
    CHECK(s[1].level == 2 && s[1].at == 4000 && s[1].hold == 1000);
    p2_pad(s, 2, 1, 499, p);  CHECK(p[0] == 0);
    p2_pad(s, 2, 1, 500, p);  CHECK(p[0] == 0x10);
    p2_pad(s, 2, 1, 799, p);  CHECK(p[0] == 0x10);
    p2_pad(s, 2, 1, 800, p);  CHECK(p[0] == 0);
    p2_pad(s, 2, 2, 600, p);  CHECK(p[0] == 0);                      /* the other level's step stays off */
    p2_pad(s, 2, 2, 4500, p); CHECK(p[2] == 0xFF && p[10] == 0xFF && p[11] == 0x7F && p[0] == 0);
    CHECK(p2_parse("1:0:sl+sd:1", s) == 1);
    p2_pad(s, 1, 1, 0, p);    CHECK(p[10] == 0x01 && p[11] == 0x80 && p[12] == 0x01 && p[13] == 0x80);
    /* two steps at once add up */
    CHECK(p2_parse("1:0:a:10,1:5:b:10", s) == 2);
    p2_pad(s, 2, 1, 6, p);    CHECK(p[2] == 0xFF && p[3] == 0xFF);
    /* an error stops the whole script */
    CHECK(p2_parse("1:0:jump:10", s) == -1);
    CHECK(p2_parse("1:0:a", s) == -1);
    CHECK(p2_parse("1:a:10", s) == -1);
    CHECK(p2_parse("1:0:a:10;1:20:b:10", s) == -1);
    CHECK(p2_parse("1:0::10", s) == -1);
    CHECK(p2_parse("1:-5:a:10", s) == -1);
    printf(fails ? "test_pad2: %d failed\n" : "test_pad2: ok\n", fails);
    return fails != 0;
}
