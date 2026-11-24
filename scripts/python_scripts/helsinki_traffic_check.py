#!/usr/bin/env python3
"""Smoke test and response cheat sheet for Helsinki traffic APIs.

Usage:
  python scripts/python_scripts/helsinki_traffic_check.py

Dependencies:
  pip install requests
"""

from __future__ import annotations

import json
import sys
import time
from numbers import Real
from typing import Any

import requests


LAM_API = "https://lamapi.azurewebsites.net"
HRI_DATASET_API = (
    "https://hri.fi/data/api/action/package_show"
    "?id=liikennemaarat-helsingissa"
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


def sample_shape(value: Any, limit: int = 4) -> Any:
    if isinstance(value, dict):
        return {key: sample_shape(item, limit) for key, item in list(value.items())[:limit]}
    if isinstance(value, list):
        items = [sample_shape(item, limit) for item in value[:limit]]
        if len(value) > limit:
            items.append(f"... {len(value) - limit} more")
        return items
    return value


def valid_coordinate(lon: Any, lat: Any) -> bool:
    return (
        isinstance(lon, (str, Real))
        and isinstance(lat, (str, Real))
        and -180 <= float(lon) <= 180
        and -90 <= float(lat) <= 90
    )


def validate_point_list(payload: Any) -> tuple[int, int, Any]:
    if not isinstance(payload, list):
        raise AssertionError("point catalog top level is not an array")
    if not payload:
        raise AssertionError("point catalog is empty")

    valid = 0
    for point in payload:
        if not isinstance(point, dict):
            continue
        try:
            if (
                isinstance(point.get("id"), int)
                and isinstance(point.get("name"), str)
                and isinstance(point.get("classifying"), bool)
                and valid_coordinate(point.get("longitude"), point.get("latitude"))
            ):
                valid += 1
        except (TypeError, ValueError):
            pass
    if valid == 0:
        raise AssertionError("point catalog contains no valid PublicPoint records")
    return len(payload), valid, payload[0]


def validate_hour(payload: Any) -> tuple[int, int, Any]:
    if not isinstance(payload, list):
        raise AssertionError("hour response top level is not an array")

    direction_count = len(payload)
    observation_count = 0
    sample = None
    for direction in payload:
        if not isinstance(direction, dict):
            raise AssertionError("hour response contains a non-object direction")
        if not isinstance(direction.get("direction"), str):
            raise AssertionError("hour response direction name is missing")
        observations = direction.get("data")
        if not isinstance(observations, list):
            raise AssertionError("hour response data is missing or is not an array")
        observation_count += len(observations)
        for observation in observations:
            if not isinstance(observation, dict):
                raise AssertionError("hour observation is not an object")
            if (
                not isinstance(observation.get("count"), int)
                or not isinstance(observation.get("speed"), int)
                or not isinstance(observation.get("time"), str)
            ):
                raise AssertionError("hour observation has an invalid count/speed/time")
            sample = sample or observation

    if direction_count == 0:
        raise AssertionError("hour response contains no directions")
    if observation_count == 0:
        raise AssertionError("hour response contains no observations")
    return direction_count, observation_count, sample


def main() -> int:
    failed = False

    print("=== Helsinki traffic: HRI dataset metadata ===")
    print(f"URL: {HRI_DATASET_API}")
    try:
        status, elapsed, headers, payload = fetch_json(HRI_DATASET_API)
        print(f"HTTP: {status} OK ({elapsed:.2f}s)")
        print(f"Content-Type: {headers.get('Content-Type', '(missing)')}")
        if not isinstance(payload, dict) or payload.get("success") is not True:
            raise AssertionError("CKAN package response does not contain success=true")
        result = payload.get("result")
        if not isinstance(result, dict):
            raise AssertionError("CKAN result is missing")
        resources = result.get("resources")
        if not isinstance(resources, list):
            raise AssertionError("CKAN resources is missing")
        print(f"Dataset: {result.get('title')}")
        print(f"License: {result.get('license_title')}")
        print(f"Resources: {len(resources)}")
        for resource in resources:
            if isinstance(resource, dict):
                print(
                    "  "
                    f"{resource.get('name') or resource.get('description', '')[:50]} "
                    f"[{resource.get('format')}]"
                    f" -> {resource.get('url')}"
                )
        print("Return shape:")
        print(json.dumps(sample_shape(payload), ensure_ascii=False, indent=2))
        print("VALIDATION: PASS")
    except (requests.RequestException, json.JSONDecodeError, AssertionError) as error:
        failed = True
        print(f"VALIDATION: FAIL - {error}")

    print()
    print("=== Helsinki traffic: city sensor catalog ===")
    city_catalog_url = f"{LAM_API}/api/Public/getAllPoints?api-version=1.0"
    print(f"URL: {city_catalog_url}")
    city_sample = None
    try:
        status, elapsed, headers, payload = fetch_json(city_catalog_url)
        print(f"HTTP: {status} OK ({elapsed:.2f}s)")
        print(f"Content-Type: {headers.get('Content-Type', '(missing)')}")
        point_count, valid_count, city_sample = validate_point_list(payload)
        print(f"PublicPoint records: {point_count}")
        print(f"Valid id/name/classifying/WGS84 records: {valid_count}/{point_count}")
        print("PublicPoint shape:")
        print(json.dumps(sample_shape(city_sample), ensure_ascii=False, indent=2))
        print("VALIDATION: PASS")
    except (requests.RequestException, json.JSONDecodeError, AssertionError) as error:
        failed = True
        print(f"VALIDATION: FAIL - {error}")

    print()
    print("=== Helsinki traffic: Digitraffic sensor catalog ===")
    digitraffic_catalog_url = f"{LAM_API}/api/Public/getAllDigitrafficPoints?api-version=1.0"
    print(f"URL: {digitraffic_catalog_url}")
    digitraffic_sample = None
    try:
        status, elapsed, headers, payload = fetch_json(digitraffic_catalog_url)
        print(f"HTTP: {status} OK ({elapsed:.2f}s)")
        print(f"Content-Type: {headers.get('Content-Type', '(missing)')}")
        point_count, valid_count, digitraffic_sample = validate_point_list(payload)
        print(f"PublicPoint records: {point_count}")
        print(f"Valid id/name/classifying/WGS84 records: {valid_count}/{point_count}")
        print("PublicPoint shape:")
        print(json.dumps(sample_shape(digitraffic_sample), ensure_ascii=False, indent=2))
        print("VALIDATION: PASS")
    except (requests.RequestException, json.JSONDecodeError, AssertionError) as error:
        failed = True
        print(f"VALIDATION: FAIL - {error}")

    print()
    print("=== Helsinki traffic: latest-hour city observation ===")
    if city_sample is None:
        print("SKIPPED - city catalog did not return a usable point")
    else:
        point_id = city_sample["id"]
        hour_url = f"{LAM_API}/api/Public/getHourById/{point_id}?api-version=1.0"
        print(f"Point: {city_sample['name']} (id={point_id})")
        print(f"URL: {hour_url}")
        try:
            status, elapsed, headers, payload = fetch_json(hour_url)
            print(f"HTTP: {status} OK ({elapsed:.2f}s)")
            print(f"Content-Type: {headers.get('Content-Type', '(missing)')}")
            direction_count, observation_count, sample = validate_hour(payload)
            print(f"Directions: {direction_count}")
            print(f"Five-minute observations: {observation_count}")
            print("PublicDataResponse shape:")
            print(json.dumps(sample_shape(payload), ensure_ascii=False, indent=2))
            print("Observation sample:")
            print(json.dumps(sample, ensure_ascii=False, indent=2))
            print("VALIDATION: PASS")
        except (requests.RequestException, json.JSONDecodeError, AssertionError) as error:
            failed = True
            print(f"VALIDATION: FAIL - {error}")

    print()
    print("=== Helsinki traffic: latest-hour Digitraffic observation ===")
    if digitraffic_sample is None:
        print("SKIPPED - Digitraffic catalog did not return a usable point")
    else:
        point_id = digitraffic_sample["id"]
        hour_url = f"{LAM_API}/api/Public/getHourById/{point_id}?api-version=1.0"
        print(f"Point: {digitraffic_sample['name']} (id={point_id})")
        print(f"URL: {hour_url}")
        try:
            status, elapsed, headers, payload = fetch_json(hour_url)
            print(f"HTTP: {status} OK ({elapsed:.2f}s)")
            print(f"Content-Type: {headers.get('Content-Type', '(missing)')}")
            if payload == []:
                print("VALIDATION: PASS (endpoint responded, but this point had no current hour)")
            else:
                direction_count, observation_count, sample = validate_hour(payload)
                print(f"Directions: {direction_count}")
                print(f"Five-minute observations: {observation_count}")
                print("PublicDataResponse shape:")
                print(json.dumps(sample_shape(payload), ensure_ascii=False, indent=2))
                print("Observation sample:")
                print(json.dumps(sample, ensure_ascii=False, indent=2))
                print("VALIDATION: PASS")
        except (requests.RequestException, json.JSONDecodeError, AssertionError) as error:
            failed = True
            print(f"VALIDATION: FAIL - {error}")

    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
