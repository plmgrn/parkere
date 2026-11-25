import csv
import datetime as dt
import io
import json
import shutil
import subprocess
import tempfile
import time
import unittest
from contextlib import redirect_stdout
from pathlib import Path
from unittest.mock import patch

import export_helsinki_traffic_points as exporter


def lido_feature(identifier, source):
    return {
        "geometry": {"type": "Point", "coordinates": [24.9, 60.2]},
        "properties": {"id": identifier, "name": "Counter", "source": source},
    }


class HelsinkiTrafficExportTests(unittest.TestCase):
    def test_lido_pagination_and_exclusion(self):
        outside = lido_feature(4, "Fintraffic")
        outside["geometry"]["coordinates"] = [25.5, 65.0]
        pages = [
            {"count": 4, "next": "page 2", "results": {"features": [
                lido_feature(1, "HEL LAM"), lido_feature(2, "EcoCounter")]}},
            {"count": 4, "next": None, "results": {"features": [
                lido_feature(3, "LIVA"), outside]}},
        ]
        readings = {"results": [{
            "datetime": "2026-01-02T10:00:00Z", "measurement_type": "count",
            "value": 0, "direction": "East", "unit": "vehicles",
        }]}
        def fetch(url):
            if url.startswith(exporter.LIDO_OBSERVATIONS_URL):
                return readings if "counter=1&" in url else {"results": []}
            return pages.pop(0)

        with patch.object(exporter, "fetch_json", side_effect=fetch):
            features, excluded, outside_area = exporter.fetch_lido()
        self.assertEqual(excluded, 1)
        self.assertEqual(outside_area, 1)
        self.assertEqual([f["properties"]["id"] for f in features], ["1", "3"])
        self.assertEqual(features[0]["properties"]["measurements"][0]["value"], 0)
        self.assertEqual(features[0]["properties"]["measurements"][0]["direction"], "East")
        self.assertEqual(features[1]["properties"]["measurement_status"], "no_values")

    def test_lido_rejects_incomplete_catalog(self):
        payload = {"count": 2, "next": None, "results": {"features": [
            lido_feature(1, "HEL LAM")]}}
        with patch.object(exporter, "fetch_json", return_value=payload):
            with self.assertRaisesRegex(ValueError, "returned 1 of 2"):
                exporter.fetch_lido()

    def test_lido_reports_progress_while_observations_are_slow(self):
        catalog = {"count": 1, "next": None, "results": {"features": [
            lido_feature(1, "HEL LAM")]}}
        output = io.StringIO()

        def slow_observation(feature):
            time.sleep(0.1)
            return []

        with patch.object(exporter, "fetch_json", return_value=catalog), \
             patch.object(exporter, "fetch_lido_observations", side_effect=slow_observation), \
             patch.object(exporter, "PROGRESS_INTERVAL_SECONDS", 0.02), \
             redirect_stdout(output):
            features, _, _ = exporter.fetch_lido()
        self.assertIn("LIDO-TIKU catalog: 1/1", output.getvalue())
        self.assertIn("LIDO-TIKU observations: 0/1", output.getvalue())
        self.assertIn("LIDO-TIKU observations: 1/1", output.getvalue())
        self.assertEqual(features[0]["properties"]["measurement_status"], "no_values")

    def test_lido_reports_finished_requests_without_waiting_for_earlier_request(self):
        catalog = {"count": 2, "next": None, "results": {"features": [
            lido_feature(1, "HEL LAM"), lido_feature(2, "HEL LAM")]}}
        output = io.StringIO()

        def observation(feature):
            if feature["properties"]["id"] == "1":
                time.sleep(0.1)
            return []

        with patch.object(exporter, "fetch_json", return_value=catalog), \
             patch.object(exporter, "fetch_lido_observations", side_effect=observation), \
             patch.object(exporter, "PROGRESS_INTERVAL_SECONDS", 0.02), \
             redirect_stdout(output):
            features, _, _ = exporter.fetch_lido()
        self.assertIn("LIDO-TIKU observations: 1/2", output.getvalue())
        self.assertIn("LIDO-TIKU observations: 2/2", output.getvalue())
        self.assertEqual([f["properties"]["measurement_status"] for f in features],
                         ["no_values", "no_values"])

    def test_tms_uses_observation_time_not_station_update_time(self):
        catalog = {"features": [{
            "properties": {"id": 7, "name": "Station", "dataUpdatedTime": "2026-01-02T10:00:00Z"},
            "geometry": {"coordinates": [24.9, 60.2]},
        }]}
        readings = {"stations": [{"id": 7, "sensorValues": [
            {"name": "OHITUKSET_5MIN_KIINTEA_SUUNTA1", "value": 0, "unit": "vehicles/5 min",
             "timeWindowEnd": "2026-01-02T09:55:00Z", "measuredTime": "2026-01-02T10:00:00Z"}
        ]}]}
        with patch.object(exporter, "fetch_json", side_effect=[catalog, readings]):
            feature = exporter.fetch_tms()[0]
        self.assertEqual(feature["properties"]["last_observation"], "2026-01-02T09:55:00+00:00")
        self.assertTrue(feature["properties"]["data_reported"])
        measurement = feature["properties"]["measurements"][0]
        self.assertEqual(measurement["source"], "Digitraffic TMS")
        self.assertEqual(measurement["direction"], "Direction 1")
        self.assertEqual(measurement["unit"], "vehicles/5 min")
        self.assertEqual(measurement["measurement_time"], "2026-01-02T09:55:00+00:00")

    def test_tms_station_missing_from_observation_response_has_clear_status(self):
        catalog = {"features": [{
            "properties": {"id": 7, "name": "Station"},
            "geometry": {"coordinates": [24.9, 60.2]},
        }]}
        with patch.object(exporter, "fetch_json", side_effect=[catalog, {"stations": []}]):
            feature = exporter.fetch_tms()[0]
        self.assertEqual(feature["properties"]["measurement_status"], "no_values")
        self.assertEqual(feature["properties"]["measurements"], [])

    def test_lam_observations_use_helsinki_timezone_and_zero_counts_are_data(self):
        feature = exporter.point("Helsinki LAM", 1, "Station", 24.9, 60.2)
        payload = [{"direction": "East", "data": [{
            "count": 0, "speed": 36, "time": "2026-01-02T12:00:00",
        }]}]
        with patch.object(exporter, "fetch_json", return_value=payload):
            exporter.fetch_lam_observation(feature)
        self.assertEqual(feature["properties"]["last_observation"], "2026-01-02T10:00:00+00:00")
        self.assertTrue(feature["properties"]["data_reported"])
        self.assertEqual(
            [(item["metric"], item["value"], item["unit"])
             for item in feature["properties"]["measurements"]],
            [("Vehicle count", 0, "vehicles / 5 min"), ("Average speed", 36, "km/h")],
        )
        self.assertEqual(feature["properties"]["measurements"][0]["direction"], "East")

    def test_lam_empty_hour_marks_measurements_missing(self):
        feature = exporter.point("Helsinki LAM", 1, "Station", 24.9, 60.2)
        with patch.object(exporter, "fetch_json", return_value=[]):
            exporter.fetch_lam_observation(feature)
        self.assertEqual(feature["properties"]["measurement_status"], "no_values")
        self.assertEqual(feature["properties"]["measurements"], [])

    def test_lam_empty_hour_does_not_claim_no_historical_data(self):
        feature = exporter.point("Helsinki LAM", 1, "Station", 24.9, 60.2)
        with patch.object(exporter, "fetch_json", return_value=[]):
            exporter.fetch_lam_observation(feature)
        self.assertIsNone(feature["properties"]["data_reported"])

    def test_lam_observation_with_bad_time_still_reports_data(self):
        feature = exporter.point("Helsinki LAM", 1, "Station", 24.9, 60.2)
        payload = [{"direction": "East", "data": [{"count": 1, "time": "invalid"}]}]
        with patch.object(exporter, "fetch_json", return_value=payload):
            with self.assertRaises(ValueError):
                exporter.fetch_lam_observation(feature)
        self.assertTrue(feature["properties"]["data_reported"])
        self.assertEqual(feature["properties"]["last_observation"], "")

    def test_ambiguous_helsinki_time_is_rejected(self):
        with self.assertRaisesRegex(ValueError, "Ambiguous"):
            exporter.parse_observation_time("2026-10-25T03:30:00", exporter.ZoneInfo("Europe/Helsinki"))
        self.assertEqual(
            exporter.parse_observation_time("2026-01-02T10:00:00Z"),
            dt.datetime(2026, 1, 2, 10, tzinfo=dt.timezone.utc),
        )

    def test_historical_locations_keep_distinct_coordinates_and_years(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "historical.csv"
            path.write_text(
                "piste;nimi;x_gk25;y_gk25;suunta;aika;vuosi;ha;pa;ka;ra;la;mp;rv;autot\n"
                "A01;Bridge;25494426;6672169;1;0;2010;60;4;1;0;4;0;0;69\n"
                "A01;Bridge;25494426;6672169;1;100;2011;35;3;1;0;2;0;0;41\n"
                "A01;Bridge;25494436;6672169;2;615;2011;17;1;0;0;1;0;0;19\n",
                encoding="utf-8",
            )
            features = exporter.load_historical(path)
        self.assertEqual(len(features), 2)
        lon, lat = features[0]["geometry"]["coordinates"]
        self.assertAlmostEqual(lon, 24.899615, places=5)
        self.assertAlmostEqual(lat, 60.162385, places=5)
        self.assertEqual(features[0]["properties"]["details"], "Source years: 2010, 2011")
        historical = features[0]["properties"]["measurements"]
        self.assertEqual(historical[0]["temporal_type"], "historical")
        self.assertEqual(historical[0]["measurement_time"], "2010 00:00 (local time)")
        self.assertEqual(historical[0]["direction"], "1")
        self.assertEqual(historical[0]["values"]["autot"], 69)
        self.assertEqual(historical[1]["measurement_time"], "2011 01:00 (local time)")

    def test_outputs_are_consistent_and_do_not_overwrite(self):
        features = [exporter.point("Test", 1, "</script>", 24.9, 60.2)]
        features[0]["properties"]["measurements"] = [{
            "source": "Test", "temporal_type": "observation", "metric": "count",
            "value": 2, "unit": "vehicles", "direction": "East",
            "measurement_time": "2026-01-02T10:00:00Z",
        }]
        features[0]["properties"]["measurement_status"] = "available"
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory)
            exporter.write_outputs(features, path)
            geojson = json.loads((path / "helsinki_traffic_points.geojson").read_text(encoding="utf-8"))
            with (path / "helsinki_traffic_points.csv").open(encoding="utf-8-sig", newline="") as stream:
                rows = list(csv.DictReader(stream))
            html = (path / "helsinki_traffic_points.html").read_text(encoding="utf-8")
            self.assertEqual(geojson["features"], features)
            self.assertEqual(rows[0]["longitude"], "24.9")
            self.assertEqual(json.loads(rows[0]["measurements"])[0]["value"], 2)
            self.assertIn("measurementRows(p)", html)
            self.assertIn(r"<\/script>", html)
            with self.assertRaises(FileExistsError):
                exporter.write_outputs(features, path)
            self.assertEqual(json.loads((path / "helsinki_traffic_points.geojson").read_text(
                encoding="utf-8")), geojson)

    @unittest.skipUnless(shutil.which("node"), "Node.js is needed to test map classification")
    def test_map_freshness_boundaries(self):
        function = "function freshness(" + exporter.HTML.split("function freshness(", 1)[1].split(
            "\nconst escapeHtml", 1)[0]
        assertions = """
const now = Date.parse("2026-11-24T12:00:00Z"), day = 86400000, year = 365.2425 * day;
const point = age => ({last_observation: new Date(now - age).toISOString(), data_reported: true});
const cases = [[15*60000, "fresh"], [15*60000+1, "recent"],
  [2*3600000, "recent"], [2*3600000+1, "history"],
  [30*day, "history"], [30*day+1, "historical"],
  [2*year+1000, "ultra"], [10*year+1000, "broken"]];
for (const [age, expected] of cases)
  if (freshness(point(age), now) !== expected) throw Error(`wrong tier at ${age}`);
for (const [point, expected] of [[{status: "Historical"}, "historical"],
  [{data_reported: true}, "good"], [{data_reported: false}, "none"],
  [{}, "unknown"], [{last_observation: "invalid", data_reported: true}, "good"],
  [{last_observation: "2027-01-01T00:00:00Z"}, "unknown"]])
  if (freshness(point, now) !== expected) throw Error(`wrong tier for ${JSON.stringify(point)}`);
"""
        subprocess.run(["node", "-e", function + assertions], check=True, capture_output=True, text=True)

    @unittest.skipUnless(shutil.which("node"), "Node.js is needed to test measurement display")
    def test_measurement_display_marks_historical_and_missing_values(self):
        escape = "const escapeHtml =" + exporter.HTML.split(
            "const escapeHtml =", 1
        )[1].split("\nfunction measurementRows(", 1)[0]
        function = "function measurementRows(" + exporter.HTML.split(
            "function measurementRows(", 1
        )[1].split("\nconst sources", 1)[0]
        assertions = """
const historical = measurementRows({measurement_status: "available", measurements: [{
  temporal_type: "historical", metric: "Vehicle counts", values: {ha: 4, pa: null},
  unit: "vehicles", source: "Historical CSV", direction: "1",
  measurement_time: "2010 00:00 (local time)"
}]});
if (!historical.includes("Historical") || !historical.includes("2010 00:00") ||
    !historical.includes("pa: not reported")) throw Error("historical details missing");
const missing = measurementRows({measurement_status: "no_values", measurements: []});
if (!missing.includes("No measurement values returned")) throw Error("missing status hidden");
const failed = measurementRows({measurement_status: "fetch_failed", measurement_error: "offline"});
if (!failed.includes("offline")) throw Error("fetch failure hidden");
"""
        subprocess.run(["node", "-e", escape + function + assertions],
                       check=True, capture_output=True, text=True)


if __name__ == "__main__":
    unittest.main()
