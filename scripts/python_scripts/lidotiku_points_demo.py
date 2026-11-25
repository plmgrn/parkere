#!/usr/bin/env python3
"""Create an interactive demo of City of Helsinki LIDO-TIKU traffic counters.

Counters are fixed measurement points. Their coordinates and identifiers are
stationary, while the observations associated with each counter are a time
series. For example, HEL LAM produces 15-minute vehicle counts and LIVA
normally produces 15-minute counts from traffic-light induction loops.

The script uses only the Python standard library. The generated HTML loads
Leaflet and OpenStreetMap in the browser.

Usage:
  python scripts/python_scripts/lidotiku_points_demo.py
  python scripts/python_scripts/lidotiku_points_demo.py --source LIVA --limit 200
  python scripts/python_scripts/lidotiku_points_demo.py --output out/lidotiku.html
"""

from __future__ import annotations

import argparse
import datetime as dt
import json
import sys
import urllib.error
import urllib.parse
import urllib.request
from pathlib import Path
from typing import Any


API_ROOT = "https://lidotiku.api.hel.fi/api"
USER_AGENT = "parkere/0.1 (LIDO-TIKU measurement-point demo)"
TIMEOUT_SECONDS = 60


def fetch_json(url: str) -> Any:
    request = urllib.request.Request(
        url,
        headers={"Accept": "application/json", "User-Agent": USER_AGENT},
    )
    with urllib.request.urlopen(request, timeout=TIMEOUT_SECONDS) as response:
        return json.load(response)


def fetch_counters(source: str, municipality_code: str, limit: int) -> tuple[int, list[dict[str, Any]]]:
    counters: list[dict[str, Any]] = []
    page = 1
    total = 0
    page_size = min(100, max(1, limit))

    while len(counters) < limit:
        query = urllib.parse.urlencode(
            {
                "format": "json",
                "municipality_code": municipality_code,
                "source": source,
                "page": page,
                "page_size": page_size,
            }
        )
        payload = fetch_json(f"{API_ROOT}/counters/?{query}")
        if not isinstance(payload, dict):
            raise ValueError("counter API returned a non-object payload")

        total = int(payload.get("count", 0))
        results = payload.get("results")
        if not isinstance(results, dict) or not isinstance(results.get("features"), list):
            raise ValueError("counter API response has no GeoJSON feature list")

        counters.extend(results["features"])
        if payload.get("next") is None or not results["features"]:
            break
        page += 1

    return total, counters[:limit]


def fetch_latest_observations(counter_id: int) -> list[dict[str, Any]]:
    query = urllib.parse.urlencode(
        {
            "counter": counter_id,
            "format": "json",
            "measurement_type": "count",
            "order": "-datetime",
            "page_size": 50,
        }
    )
    payload = fetch_json(f"{API_ROOT}/observations/?{query}")
    if not isinstance(payload, dict) or not isinstance(payload.get("results"), list):
        raise ValueError(f"observation response for counter {counter_id} is malformed")
    observations = [
        item for item in payload["results"] if isinstance(item, dict)
    ]
    if not observations:
        return []

    latest_timestamp = observations[0].get("datetime")
    return [
        item for item in observations if item.get("datetime") == latest_timestamp
    ]


def active_features(features: list[dict[str, Any]]) -> list[dict[str, Any]]:
    historical = [
        feature
        for feature in features
        if isinstance(feature, dict)
        and isinstance(feature.get("properties"), dict)
        and feature["properties"].get("lastStoredObservation")
    ]
    return sorted(
        historical,
        key=lambda feature: feature["properties"]["lastStoredObservation"],
        reverse=True,
    )


