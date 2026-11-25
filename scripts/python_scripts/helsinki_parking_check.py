#!/usr/bin/env python3
"""Smoke test and response cheat sheet for the Helsinki parking-area API.

Usage:
  python scripts/python_scripts/helsinki_parking_check.py

Dependencies:
  pip install requests
"""

from __future__ import annotations

import json
import sys
import time
from math import isfinite
from typing import Any

import requests


PARKING_AREA_URL = (
    "https://kartta.hel.fi/ws/geoserver/avoindata/wfs"
    "?service=WFS&version=2.0.0&request=GetFeature"
    "&typeNames=avoindata%3APysakointipaikat_alue"
    "&outputFormat=application%2Fjson&srsName=EPSG%3A4326"
    "&sortBy=id&count=100&startIndex=0"
)
PARKING_STATISTICS_URL = (
    "https://pubapi.parkkiopas.fi/public/v1/parking_area_statistics/?format=json"
)
TIMEOUT_S = 20


def fetch_json(url: str) -> tuple[int, float, dict[str, str], Any]:
    started = time.perf_counter()
    response = requests.get(
        url,
        headers={"Accept": "application/json", "User-Agent": "parkere/0.1"},
        timeout=TIMEOUT_S,
    )
    elapsed = time.perf_counter() - started
    response.raise_for_status()
    return response.status_code, elapsed, dict(response.headers), response.json()


def describe_type(value: Any) -> str:
    if value is None:
        return "null"
    if isinstance(value, bool):
        return "boolean"
    if isinstance(value, (int, float)):
        return "number"
    if isinstance(value, str):
        return "string"
    if isinstance(value, list):
        return "array"
    if isinstance(value, dict):
        return "object"
    return type(value).__name__


def sample_shape(value: Any, limit: int = 4) -> Any:
    if isinstance(value, dict):
        return {key: sample_shape(item, limit) for key, item in list(value.items())[:limit]}
    if isinstance(value, list):
        items = [sample_shape(item, limit) for item in value[:limit]]
        if len(value) > limit:
            items.append(f"... {len(value) - limit} more")
        return items
    return value


def valid_wgs84_coordinate(coordinate: Any) -> bool:
    return (
        isinstance(coordinate, list)
        and len(coordinate) >= 2
        and isinstance(coordinate[0], (int, float))
        and isinstance(coordinate[1], (int, float))
        and isfinite(coordinate[0])
        and isfinite(coordinate[1])
        and -180 <= coordinate[0] <= 180
        and -90 <= coordinate[1] <= 90
    )


def validate_parking_collection(payload: Any) -> tuple[int, int, list[str]]:
    if not isinstance(payload, dict):
        raise AssertionError("top level is not a JSON object")
    if payload.get("type") != "FeatureCollection":
        raise AssertionError("type is not FeatureCollection")

    features = payload.get("features")
    if not isinstance(features, list):
        raise AssertionError("features is missing or is not an array")
    if not features:
        raise AssertionError("features is empty")

    errors: list[str] = []
    capacity_count = 0
    valid_geometries = 0

    for index, feature in enumerate(features):
        if not isinstance(feature, dict):
            errors.append(f"feature {index}: not an object")
            continue
        if not isinstance(feature.get("id"), str) or not feature["id"]:
            errors.append(f"feature {index}: missing string id")

        properties = feature.get("properties")
        if not isinstance(properties, dict):
            errors.append(f"feature {index}: properties is not an object")
        else:
            capacity = properties.get("paikat_ala")
            if capacity is not None:
                if isinstance(capacity, (int, float)) and isfinite(capacity):
                    capacity_count += 1
                else:
                    errors.append(f"feature {index}: paikat_ala is not numeric")

        geometry = feature.get("geometry")
        if not isinstance(geometry, dict):
            errors.append(f"feature {index}: missing geometry")
            continue
        if geometry.get("type") != "MultiPolygon":
            errors.append(f"feature {index}: geometry type is not MultiPolygon")
            continue

        coordinates = geometry.get("coordinates")
        if not isinstance(coordinates, list) or not coordinates:
            errors.append(f"feature {index}: coordinates is missing or empty")
            continue

        geometry_valid = True
        coordinate_count = 0
        for polygon in coordinates:
            if not isinstance(polygon, list) or not polygon:
                geometry_valid = False
                break
            ring = polygon[0]
            if not isinstance(ring, list) or len(ring) < 4:
                geometry_valid = False
                break
            for coordinate in ring:
                coordinate_count += 1
                if not valid_wgs84_coordinate(coordinate):
                    geometry_valid = False
                    break
            if not geometry_valid:
                break

        if geometry_valid:
            valid_geometries += 1
        else:
            errors.append(f"feature {index}: invalid WGS84 coordinate or ring")

    return len(features), capacity_count, errors


def main() -> int:
    failed = False

    print("=== Helsinki parking areas ===")
    print(f"URL: {PARKING_AREA_URL}")
    try:
        status, elapsed, headers, payload = fetch_json(PARKING_AREA_URL)
        print(f"HTTP: {status} OK ({elapsed:.2f}s)")
        print(f"Content-Type: {headers.get('Content-Type', '(missing)')}")

        count, capacity_count, errors = validate_parking_collection(payload)
        page_count = payload.get("numberMatched")
        next_url = next(
            (link.get("href") for link in payload.get("links", []) if link.get("rel") == "next"),
            None,
        )
        print(f"FeatureCollection count: {page_count}")
        print(f"Page features: {count}")
        print(f"Features with paikat_ala: {capacity_count}/{count}")
        print(f"Next page: {next_url or '(none)'}")
        print("Geometry: Feature -> MultiPolygon -> Polygon[] -> outer-ring coordinates")
        print("Return shape:")
        print(json.dumps(sample_shape(payload), ensure_ascii=False, indent=2))

        if errors:
            raise AssertionError("; ".join(errors[:10]))
        print("VALIDATION: PASS")
    except (requests.RequestException, json.JSONDecodeError, AssertionError) as error:
        failed = True
        print(f"VALIDATION: FAIL - {error}")

    print()
    print("=== Helsinki parking statistics (informational probe) ===")
    print(f"URL: {PARKING_STATISTICS_URL}")
    try:
        status, elapsed, headers, payload = fetch_json(PARKING_STATISTICS_URL)
        print(f"HTTP: {status} OK ({elapsed:.2f}s)")
        print(f"Content-Type: {headers.get('Content-Type', '(missing)')}")
        print(f"Top-level type: {describe_type(payload)}")
        print(json.dumps(sample_shape(payload), ensure_ascii=False, indent=2))
        print("STATUS: endpoint responded")
    except requests.RequestException as error:
        failed = True
        print(f"STATUS: FAIL - {error}")

    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
