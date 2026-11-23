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
from datetime import datetime, timezone
from math import isfinite
from numbers import Real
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


def _warn(message: str) -> None:
    ctx.setdefault("warnings", []).append(message)


def _detail(message: str) -> None:
    ctx["detail"] = message


# ---------- validators: raise AssertionError with a readable message ----------

def v_feature_collection(data: Any) -> None:
    assert isinstance(data, dict), "top level is not a JSON object"
    assert data.get("type") == "FeatureCollection", "type is not FeatureCollection"
    features = data.get("features")
    assert isinstance(features, list), "features is missing or is not a list"
    valid = sum(_valid_polygon_feature(feature) for feature in features)
    assert features, "features list is empty"
    _detail(f"{len(features)} features; valid geometries {valid}/{len(features)}")
    assert valid == len(features), "one or more features have invalid geometry or properties"


def _valid_position(position: Any) -> bool:
    return (
        isinstance(position, list)
        and len(position) >= 2
        and all(isinstance(coord, Real) and not isinstance(coord, bool) and isfinite(coord)
                for coord in position)
    )


def _valid_ring(ring: Any) -> bool:
    return (
        isinstance(ring, list)
        and len(ring) >= 4
        and all(_valid_position(position) for position in ring)
        and ring[0] == ring[-1]
    )


def _valid_polygon_feature(feature: Any) -> bool:
    if (not isinstance(feature, dict)
            or feature.get("type") != "Feature"
            or not isinstance(feature.get("properties"), dict)):
        return False
    geometry = feature.get("geometry")
    if not isinstance(geometry, dict):
        return False
    coordinates = geometry.get("coordinates")
    if geometry.get("type") == "Polygon":
        polygons = [coordinates]
    elif geometry.get("type") == "MultiPolygon" and isinstance(coordinates, list):
        polygons = coordinates
    else:
        return False
    return bool(polygons) and all(
        isinstance(rings, list) and bool(rings) and all(_valid_ring(ring) for ring in rings)
        for rings in polygons
    )


def v_tms_stations(data: Any) -> None:
    assert isinstance(data, dict), "top level is not a JSON object"
    features = data.get("features")
    assert isinstance(features, list), "features is missing or is not a list"
    valid_ids = sum(
        isinstance(feature, dict)
        and isinstance(feature.get("properties"), dict)
        and isinstance(feature["properties"].get("tmsNumber"), int)
        and not isinstance(feature["properties"].get("tmsNumber"), bool)
        for feature in features
    )
    valid_points = sum(
        isinstance(feature, dict)
        and isinstance(feature.get("geometry"), dict)
        and feature["geometry"].get("type") == "Point"
        and _valid_coordinates(feature["geometry"].get("coordinates"))
        for feature in features
    )
    assert features, "features list is empty"
    _detail(f"{len(features)} stations; valid IDs/coordinates "
            f"{valid_ids}/{len(features)}, {valid_points}/{len(features)}")
    assert valid_ids == len(features), "one or more stations have no valid tmsNumber"
    assert valid_points == len(features), "one or more stations have invalid point coordinates"
    assert _parse_timestamp(data.get("dataUpdatedTime")), "invalid or missing dataUpdatedTime"


def _valid_coordinates(value: Any) -> bool:
    return (
        isinstance(value, list)
        and len(value) >= 2
        and all(isinstance(coord, Real) and not isinstance(coord, bool)
                and isfinite(coord) for coord in value[:2])
        and -180 <= value[0] <= 180
        and -90 <= value[1] <= 90
    )


def _is_number(value: Any) -> bool:
    return isinstance(value, Real) and not isinstance(value, bool)


def _parse_timestamp(value: Any) -> Optional[datetime]:
    if not isinstance(value, str):
        return None
    try:
        parsed = datetime.fromisoformat(value.replace("Z", "+00:00"))
    except ValueError:
        return None
    return parsed.replace(tzinfo=timezone.utc) if parsed.tzinfo is None else parsed


def _value_ranges(records: list[dict[str, Any]], fields: tuple[str, ...]) -> str:
    ranges = []
    for field in fields:
        values = [record[field] for record in records if _is_number(record.get(field))]
        if values:
            ranges.append(f"{field}={min(values):g}..{max(values):g}")
    return "; ".join(ranges)


def v_data_updated_time(data: Any) -> None:
    assert isinstance(data, dict) and "dataUpdatedTime" in data, "no dataUpdatedTime"
    assert _parse_timestamp(data["dataUpdatedTime"]), "dataUpdatedTime is not a valid timestamp"
    if isinstance(data.get("sensors"), list):
        sensors = data["sensors"]
        complete = sum(
            isinstance(sensor, dict)
            and all(sensor.get(field) is not None for field in ("id", "name"))
            for sensor in sensors
        )
        with_unit = sum(isinstance(sensor, dict) and sensor.get("unit") is not None
                        for sensor in sensors)
        assert sensors, "sensors list is empty"
        assert complete == len(sensors), "one or more sensors lack ID or name"
        _detail(f"{len(sensors)} sensors; IDs/names {complete}/{len(sensors)}, "
                f"units {with_unit}/{len(sensors)}")