def normalized_features(
    features: list[dict[str, Any]],
    observation_samples: int,
) -> tuple[list[dict[str, Any]], list[str]]:
    normalized: list[dict[str, Any]] = []
    sampled_ids: set[int] = set()
    for feature in features:
        properties = feature.get("properties")
        geometry = feature.get("geometry")
        if not isinstance(properties, dict) or not isinstance(geometry, dict):
            continue
        coordinates = geometry.get("coordinates")
        if (
            not isinstance(coordinates, list)
            or len(coordinates) != 2
            or not all(isinstance(value, (int, float)) for value in coordinates)
        ):
            continue

        counter_id = properties.get("id", feature.get("id"))
        item = {
            "id": counter_id,
            "name": properties.get("name") or f"Counter {counter_id}",
            "source": properties.get("source"),
            "classifying": properties.get("classifying"),
            "dataReceived": properties.get("dataReceived"),
            "lastStoredObservation": properties.get("lastStoredObservation"),
            "coordinates": coordinates,
            "latestCounts": [],
        }
        normalized.append(item)

    warnings: list[str] = []
    candidates = active_features(features)
    for feature in candidates:
        if len(sampled_ids) >= observation_samples:
            break
        counter_id = feature.get("id")
        if not isinstance(counter_id, int):
            continue
        try:
            observations = fetch_latest_observations(counter_id)
            sampled_ids.add(counter_id)
            for item in normalized:
                if item["id"] == counter_id:
                    item["latestCounts"] = observations
                    break
        except (urllib.error.URLError, TimeoutError, ValueError) as error:
            warnings.append(f"counter {counter_id}: {error}")

    return normalized, warnings


def write_map(
    path: Path,
    counters: list[dict[str, Any]],
    source: str,
    total: int,
) -> None:
    counter_json = json.dumps(counters, ensure_ascii=False).replace("</", r"<\/")
    html = """<!doctype html>
<html lang="en">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>LIDO-TIKU traffic measurement points</title>
  <link rel="stylesheet" href="https://unpkg.com/leaflet@1.9.4/dist/leaflet.css">
  <style>
    html, body, #map { height: 100%; margin: 0; }
    body { font-family: system-ui, sans-serif; }
    .info {
      background: rgba(255,255,255,.95); padding: 10px 14px;
      box-shadow: 0 1px 6px rgba(0,0,0,.25); border-radius: 5px;
      max-width: 420px; line-height: 1.35;
    }
    .info h2 { margin: 0 0 6px; font-size: 17px; }
    .info p { margin: 4px 0; font-size: 13px; }
    .point-label { font-weight: 600; }
    .counts { margin: 6px 0 0; padding-left: 18px; }
  </style>
</head>
<body>
  <div id="map"></div>
  <script src="https://unpkg.com/leaflet@1.9.4/dist/leaflet.js"></script>
  <script>
    const counters = __COUNTERS__;
    const map = L.map("map").setView([60.19, 24.94], 12);
    L.tileLayer("https://tile.openstreetmap.org/{z}/{x}/{y}.png", {
      maxZoom: 19,
      attribution: "&copy; OpenStreetMap contributors"
    }).addTo(map);

    const escapeHtml = (value) => String(value ?? "").replace(/[&<>"']/g, char => ({
      "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#039;"
    })[char]);

    const bounds = [];
    counters.forEach(counter => {
      const [lon, lat] = counter.coordinates;
      const active = Boolean(counter.lastStoredObservation);
      const marker = L.circleMarker([lat, lon], {
        radius: counter.latestCounts.length ? 8 : 5,
        color: active ? "#087f5b" : "#868e96",
        fillColor: counter.latestCounts.length ? "#fd7e14" : (active ? "#20c997" : "#ced4da"),
        fillOpacity: 0.85,
        weight: 2
      }).addTo(map);
      bounds.push([lat, lon]);

        const ageHours = counter.lastStoredObservation
          ? (new Date("__GENERATED__") - new Date(counter.lastStoredObservation)) / 3600000
          : null;
        const freshness = ageHours === null
          ? "no stored observations"
          : (ageHours <= 2
            ? `${ageHours.toFixed(1)} hours old (recent)`
            : `${ageHours.toFixed(1)} hours old (stale for realtime use)`);
        const latest = counter.latestCounts.length
        ? `<ul class="counts">${counter.latestCounts.map(observation =>
            `<li>${escapeHtml(observation.direction || "no direction")}: ` +
            `${escapeHtml(observation.value)} (${escapeHtml(observation.vehicletype || "all traffic")})</li>`
          ).join("")}</ul>`
        : "<p>No observation sample requested for this point.</p>";
      marker.bindPopup(
        `<div class="point-label">${escapeHtml(counter.name)}</div>` +
        `<p>Counter ID: ${escapeHtml(counter.id)}<br>` +
        `Source: ${escapeHtml(counter.source)}<br>` +
        `Classifying: ${escapeHtml(counter.classifying)}<br>` +
        `Latest stored: ${escapeHtml(counter.lastStoredObservation || "none")}<br>` +
        `Age: ${escapeHtml(freshness)}</p>` +
        latest
      );
    });
    if (bounds.length) map.fitBounds(bounds, { padding: [30, 30] });

    const info = L.control({position: "topright"});
    info.onAdd = () => {
      const box = L.DomUtil.create("div", "info");
      box.innerHTML =
        "<h2>__SOURCE__ measurement points</h2>" +
        "<p>Showing __SHOWN__ of __TOTAL__ catalogued counters. Green means the point has historical data; grey means none. Orange only marks a point whose latest observation was fetched for inspection.</p>" +
        "<p><strong>The points are fixed, but availability is not realtime.</strong> A successful API request does not make old observations fresh or prove current coverage.</p>" +
        "<p>Data: City of Helsinki LIDO-TIKU API, CC BY 4.0.</p>";
      return box;
    };
    info.addTo(map);
  </script>
</body>
</html>
"""
    html = (
        html.replace("__COUNTERS__", counter_json)
        .replace("__SOURCE__", source.replace("&", "&amp;").replace("<", "&lt;"))
        .replace("__SHOWN__", str(len(counters)))
        .replace("__TOTAL__", str(total))
        .replace("__GENERATED__", dt.datetime.now(dt.timezone.utc).isoformat())
    )
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(html, encoding="utf-8")


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Create a map from Helsinki LIDO-TIKU fixed traffic counters."
    )
    parser.add_argument("--source", default="HEL LAM", help="counter data source")
    parser.add_argument("--municipality-code", default="091", help="Finnish municipality code")
    parser.add_argument("--limit", type=int, default=100, help="maximum counters to map")
    parser.add_argument(
        "--observation-samples",
        type=int,
        default=3,
        help="number of active counters to query for a latest count sample",
    )
    parser.add_argument(
        "--output",
        type=Path,
        default=Path("out/lidotiku_points_map.html"),
        help="generated HTML file",
    )
    return parser.parse_args()


