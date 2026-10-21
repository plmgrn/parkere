#!/usr/bin/env python3
"""Smoke test for the external APIs the project depends on.

Checks per endpoint: HTTP status, content type, JSON parsing, and a few
structural assertions. Exits with code 1 if anything fails.

    pip install requests
    python scripts/check_apis.py
"""

import sys
import time
from dataclasses import dataclass
from typing import Any, Callable, Optional, Union

import requests

APP_ID = "ProjectName/0.1"  # no personal data, Digitraffic asks for this
TIMEOUT_S = 20

TMS = "https://tie.digitraffic.fi/api/tms/v1"
SAMPLE_STATION = 23101  # TMS point 101, the example used in the Digitraffic docs
TAMPERE_PACKAGE = (
    "https://data.tampere.fi/data/api/3/action/package_show"
    "?id=tampereen-keskustan-maksulliset-pysakointialueet"
)
TAMPERE_TRAFFIC_API = "http://trafficlights.tampere.fi/api/v1"

DIGITRAFFIC_HEADERS = {
    "Digitraffic-User": APP_ID,
    "Accept-Encoding": "gzip",  # compression is mandatory, otherwise HTTP 406
}
GENERIC_HEADERS = {"User-Agent": APP_ID}
TAMPERE_TRAFFIC_HEADERS = {"User-Agent": APP_ID}

ctx: dict[str, Any] = {}  # values passed from one check to a later one


# ---------- validators: raise AssertionError with a readable message ----------

def v_feature_collection(data: Any) -> None:
    assert isinstance(data, dict), "top level is not a JSON object"
    assert data.get("type") == "FeatureCollection", "type is not FeatureCollection"
    assert data.get("features"), "features list is empty"


def v_tms_stations(data: Any) -> None:
    v_feature_collection(data)
    props = data["features"][0].get("properties", {})
    assert "tmsNumber" in props, "first feature has no properties.tmsNumber"


def v_data_updated_time(data: Any) -> None:
    assert isinstance(data, dict) and "dataUpdatedTime" in data, "no dataUpdatedTime"


def v_station_data(data: Any) -> None:
    v_data_updated_time(data)
    assert data.get("sensorValues"), "sensorValues missing or empty"


def v_json_nonempty(data: Any) -> None:
    assert data, "empty JSON body"


def v_ckan_package(data: Any) -> None:
    assert data.get("success") is True, "CKAN success flag is not true"
    resources = data["result"]["resources"]
    print("      resources:", [(r.get("format"), r.get("url")) for r in resources])
    geojson = [r for r in resources if str(r.get("format", "")).lower() == "geojson"]
    assert geojson, "no GeoJSON resource listed in the package"
    ctx["tampere_geojson_url"] = geojson[0]["url"]


def v_tampere_detector_metadata(data: Any) -> None:
    assert isinstance(data, dict), "top level is not a JSON object"
    results = data.get("results")
    assert isinstance(results, list), "results is missing or is not a list"
    assert results, "detector metadata is empty"
    assert all(isinstance(item.get("device"), str) and isinstance(item.get("detector"), str)
               for item in results if isinstance(item, dict)), "invalid detector metadata entry"
    assert all(isinstance(item, dict) for item in results), "detector metadata contains a non-object"
    devices = {item["device"] for item in results}
    print(f"      {len(results)} detectors across {len(devices)} devices")


def v_tampere_measurements(value_fields: tuple[str, ...]) -> Callable[[Any], None]:
    def validate(data: Any) -> None:
        assert isinstance(data, dict), "top level is not a JSON object"
        assert isinstance(data.get("requestFilters"), dict), "requestFilters is missing or invalid"
        assert isinstance(data.get("responseTs"), str), "responseTs is missing or invalid"
        assert isinstance(data.get("meta"), dict), "meta is missing or invalid"
        results = data.get("results")
        assert isinstance(results, list), "results is missing or is not a list"
        for item in results:
            assert isinstance(item, dict), "measurement is not a JSON object"
            for field in ("device", "detector", "tsPeriodEnd", "countPeriod", *value_fields):
                assert field in item, f"measurement has no {field}"
        print(f"      {len(results)} current measurements")
        if results:
            print("      sample:", {key: results[0][key] for key in
                                    ("device", "detector", "tsPeriodEnd", *value_fields)})
    return validate