def v_station_data(data: Any) -> None:
    v_data_updated_time(data)
    values = data.get("sensorValues")
    assert isinstance(values, list) and values, "sensorValues missing or empty"
    numeric = sum(isinstance(item, dict) and _is_number(item.get("value")) for item in values)
    timestamps = [item.get("measuredTime") for item in values if isinstance(item, dict)]
    valid_timestamps = sum(_parse_timestamp(value) is not None for value in timestamps)
    _detail(f"{len(values)} sensor values; numeric/timestamp coverage "
            f"{numeric}/{len(values)}, {valid_timestamps}/{len(values)}")
    assert numeric == len(values), "one or more sensor values are missing or non-numeric"
    assert valid_timestamps == len(values), \
        "one or more sensor values have an invalid measuredTime"


def v_json_nonempty(data: Any) -> None:
    assert isinstance(data, dict), "top level is not a JSON object"
    stations = data.get("stations")
    assert isinstance(stations, list) and stations, "stations is missing or empty"
    assert all(isinstance(station, dict) for station in stations), \
        "stations contains a non-object"
    assert all(isinstance(station.get("sensorConstantValues"), list) for station in stations), \
        "one or more stations have no sensorConstantValues list"
    constants = [constant for station in stations for constant in station["sensorConstantValues"]]
    assert all(isinstance(constant, dict) for constant in constants), \
        "sensorConstantValues contains a non-object"
    numeric = sum(_is_number(constant.get("value")) for constant in constants)
    _detail(f"{len(stations)} stations; numeric constants {numeric}/{len(constants)}")
    assert constants, "sensor constant values are empty"
    assert numeric == len(constants), "one or more sensor constants are non-numeric"


def v_ckan_package(data: Any) -> None:
    assert data.get("success") is True, "CKAN success flag is not true"
    resources = data["result"]["resources"]
    assert isinstance(resources, list), "CKAN resources is not a list"
    geojson = [r for r in resources if str(r.get("format", "")).lower() == "geojson"]
    assert geojson, "no GeoJSON resource listed in the package"
    ctx["tampere_geojson_url"] = geojson[0]["url"]
    _detail(f"{len(resources)} resources; GeoJSON resource listed")


def v_tampere_detector_metadata(data: Any) -> None:
    assert isinstance(data, dict), "top level is not a JSON object"
    results = data.get("results")
    assert isinstance(results, list), "results is missing or is not a list"
    assert results, "detector metadata is empty"
    assert all(isinstance(item.get("device"), str) and isinstance(item.get("detector"), str)
               for item in results if isinstance(item, dict)), "invalid detector metadata entry"
    assert all(isinstance(item, dict) for item in results), "detector metadata contains a non-object"
    devices = {item["device"] for item in results}
    complete = sum(bool(item["device"].strip()) and bool(item["detector"].strip())
                   for item in results)
    unique = {(item["device"], item["detector"]) for item in results}
    _detail(f"{len(results)} detectors / {len(devices)} devices; "
            f"unique non-empty IDs {complete}/{len(results)}")
    assert len(unique) == len(results), "detector metadata contains duplicate device/detector pairs"


def v_tampere_measurements(value_fields: tuple[str, ...]) -> Callable[[Any], None]:
    def validate(data: Any) -> None:
        assert isinstance(data, dict), "top level is not a JSON object"
        assert isinstance(data.get("requestFilters"), dict), "requestFilters is missing or invalid"
        assert isinstance(data.get("responseTs"), str), "responseTs is missing or invalid"
        if "meta" in data:
            assert isinstance(data["meta"], dict), "meta is invalid"
        results = data.get("results")
        assert isinstance(results, list), "results is missing or is not a list"
        complete = 0
        valid_values = 0
        timestamps = []
        metadata_fields = ("device", "detector", "tsPeriodEnd", "countPeriod")
        for item in results:
            assert isinstance(item, dict), "measurement is not a JSON object"
            complete += (
                all(item.get(field) is not None for field in metadata_fields)
                and _parse_timestamp(item.get("tsPeriodEnd")) is not None
            )
            assert all(field in item for field in value_fields), \
                "measurement is missing a value field"
            valid_values += sum(_is_number(item.get(field)) for field in value_fields)
            timestamps.append(item.get("tsPeriodEnd"))
        valid_timestamps = sum(_parse_timestamp(value) is not None for value in timestamps)
        total_values = len(results) * len(value_fields)
        _detail(f"{len(results)} measurements; metadata and timestamps complete "
                f"{complete}/{len(results)}; "
                f"numeric values {valid_values}/{total_values}")
        if not results:
            _warn("API returned no current measurements")
            return
        assert complete == len(results), "one or more measurements lack required metadata"
        assert valid_timestamps == len(results), "one or more measurements have invalid timestamps"
        if valid_values < total_values:
            _warn(f"{total_values - valid_values} measurement value(s) are null or non-numeric")
        ranges = _value_ranges(results, value_fields)
        if ranges:
            ctx["detail"] += f"; value range {ranges}"
    return validate


