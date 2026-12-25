#!/usr/bin/env python3
import math
import unittest

from retarget_mesh2motion_walk import linear_rotation_values


class RotationImport(unittest.TestCase):
    def test_constant_step_is_exactly_constant_even_with_opposite_sign(self):
        q = (0.0, 0.0, 0.0, 1.0)
        self.assertEqual(linear_rotation_values([0, 0.8], [q, tuple(-x for x in q)],
                                                "STEP", "hand_l"), [q, q])

    def test_changing_step_and_invalid_times_are_rejected(self):
        q = (0.0, 0.0, 0.0, 1.0)
        with self.assertRaisesRegex(ValueError, "changing STEP"):
            linear_rotation_values([0, 0.8], [q, (0, math.sin(.01), 0, math.cos(.01))],
                                   "STEP", "hand_r")
        for timestamps in ([0, 0], [0.8, 0.2], [0, math.nan], [-0.1, .8]):
            with self.assertRaisesRegex(ValueError, "Invalid motion keys"):
                linear_rotation_values(timestamps, [q, q], "LINEAR", "head")

    def test_linear_values_are_not_modified(self):
        values = [(0, 0, 0, 1), (0, 1, 0, 0)]
        self.assertIs(linear_rotation_values([0, 0.8], values, "LINEAR", "head"), values)


if __name__ == "__main__":
    unittest.main()
