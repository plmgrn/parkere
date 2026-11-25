"""
Offline tests for the collector: no network, fakes for the Fetcher and Sink.

Run from the repository root:
  python -m unittest discover -s tests -v
"""
import datetime as dt
import json
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "tools"))   # make tools/ importable

from collect_traffic_lights import (  # noqa: E402
    AnomalyLog, Collector, DeduplicatingSink, Endpoint, Snapshot, payload_problem,
)

# a minimal Datex2-like reply, only the record element matters to the check
DATEX2_WITH_DATA = '<d2:d2LogicalModel xmlns:d2="x"><d2:siteMeasurements/></d2:d2LogicalModel>'
DATEX2_EMPTY = '<d2:d2LogicalModel xmlns:d2="x"><d2:header/></d2:d2LogicalModel>'


class FakeFetcher:
    """Returns the given bodies in order (the last one repeats) as successful replies."""

    def __init__(self, bodies):
        self._bodies = list(bodies)
        self.calls = 0

    def fetch(self, endpoint):
        body = self._bodies[min(self.calls, len(self._bodies) - 1)]
        self.calls += 1
        return Snapshot(endpoint.id, endpoint.url, dt.datetime.now(dt.timezone.utc), 200, "application/json", body)


class MemorySink:
    """Keeps stored snapshots in a list."""

    def __init__(self):
        self.items = []

    def append(self, snapshot):
        self.items.append(snapshot)
        return True

    def has_data(self, endpoint_id):
        return any(s.endpoint_id == endpoint_id for s in self.items)


class PayloadProblemTests(unittest.TestCase):
    def test_blank_and_empty_json(self):
        self.assertEqual(payload_problem("  "), "blank body")
        self.assertEqual(payload_problem("[]"), "empty JSON")
        self.assertEqual(payload_problem("{}"), "empty JSON")

    def test_documented_envelope_with_empty_results_is_a_problem(self):
        body = json.dumps({"responseTs": "2026-11-06T12:00:00+02:00", "results": []})
        self.assertEqual(payload_problem(body), "results is empty")

    def test_error_text_is_a_problem(self):
        body = json.dumps({"responseTs": "x", "errorText": "bad window"})
        self.assertEqual(payload_problem(body), "errorText: bad window")

    def test_envelope_with_results_is_data(self):
        body = json.dumps({"responseTs": "x", "results": [{"device": "a", "detector": "b"}]})
        self.assertIsNone(payload_problem(body))

    def test_xml_needs_record_elements(self):
        self.assertIsNone(payload_problem(DATEX2_WITH_DATA))
        self.assertEqual(payload_problem(DATEX2_EMPTY), "no siteMeasurements elements")
        self.assertEqual(payload_problem("<broken"), "invalid XML")

    def test_other_text_only_needs_to_be_non_blank(self):
        self.assertIsNone(payload_problem("device,detector\na,b"))


class CollectorTests(unittest.TestCase):
    def setUp(self):
        self._tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self._tmp.cleanup)
        self.anomalies_path = Path(self._tmp.name) / "anomalies.jsonl"

    def _collector(self, fetcher, endpoints, clock=None):
        kwargs = {"clock": clock} if clock else {}
        return Collector(fetcher, MemorySink(), endpoints, AnomalyLog(self.anomalies_path), **kwargs)

    def _lines(self):
        if not self.anomalies_path.exists():
            return []
        return [json.loads(line) for line in self.anomalies_path.read_text().splitlines()]

    def test_empty_results_are_not_stored_and_logged_once(self):
        empty = json.dumps({"responseTs": "x", "results": []})
        collector = self._collector(FakeFetcher([empty]), [Endpoint("e", "http://x")])

        totals = collector.run_cycle() + collector.run_cycle()

        self.assertEqual(totals["empty"], 2)
        self.assertEqual(len(self._lines()), 1)            # transitions only, not every poll
        self.assertEqual(self._lines()[0]["detail"], "results is empty")

    def test_recovery_is_logged(self):
        empty = json.dumps({"results": []})
        good = json.dumps({"results": [1]})
        collector = self._collector(FakeFetcher([empty, good]), [Endpoint("e", "http://x")])

        collector.run_cycle()
        totals = collector.run_cycle()

        self.assertEqual(totals["stored"], 1)
        self.assertEqual([line["reason"] for line in self._lines()], ["empty", "recovered"])

    def test_slow_endpoint_waits_for_its_interval(self):
        now = [0.0]
        fetcher = FakeFetcher([json.dumps({"results": [1]})])
        collector = self._collector(fetcher, [Endpoint("slow", "http://x", every_s=300)], clock=lambda: now[0])

        collector.run_cycle()            # t=0, fetched
        now[0] = 60.0
        collector.run_cycle()            # t=60, not due yet
        now[0] = 301.0
        collector.run_cycle()            # t=301, due again

        self.assertEqual(fetcher.calls, 2)

    def test_dedup_skips_identical_bodies(self):
        sink = DeduplicatingSink(MemorySink(), Path(self._tmp.name) / "state.json")
        endpoint = Endpoint("e", "http://x")
        first = FakeFetcher(["same"]).fetch(endpoint)
        second = FakeFetcher(["same"]).fetch(endpoint)

        self.assertTrue(sink.append(first))
        self.assertFalse(sink.append(second))


if __name__ == "__main__":
    unittest.main()