def v_tampere_queue_measurements(data: Any) -> None:
    assert isinstance(data, dict), "top level is not a JSON object"
    assert isinstance(data.get("requestFilters"), dict), "requestFilters is missing or invalid"
    assert isinstance(data.get("responseTs"), str), "responseTs is missing or invalid"
    if "meta" in data:
        assert isinstance(data["meta"], dict), "meta is invalid"
    results = data.get("results")
    assert isinstance(results, list), "results is missing or is not a list"
    complete = 0
    timestamps = []
    for item in results:
        assert isinstance(item, dict), "measurement is not a JSON object"
        for field in ("device", "detector", "tsPeriodEnd"):
            assert field in item, f"measurement has no {field}"
        complete += (
            all(item.get(field) is not None for field in
                ("device", "detector", "tsPeriodEnd"))
            and _parse_timestamp(item.get("tsPeriodEnd")) is not None
        )
        assert "queueLength" in item, "measurement is missing queueLength"
        timestamps.append(item.get("tsPeriodEnd"))
    numeric = sum(_is_number(item.get("queueLength")) for item in results)
    valid_timestamps = sum(_parse_timestamp(value) is not None for value in timestamps)
    _detail(f"{len(results)} measurements; metadata and timestamps complete "
            f"{complete}/{len(results)}; "
            f"numeric queue lengths {numeric}/{len(results)}")
    assert complete == len(results), "one or more measurements lack required metadata"
    if not results:
        _warn("API returned no current measurements")
        return
    assert valid_timestamps == len(results), "one or more measurements have invalid timestamps"
    if numeric < len(results):
        _warn(f"{len(results) - numeric} queue length value(s) are null or non-numeric")
    ranges = _value_ranges(results, ("queueLength",))
    if ranges:
        ctx["detail"] += f"; value range {ranges}"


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


def run(check: Check) -> str:
    try:
        url = check.url() if callable(check.url) else check.url
    except KeyError:
        print(f"[SKIP] {check.name}: depends on an earlier check that failed")
        return "SKIP"

    ctx["warnings"] = []
    ctx.pop("detail", None)
    print(f"[....] {check.name}")
    start = time.perf_counter()
    try:
        resp = requests.get(url, headers=check.headers, timeout=TIMEOUT_S)
        ms = (time.perf_counter() - start) * 1000

        assert resp.status_code == 200, f"HTTP {resp.status_code}: {resp.text[:150]!r}"
        ctype = resp.headers.get("Content-Type", "")
        expected_type = "application/json" if check.content_type == "json" else "text/html"
        actual_type = ctype.split(";", 1)[0].strip().lower()
        assert actual_type == expected_type, f"expected {expected_type}, got {ctype!r}"

        if resp.headers.get("Deprecation") or resp.headers.get("Sunset"):
            print(f"      WARNING deprecated API, Sunset={resp.headers.get('Sunset')}")

        if check.validate:
            check.validate(resp.json())

        status = "WARN" if ctx["warnings"] else "PASS"
        detail = ctx.get("detail")
        if detail:
            print(f"      {detail}")
        for warning in ctx["warnings"]:
            print(f"      warning: {warning}")
        print(f"[{status}] {ms:.0f} ms, {len(resp.content)} bytes, "
              f"{check.content_type.upper()}")
        return status
    except requests.RequestException as exc:
        print(f"[FAIL] request error: {exc}")
    except ValueError as exc:  # resp.json() failure
        print(f"[FAIL] body is not valid JSON: {exc}")
    except (AssertionError, KeyError, IndexError, TypeError) as exc:
        print(f"[FAIL] {exc!r}")
    return "FAIL"


def main() -> int:
    results = []
    for check in CHECKS:
        results.append((check.name, run(check)))
        time.sleep(0.5)  # stay far below the 60 requests/min anonymous limit

    failed = [name for name, status in results if status in ("FAIL", "SKIP")]
    warnings = [name for name, status in results if status == "WARN"]
    passed = sum(status == "PASS" for _, status in results)
    print(f"\n{passed} passed, {len(warnings)} with data warnings, "
          f"{len(failed)} failed or skipped "
          f"({len(results)} checks)")
    for name in warnings:
        print(f"  warning: {name}")
    for name in failed:
        print(f"  failed: {name}")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
