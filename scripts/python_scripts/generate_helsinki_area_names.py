#!/usr/bin/env python3
"""Generate street-address display names for Helsinki parking areas.

The Parkkiopas parking-area API only returns an id (UUID) and a capacity
estimate, so this script reverse-geocodes the centroid of every area with the
City of Helsinki Servicemap address API and writes the result as a C++ table:

  src/backend/adapters/helsinki_area_names_data.cpp

Re-run it when Parkkiopas adds new parking areas. Areas without a name in the
table fall back to a generated name in HelsinkiPolygonSource.

Usage:
  python scripts/python_scripts/generate_helsinki_area_names.py [--limit N]

Dependencies:
  pip install requests
"""

from __future__ import annotations

import argparse
import sys
import threading
import time
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from datetime import date
from pathlib import Path
from typing import Any

import requests


PARKING_AREA_URL = (
    "https://pubapi.parkkiopas.fi/public/v1/parking_area/?format=json&page_size=500"
)
ADDRESS_URL = "https://api.hel.fi/servicemap/v2/address/"
SEARCH_DISTANCES_M = (200, 500)
REQUEST_DELAY_S = 0.1
# A request takes about a second, so a few parallel workers keep the run at
# roughly ten minutes while staying gentle on the public API.
WORKERS = 4
TIMEOUT_S = 30
HEADERS = {"Accept": "application/json", "User-Agent": "parkere/0.1"}

REPO_ROOT = Path(__file__).resolve().parents[2]
OUTPUT_PATH = REPO_ROOT / "src" / "backend" / "adapters" / "helsinki_area_names_data.cpp"


def get_json(session: requests.Session, url: str, params: dict[str, Any] | None = None) -> Any:
    """GET with one retry, since a few thousand requests may hit a transient error."""
    for attempt in range(2):
        try:
            response = session.get(url, params=params, headers=HEADERS, timeout=TIMEOUT_S)
            response.raise_for_status()
            return response.json()
        except (requests.RequestException, ValueError):
            if attempt == 1:
                raise
            time.sleep(2.0)
    raise AssertionError("unreachable")


def fetch_parking_areas(session: requests.Session) -> list[dict[str, Any]]:
    features: list[dict[str, Any]] = []
    url: str | None = PARKING_AREA_URL
    while url:
        payload = get_json(session, url)
        features.extend(payload["features"])
        url = payload.get("next")
        print(f"  fetched {len(features)} / {payload.get('count', '?')} areas", file=sys.stderr)
    return features


def ring_centroid(ring: list[list[float]]) -> tuple[float, float, float] | None:
    """Shoelace area and centroid of a closed ring; mirrors HelsinkiPolygonSource."""
    vertices = ring[:-1]
    if len(vertices) < 3:
        return None
    twice_area = 0.0
    lon_num = 0.0
    lat_num = 0.0
    for index, (lon, lat) in enumerate(vertices):
        next_lon, next_lat = vertices[(index + 1) % len(vertices)][:2]
        cross = lon * next_lat - next_lon * lat
        twice_area += cross
        lon_num += (lon + next_lon) * cross
        lat_num += (lat + next_lat) * cross
    if abs(twice_area) <= 1e-15:
        return None
    return abs(twice_area), lon_num / (3.0 * twice_area), lat_num / (3.0 * twice_area)


def area_centroid(feature: dict[str, Any]) -> tuple[float, float] | None:
    """Centroid (lon, lat) of the largest outer ring of a MultiPolygon."""
    geometry = feature.get("geometry") or {}
    if geometry.get("type") != "MultiPolygon":
        return None
    best: tuple[float, float, float] | None = None
    for polygon in geometry.get("coordinates") or []:
        if not polygon:
            continue
        candidate = ring_centroid([point[:2] for point in polygon[0]])
        if candidate and (best is None or candidate[0] > best[0]):
            best = candidate
    return (best[1], best[2]) if best else None


