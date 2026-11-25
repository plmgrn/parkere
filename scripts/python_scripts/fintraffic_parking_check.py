#!/usr/bin/env python3
"""Check Fintraffic Parking read endpoints and show representative response data.

Usage:
  python scripts/python_scripts/fintraffic_parking_check.py
  python scripts/python_scripts/fintraffic_parking_check.py --limit 10

Dependencies:
  pip install requests
"""

from __future__ import annotations

import argparse
import json
import sys
import time
from datetime import datetime
from math import isfinite
from numbers import Real
from typing import Any

import requests


API_BASE = "https://parking.fintraffic.fi/api/v1"
TIMEOUT_S = 20
HEADERS = {
    "Accept": "application/json",
    "Digitraffic-User": "parkere/0.1",
    "User-Agent": "parkere/0.1",
}


def fetch_json(path: str, *, params: dict[str, int] | None = None) -> tuple[Any, int, float, str]:
    started = time.perf_counter()
    response = requests.get(
        f"{API_BASE}/{path}",
        params=params,
        headers=HEADERS,
        timeout=TIMEOUT_S,
    )
    elapsed = time.perf_counter() - started
    response.raise_for_status()
    content_type = response.headers.get("Content-Type", "")
    if "application/json" not in content_type.lower():
        raise ValueError(f"expected JSON content type, got {content_type or '(missing)'}")
    return response.json(), response.status_code, elapsed, response.url


def require_object(value: Any, context: str) -> dict[str, Any]:
    if not isinstance(value, dict):
        raise ValueError(f"{context} is not a JSON object")
    return value


def validate_collection(payload: Any, label: str, required_fields: tuple[str, ...]) -> list[dict[str, Any]]:
    collection = require_object(payload, label)
    results = collection.get("results")
    if not isinstance(results, list):
        raise ValueError(f"{label}.results is missing or is not an array")
    if not isinstance(collection.get("hasMore"), bool):
        raise ValueError(f"{label}.hasMore is missing or is not a boolean")

    for index, item in enumerate(results):
        item = require_object(item, f"{label}.results[{index}]")
        for field in required_fields:
            if field not in item:
                raise ValueError(f"{label}.results[{index}] is missing {field!r}")
        if not isinstance(item["id"], int) or isinstance(item["id"], bool):
            raise ValueError(f"{label}.results[{index}].id is not an integer")
        if not isinstance(item["name"], dict):
            raise ValueError(f"{label}.results[{index}].name is not a localized object")
        location = require_object(item["location"], f"{label}.results[{index}].location")
        coordinates = location.get("coordinates")
        if (not isinstance(location.get("type"), str)
                or not isinstance(coordinates, list) or not coordinates):
            raise ValueError(f"{label}.results[{index}].location is not a GeoJSON geometry")
        if label == "hubs" and not isinstance(item["facilityIds"], list):
            raise ValueError(f"{label}.results[{index}].facilityIds is not an array")
    return results


def validate_utilizations(payload: Any) -> list[dict[str, Any]]:
    if not isinstance(payload, list):
        raise ValueError("utilizations response is not a JSON array")

    required = ("facilityId", "capacityType", "usage", "timestamp",
                "spacesAvailable", "capacity", "openNow")
    for index, row in enumerate(payload):
        row = require_object(row, f"utilizations[{index}]")
        for field in required:
            if field not in row:
                raise ValueError(f"utilizations[{index}] is missing {field!r}")
        if not isinstance(row["facilityId"], int) or isinstance(row["facilityId"], bool):
            raise ValueError(f"utilizations[{index}].facilityId is not an integer")
        for field in ("spacesAvailable", "capacity"):
            value = row[field]
            if not isinstance(value, Real) or isinstance(value, bool) or not isfinite(value):
                raise ValueError(f"utilizations[{index}].{field} is not a finite number")
        if not isinstance(row["capacityType"], str) or not isinstance(row["usage"], str):
            raise ValueError(f"utilizations[{index}] has invalid capacityType or usage")
        if not isinstance(row["timestamp"], str) or not row["timestamp"]:
            raise ValueError(f"utilizations[{index}].timestamp is not a non-empty string")
        try:
            datetime.fromisoformat(row["timestamp"].replace("Z", "+00:00"))
        except ValueError as error:
            raise ValueError(f"utilizations[{index}].timestamp is not ISO 8601") from error
        if not isinstance(row["openNow"], bool):
            raise ValueError(f"utilizations[{index}].openNow is not a boolean")
    return payload


def sample_record(label: str, record: dict[str, Any]) -> dict[str, Any]:
    if label == "facilities":
        return {
            key: record.get(key)
            for key in ("id", "name", "type", "status", "builtCapacity")
        } | {"locationType": record["location"]["type"]}
    if label == "hubs":
        return {
            key: record.get(key)
            for key in ("id", "name", "facilityIds")
        } | {"locationType": record["location"]["type"]}
    return record


def display_result(label: str, url: str, status: int, elapsed: float, count: int, sample: Any) -> None:
    print(f"\n=== {label} ===")
    print(f"URL: {url}")
    print(f"HTTP: {status} OK ({elapsed:.2f}s)")
    print(f"Records: {count}")
    if sample is not None:
        print("Sample:")
        print(json.dumps(sample, ensure_ascii=False, indent=2)[:1600])


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--limit",
        type=int,
        default=5,
        help="maximum facility and hub records to request (default: 5)",
    )
    args = parser.parse_args()
    if args.limit < 1:
        parser.error("--limit must be at least 1")

    checks = (
        ("facilities", lambda: fetch_json("facilities", params={"limit": args.limit}),
         lambda data: validate_collection(data, "facilities", ("id", "name", "location"))),
        ("hubs", lambda: fetch_json("hubs", params={"limit": args.limit}),
         lambda data: validate_collection(data, "hubs", ("id", "name", "location", "facilityIds"))),
        ("utilizations", lambda: fetch_json("utilizations"),
         validate_utilizations),
    )

    failed = False
    for label, fetch, validate in checks:
        try:
            payload, status, elapsed, url = fetch()
            records = validate(payload)
            sample = sample_record(label, records[0]) if records else None
            display_result(label, url, status, elapsed, len(records), sample)
            if not records:
                print("NOTE: endpoint responded successfully but returned no records.")
            print("VALIDATION: PASS")
        except (requests.RequestException, ValueError) as error:
            failed = True
            print(f"\n=== {label} ===")
            print(f"VALIDATION: FAIL - {error}")

    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
