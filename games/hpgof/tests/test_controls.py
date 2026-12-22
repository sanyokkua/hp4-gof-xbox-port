# SPDX-License-Identifier: MIT
# Copyright (c) 2026 sanyokkua and contributors
"""Tests of the Controls table in games/hpgof/options.cpp: every button says what it does, and no key is on two buttons.

Run: /usr/bin/python3 -IB -m unittest discover -s games/hpgof/tests -p 'test_*.py'
"""
import os
import re
import unittest

OPTIONS = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "options.cpp")
STICKS = ("XB_LSTICK_X", "XB_LSTICK_Y", "XB_RSTICK_X", "XB_RSTICK_Y")
BUTTONS = {"XB_A", "XB_B", "XB_X", "XB_Y", "XB_WHITE", "XB_BLACK", "XB_L", "XB_R", "XB_START", "XB_BACK",
           "XB_UP", "XB_DOWN", "XB_LEFT", "XB_RIGHT"}
COLUMN = 22  # letters that fit the action column on a full-screen MacBook panel (measured for Futurama)


def controls():
    with open(OPTIONS) as f:
        table = re.search(r"g_controls\[\] = \{\n(.*?)\n\};", f.read(), re.S).group(1)
    rows = re.findall(r'^  \{(XB_\w+), "([^"]*)", "([^"]*)", (?:nullptr|"([^"]*)")\},', table, re.M)
    assert len(rows) == table.count("{XB_"), "a row the test cannot read"
    return rows


class Controls(unittest.TestCase):
    def test_every_button_is_listed_once(self):
        names = [r[0] for r in controls()]
        self.assertEqual(len(names), len(set(names)))
        self.assertEqual(BUTTONS - set(names), set())

    def test_every_action_is_real_text_that_fits(self):
        for name, action, _, _ in controls():
            self.assertTrue(action, name)
            self.assertNotIn("checked", action.lower(), name)
            self.assertLessEqual(len(action), COLUMN, name)

    def test_no_key_is_on_two_buttons(self):
        """Enter on A and Start cast a jinx and opened the pause menu at once. The arrows serve D-pad and stick alike."""
        owner = {}
        for name, _, keys, _ in controls():
            if name in STICKS:
                continue
            for key in keys.split("|"):
                self.assertNotIn(key, owner, "%s is on %s and %s" % (key, owner.get(key), name))
                owner[key] = name
        self.assertEqual(owner["Return"], "XB_A")
        self.assertEqual(owner["P"], "XB_START")

    def test_the_keyboard_help_names_the_key_for_the_title_screen(self):
        """The title screen takes Start only, and Enter no longer sends it."""
        with open(OPTIONS) as f:
            text = re.search(r'ROW_KEYBOARD\("([^"]*)"\)', f.read()).group(1)
        self.assertRegex(text, r"\bP is Start\b.*title screen")


if __name__ == "__main__":
    unittest.main()