def nearest_address(session: requests.Session, lon: float, lat: float) -> str | None:
    for distance in SEARCH_DISTANCES_M:
        payload = get_json(
            session,
            ADDRESS_URL,
            {"lat": f"{lat:.6f}", "lon": f"{lon:.6f}", "distance": distance, "page_size": 1},
        )
        time.sleep(REQUEST_DELAY_S)
        results = payload.get("results") or []
        if results:
            name = (results[0].get("full_name") or {}).get("fi")
            if name:
                return name
    return None


_thread_state = threading.local()


def name_for(feature: dict[str, Any]) -> tuple[str | None, str | None]:
    """(area id, address name or None); runs in a worker thread with its own session."""
    if not hasattr(_thread_state, "session"):
        _thread_state.session = requests.Session()
    area_id = feature.get("id")
    centroid = area_centroid(feature)
    if not area_id or not centroid:
        return area_id, None
    return area_id, nearest_address(_thread_state.session, *centroid)


def number_duplicates(names: dict[str, str]) -> dict[str, str]:
    """Append " (1)", " (2)", ... to addresses shared by several areas.

    Several small kerbside areas often have the same nearest address; numbering
    keeps them distinguishable in the list. Numbers follow id order so they stay
    stable between runs.
    """
    counts = Counter(names.values())
    seen: Counter[str] = Counter()
    numbered: dict[str, str] = {}
    for area_id in sorted(names):
        name = names[area_id]
        if counts[name] > 1:
            seen[name] += 1
            name = f"{name} ({seen[name]})"
        numbered[area_id] = name
    return numbered


def cpp_string(value: str) -> str:
    return '"' + value.replace("\\", "\\\\").replace('"', '\\"') + '"'


def write_cpp(names: dict[str, str]) -> None:
    lines = [
        "// Generated by scripts/python_scripts/generate_helsinki_area_names.py, do not edit.",
        f"// Generated on {date.today().isoformat()} from the Parkkiopas parking-area API",
        "// and the City of Helsinki Servicemap address API.",
        "",
        '#include "backend/adapters/helsinki_area_names.hpp"',
        "",
        "namespace parkere::backend {",
        "",
        "const AreaNameTable& helsinkiAreaNames()",
        "{",
        "    static const AreaNameTable table{",
    ]
    for area_id in sorted(names):
        lines.append(f"        {{{cpp_string(area_id)}, {cpp_string(names[area_id])}}},")
    lines += [
        "    };",
        "    return table;",
        "}",
        "",
        "} // namespace parkere::backend",
        "",
    ]
    OUTPUT_PATH.write_text("\n".join(lines), encoding="utf-8", newline="\n")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--limit", type=int, default=None, help="only name the first N areas (testing)")
    args = parser.parse_args()

    session = requests.Session()
    print("Fetching Helsinki parking areas...", file=sys.stderr)
    features = fetch_parking_areas(session)
    if args.limit is not None:
        features = features[: args.limit]

    names: dict[str, str] = {}
    unnamed: list[str] = []
    print(f"Reverse-geocoding {len(features)} areas...", file=sys.stderr)
    with ThreadPoolExecutor(max_workers=WORKERS) as pool:
        for index, (area_id, name) in enumerate(pool.map(name_for, features), start=1):
            if area_id and name:
                names[area_id] = name
            else:
                unnamed.append(str(area_id))
            if index % 100 == 0:
                print(f"  {index} / {len(features)}", file=sys.stderr, flush=True)

    duplicates = sum(count for count in Counter(names.values()).values() if count > 1)
    write_cpp(number_duplicates(names))

    print(f"Wrote {OUTPUT_PATH.relative_to(REPO_ROOT)}")
    print(f"  named:   {len(names)}")
    print(f"  unnamed: {len(unnamed)}")
    print(f"  areas sharing an address (numbered): {duplicates}")
    for area_id in unnamed[:10]:
        print(f"    unnamed: {area_id}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