def v_tampere_queue_measurements(data: Any) -> None:
    assert isinstance(data, dict), "top level is not a JSON object"
    assert isinstance(data.get("requestFilters"), dict), "requestFilters is missing or invalid"
    assert isinstance(data.get("responseTs"), str), "responseTs is missing or invalid"
    if "meta" in data:
        assert isinstance(data["meta"], dict), "meta is invalid"
    results = data.get("results")
    assert isinstance(results, list), "results is missing or is not a list"
    for item in results:
        assert isinstance(item, dict), "measurement is not a JSON object"
        for field in ("device", "detector", "tsPeriodEnd"):
            assert field in item, f"measurement has no {field}"
    print(f"      {len(results)} current measurements")
    if results:
        print("      sample:", results[0])


# ---------- check definitions ----------

@dataclass
class Check:
    name: str
    url: Union[str, Callable[[], str]]
    headers: dict
    validate: Optional[Callable[[Any], None]] = None  # None = no JSON expected
    content_type: str = "json"


CHECKS = [
    Check("TMS stations", f"{TMS}/stations", DIGITRAFFIC_HEADERS, v_tms_stations),
    Check("TMS sensors", f"{TMS}/sensors", DIGITRAFFIC_HEADERS, v_data_updated_time),
    Check("TMS sensor constants", f"{TMS}/stations/sensor-constants",
          DIGITRAFFIC_HEADERS, v_json_nonempty),
    # Path taken from memory, not from the docs. If this fails, check Swagger.
    Check(f"TMS data for station {SAMPLE_STATION}", f"{TMS}/stations/{SAMPLE_STATION}/data",
          DIGITRAFFIC_HEADERS, v_station_data),
    Check("Digitraffic Swagger UI", "https://tie.digitraffic.fi/swagger/",
          DIGITRAFFIC_HEADERS, None, content_type="html"),
    Check("Digitraffic status page", "https://status.digitraffic.fi",
          DIGITRAFFIC_HEADERS, None, content_type="html"),
    Check("Digitraffic API status docs", "https://www.digitraffic.fi/en/api-status/",
          GENERIC_HEADERS, None, content_type="html"),
    Check("Tampere traffic-light detector metadata",
          f"{TAMPERE_TRAFFIC_API}/trafficAmount/metadata",
          TAMPERE_TRAFFIC_HEADERS, v_tampere_detector_metadata),
    Check("Tampere traffic-light volumes", f"{TAMPERE_TRAFFIC_API}/trafficAmount",
          TAMPERE_TRAFFIC_HEADERS, v_tampere_measurements(("trafficAmount",))),
    Check("Tampere traffic-light congestion", f"{TAMPERE_TRAFFIC_API}/congestion",
          TAMPERE_TRAFFIC_HEADERS, v_tampere_measurements(("congestionCount", "periodAmount"))),
    Check("Tampere traffic-light queue lengths", f"{TAMPERE_TRAFFIC_API}/queueLength",
          TAMPERE_TRAFFIC_HEADERS, v_tampere_queue_measurements),
    Check("Tampere CKAN package", TAMPERE_PACKAGE, GENERIC_HEADERS, v_ckan_package),
    Check("Tampere parking GeoJSON", lambda: ctx["tampere_geojson_url"],
          GENERIC_HEADERS, v_feature_collection),
]


def run(check: Check) -> bool:
    try:
        url = check.url() if callable(check.url) else check.url
    except KeyError:
        print(f"[SKIP] {check.name}: depends on an earlier check that failed")
        return False

    print(f"[....] {check.name}\n       {url}")
    start = time.perf_counter()
    try:
        resp = requests.get(url, headers=check.headers, timeout=TIMEOUT_S)
        ms = (time.perf_counter() - start) * 1000

        assert resp.status_code == 200, f"HTTP {resp.status_code}: {resp.text[:150]!r}"
        ctype = resp.headers.get("Content-Type", "")
        assert check.content_type in ctype.lower(), f"unexpected Content-Type {ctype!r}"

        if resp.headers.get("Deprecation") or resp.headers.get("Sunset"):
            print(f"      WARNING deprecated API, Sunset={resp.headers.get('Sunset')}")

        if check.validate:
            check.validate(resp.json())

        print(f"[PASS] {ms:.0f} ms, {len(resp.content)} bytes, {ctype}")
        return True
    except requests.RequestException as exc:
        print(f"[FAIL] request error: {exc}")
    except ValueError as exc:  # resp.json() failure
        print(f"[FAIL] body is not valid JSON: {exc}")
    except (AssertionError, KeyError, IndexError, TypeError) as exc:
        print(f"[FAIL] {exc!r}")
    return False


def main() -> int:
    results = []
    for check in CHECKS:
        results.append((check.name, run(check)))
        time.sleep(0.5)  # stay far below the 60 requests/min anonymous limit

    failed = [name for name, ok in results if not ok]
    print(f"\n{len(results) - len(failed)}/{len(results)} checks passed")
    for name in failed:
        print(f"  failed: {name}")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
