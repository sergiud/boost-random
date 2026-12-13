# Copyright Sergiu Deitsch 2026
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# http://www.boost.org/LICENSE_1_0.txt)

"""Tests of renormalize.py, run with ``python3 -m unittest test_renormalize``."""

import io
import tempfile
import unittest
from pathlib import Path

import renormalize

RANDOM_SPEED_OUTPUT = """\
taus88: 1.3154 nsec/loop = 2.4598 CPU cycles
mt19937: 2 nsec/loop = 3.59545 CPU cycles
fixed-range well512a: 1.5 nsec/loop = 2.8 CPU cycles
hellekalek1995 (inversive): 48.2762 nsec/loop = 90.2765 CPU cycles
counting: 0.1309 nsec/loop = 0.244783 CPU cycles
maxeqdist_well19937a: 3 nsec/loop = 5.6 CPU cycles
well19937c: 2.4 nsec/loop = 4.5 CPU cycles
counting uniform_int: 2.6376 nsec/loop = 4.93231 CPU cycles
well800a: 99 nsec/loop = 1 CPU cycles
"""

PERFORMANCE_DATA = """\
[template taus88_speed[] 100%]
[template mt19937_speed[] 93%]
[template hellekalek1995__inversive__speed[] 2%]
[template well512a_speed[] 59%]
"""


class ParseTimingsTest(unittest.TestCase):
    def test_reads_generators_until_distributions(self) -> None:
        timings = renormalize.parse_timings(io.StringIO(RANDOM_SPEED_OUTPUT))

        self.assertEqual(
            timings,
            {
                "taus88": 1.3154,
                "mt19937": 2.0,
                "well512a": 1.5,
                "hellekalek1995 (inversive)": 48.2762,
                "maxeqdist_well19937a": 3.0,
                "well19937c": 2.4,
            },
        )


class ReadSpeedsTest(unittest.TestCase):
    def test_reads_percentages_by_template_name(self) -> None:
        speeds = renormalize.read_speeds(PERFORMANCE_DATA)

        self.assertEqual(
            speeds,
            {
                "taus88": 100,
                "mt19937": 93,
                "hellekalek1995__inversive_": 2,
                "well512a": 59,
            },
        )


class TemplateNameTest(unittest.TestCase):
    def test_replaces_non_word_characters(self) -> None:
        self.assertEqual(
            renormalize.template_name("hellekalek1995 (inversive)"),
            "hellekalek1995__inversive_",
        )


class RenormalizeTest(unittest.TestCase):
    def test_scales_inverse_time_to_documented_reference_speed(self) -> None:
        timings = {"mt19937": 2.0, "well512a": 1.5, "well19937c": 2.4}

        speeds = renormalize.renormalize(timings, "mt19937", 93)

        # 93 * 2 / 1.5 = 124 and 93 * 2 / 2.4 = 77.5, truncated as
        # generate_table truncates.
        self.assertEqual(speeds, {"mt19937": 93, "well512a": 124, "well19937c": 77})

    def test_rejects_missing_reference(self) -> None:
        with self.assertRaisesRegex(KeyError, "mt19937"):
            renormalize.renormalize({"well512a": 1.5}, "mt19937", 93)


class UpdateSpeedsTest(unittest.TestCase):
    def test_replaces_existing_and_appends_new_entries(self) -> None:
        updated = renormalize.update_speeds(
            PERFORMANCE_DATA, {"well512a": 124, "well19937c": 77}
        )

        self.assertEqual(
            updated,
            PERFORMANCE_DATA.replace("well512a_speed[] 59%", "well512a_speed[] 124%")
            + "[template well19937c_speed[] 77%]\n",
        )


class MainTest(unittest.TestCase):
    def test_updates_selected_generators_against_reference(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            data = Path(directory) / "performance_data.qbk"
            data.write_text(PERFORMANCE_DATA)

            status = renormalize.main(
                ["--data", str(data), "--select", "^(maxeqdist_)?well(512|19937)"],
                io.StringIO(RANDOM_SPEED_OUTPUT),
            )

            self.assertEqual(status, 0)
            # 93 * 2 / 3 = 62 and the other two as in RenormalizeTest.
            self.assertEqual(
                data.read_text(),
                PERFORMANCE_DATA.replace("well512a_speed[] 59%", "well512a_speed[] 124%")
                + "[template maxeqdist_well19937a_speed[] 62%]\n"
                + "[template well19937c_speed[] 77%]\n",
            )


if __name__ == "__main__":
    unittest.main()