def main() -> int:
    args = parse_args()
    if args.limit < 1 or args.observation_samples < 0:
        print("--limit must be positive and --observation-samples cannot be negative", file=sys.stderr)
        return 2

    try:
        total, features = fetch_counters(
            args.source, args.municipality_code, args.limit
        )
        if not features:
            print("No counters matched the requested source and municipality.", file=sys.stderr)
            return 1
        counters, warnings = normalized_features(features, args.observation_samples)
        write_map(args.output, counters, args.source, total)
    except (OSError, urllib.error.URLError, ValueError, json.JSONDecodeError) as error:
        print(f"LIDO-TIKU request failed: {error}", file=sys.stderr)
        return 1

    active_count = sum(bool(counter["lastStoredObservation"]) for counter in counters)
    sampled_count = sum(bool(counter["latestCounts"]) for counter in counters)
    timestamps = [
        counter["lastStoredObservation"]
        for counter in counters
        if counter["lastStoredObservation"]
    ]
    print(f"Mapped {len(counters)} of {total} {args.source} counters.")
    print(f"Counters with any stored observations: {active_count}/{len(counters)}")
    print(f"Latest observation samples fetched for inspection: {sampled_count}")
    print(
        "Newest timestamp advertised by the counter catalog: "
        + (max(timestamps) if timestamps else "none")
    )
    for warning in warnings:
        print(f"Warning: {warning}", file=sys.stderr)
    print(f"Open {args.output.resolve()} in a browser.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
