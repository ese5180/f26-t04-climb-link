import csv
import tempfile
import unittest
from pathlib import Path
from logic_hil import analyze, read_edges, decode_combined, save_report


class TimingTests(unittest.TestCase):
    def test_coded_suffixes_identify_all_commands(self):
        pulses = []
        for index, width in enumerate((10, 20, 30, 40, 50)):
            pulses += [{"start_s": index + .1, "width_ms": 200},
                       {"start_s": index + .32, "width_ms": width + .03}]
        decoded = decode_combined(pulses, 5., "coded")
        self.assertEqual([p["command"] for p in decoded],
                         [None, "TAKE", "SLACK", "LOWER", "SAFE"])
        self.assertEqual(decoded[0]["kind"], "wake_recognized")
        self.assertTrue(all(p["outcome"] == "recognized" for p in decoded))
        self.assertTrue(all(p["width_ms"] == 200 for p in decoded))

    def test_coded_rejects_unknown_width_and_waits_for_longest_suffix(self):
        for width in (5, 15, 25, 35, 45, 55):
            pulses = [{"start_s": .1, "width_ms": 200},
                      {"start_s": .32, "width_ms": width}]
            decoded = decode_combined(pulses, 1., "coded")
            self.assertTrue(all(p["kind"] == "attempt_unknown" for p in decoded))
        decoded = decode_combined([{"start_s": .1, "width_ms": 200}], .37, "coded")
        self.assertEqual(decoded[0]["outcome"], "capture_ended_before_suffix_check")
        decoded = decode_combined([{"start_s": .1, "width_ms": 200}], .4, "coded")
        self.assertEqual(decoded[0]["outcome"], "no_success_suffix")

    def test_coded_gap_and_legacy_layout_selection(self):
        for gap_ms in (10, 30):
            decoded = decode_combined([{"start_s": .1, "width_ms": 200},
                                       {"start_s": .3 + gap_ms / 1000, "width_ms": 10}],
                                      1., "coded")
            self.assertTrue(all(p["kind"] == "attempt_unknown" for p in decoded))
        pulses = [{"start_s": .1, "width_ms": 200}, {"start_s": .32, "width_ms": 20}]
        self.assertEqual(decode_combined(pulses, 1.)[0]["kind"], "wake_recognized")
        self.assertEqual(decode_combined(pulses, 1., "coded")[0]["command"], "TAKE")

    def test_coded_report_counts_and_markdown(self):
        rows = [(0, 0, 0)]
        for index, width in enumerate((10, 20, 30, 40, 50)):
            rows += [(index + .1, 0, 1), (index + .3, 0, 0),
                     (index + .32, 0, 1), (index + .32 + width / 1000, 0, 0)]
        rows.append((5., 0, 0))
        self.write(rows)
        report = analyze(self.path, marker_layout="coded")
        self.assertEqual(report["wake_candidates"], 1)
        self.assertEqual(report["command_candidates"], 4)
        self.assertEqual(report["recognized_commands"],
                         {"TAKE": 1, "SLACK": 1, "LOWER": 1, "SAFE": 1})
        self.assertEqual(report["command_process_ms"]["count"], 4)
        save_report(report, self.temp.name)
        markdown = (Path(self.temp.name) / "report.md").read_text(encoding="utf-8")
        self.assertIn("| SAFE | 1 |", markdown)
        self.assertIn("| LOWER |", markdown)

    def test_combined_success_suffixes_and_failure(self):
        pulses=[{"start_s":.1,"width_ms":900}, {"start_s":1.02,"width_ms":20},
                {"start_s":2.,"width_ms":600}, {"start_s":2.62,"width_ms":40},
                {"start_s":3.,"width_ms":300}]
        decoded=decode_combined(pulses,4.)
        self.assertEqual([p["kind"] for p in decoded],
                         ["wake_recognized","command_recognized","attempt_unknown"])
        self.assertEqual(decoded[2]["outcome"],"no_success_suffix")
        self.assertEqual(decoded[0]["width_ms"],900) # Excludes gap and suffix.

    def test_combined_rejects_wrong_gap_and_incomplete_tail(self):
        decoded=decode_combined([{"start_s":0.,"width_ms":500},
                                 {"start_s":.6,"width_ms":20}],1.)
        self.assertTrue(all(p["kind"]=="attempt_unknown" for p in decoded))
        decoded=decode_combined([{"start_s":0.,"width_ms":500}],.53)
        self.assertEqual(decoded[0]["outcome"],"capture_ended_before_suffix_check")

    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.path = Path(self.temp.name) / "digital.csv"

    def write(self, rows):
        with self.path.open("w", newline="", encoding="utf-8") as target:
            writer = csv.writer(target)
            writer.writerow(["Time [s]", "Channel 0", "Channel 1"])
            writer.writerows(rows)

    def waveform(self, missed=False):
        changes = [(0., 0, 0), (.501, 1, 1), (.551, 1, 0),
                   (.701, 1, 1), (.801, 1, 0)]
        for i in range(1, 51):
            if missed and i == 15:
                continue
            changes += [(i*.02, 0, 1), (i*.02+.001, 0, 0)]
        states = [0, 0]
        rows = []
        for t, channel, value in sorted(changes):
            states[channel] = value
            rows.append((t, *states))
        self.write(rows)

    def test_change_only_csv_and_event_widths(self):
        self.waveform()
        result = analyze(self.path, evidence="simulation", expected_wakes=1, expected_commands=1)
        self.assertAlmostEqual(result["sample_interval_ms"]["median"], 20.)
        self.assertEqual(result["sample_interval_ms"]["count"], 49)
        self.assertAlmostEqual(result["sample_high_width_ms"]["mean"], 1.)
        self.assertTrue(all(result["checks"].values()))
        self.assertEqual(result["evidence"], "simulation")
        self.assertTrue(result["warnings"])

    def test_missing_sample_and_wrong_expected_count_fail(self):
        self.waveform(missed=True)
        result = analyze(self.path, expected_commands=2)
        self.assertEqual(result["intervals_outside_tolerance"], 1)
        self.assertFalse(result["checks"]["read_intervals_within_selected_tolerance"])
        self.assertFalse(result["checks"]["expected_command_candidate_count"])

    def test_clipped_pulses_excluded(self):
        self.write([(0, 1, 1), (.01, 0, 0), (.02, 1, 0), (.021, 0, 0), (.03, 0, 1)])
        edges = read_edges(self.path, [0, 1])
        self.assertEqual(len(edges[0]["pulses"]), 1)
        self.assertEqual(len(edges[1]["pulses"]), 0)
        self.assertTrue(edges[0]["clipped_start"])
        self.assertTrue(edges[1]["clipped_end"])

    def test_flatline_is_not_pass(self):
        self.write([(0, 0, 0), (1, 0, 0)])
        result = analyze(self.path)
        self.assertFalse(any(result["checks"].values()))
        self.assertEqual(result["sample_interval_ms"]["count"], 0)

    def test_invalid_csv_rejected(self):
        for rows in ([(.1, 0, 0), (.01, 1, 0)], [(0, 2, 0)], [(float("nan"), 0, 0)]):
            with self.subTest(rows=rows):
                self.write(rows)
                with self.assertRaises(ValueError):
                    read_edges(self.path, [0, 1])

    def test_three_channel_process_durations_not_width_classification(self):
        with self.path.open("w", newline="", encoding="utf-8") as target:
            writer=csv.writer(target)
            writer.writerow(["Time [s]", "Channel 0", "Channel 1", "Channel 2"])
            writer.writerows([(0,0,0,0), (.1,0,1,0), (1.1,0,0,0),
                             (1.5,0,0,1), (2.1,0,0,0), (2.2,0,1,0), (2.3,0,0,0)])
        report=analyze(self.path,command_channel=2)
        self.assertEqual(report["layout"], "process")
        self.assertEqual(report["wake_candidates"],2) # Includes a short aborted attempt.
        self.assertEqual(report["command_candidates"],1)
        self.assertAlmostEqual(report["command_process_ms"]["mean"],600.)
        self.assertAlmostEqual(report["wake_process_ms"]["max"],1000.)
        self.assertEqual(report["event_pulses"][1]["kind"],"command_attempt")


if __name__ == "__main__":
    unittest.main()
