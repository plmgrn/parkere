#!/usr/bin/env python3
"""Export Helsinki-area traffic measurement points, observations, and map."""

from __future__ import annotations

import argparse
import csv
import datetime as dt
import gzip
import json
import math
import sys
import time
import urllib.parse
import urllib.request
from collections import defaultdict
from concurrent.futures import FIRST_COMPLETED, ThreadPoolExecutor, wait
from pathlib import Path
from zoneinfo import ZoneInfo

from pyproj import Transformer


ROOT = Path(__file__).resolve().parents[2]
LIDO_URL = "https://lidotiku.api.hel.fi/api/counters/"
LIDO_OBSERVATIONS_URL = "https://lidotiku.api.hel.fi/api/observations/"
LAM_URL = "https://lamapi.azurewebsites.net/api/Public/"
TMS_URL = "https://tie.digitraffic.fi/api/tms/v1/stations"
# A bounding box, not the administrative boundary; includes some surrounding areas.
HELSINKI_BBOX = (24.75, 60.10, 25.30, 60.35)
NON_VEHICLE_LIDO_SOURCES = {"EcoCounter"}
PROGRESS_INTERVAL_SECONDS = 10


def fetch_json(url: str) -> object:
    request = urllib.request.Request(url, headers={
        "User-Agent": "parkere/0.1",
        "Digitraffic-User": "parkere/0.1",
        "Accept-Encoding": "gzip",
        "Accept": "application/json",
    })
    with urllib.request.urlopen(request, timeout=60) as response:
        body = response.read()
        if response.headers.get("Content-Encoding") == "gzip":
            body = gzip.decompress(body)
    return json.loads(body)


def point(source: str, identifier: object, name: object, lon: object, lat: object,
          status: object = "", last_observation: object = "", details: object = "",
          data_reported: bool | None = None) -> dict:
    if identifier is None or str(identifier) == "":
        raise ValueError(f"{source}: missing point ID")
    try:
        longitude, latitude = float(lon), float(lat)
    except (TypeError, ValueError) as error:
        raise ValueError(f"{source} {identifier}: invalid coordinates") from error
    if not (math.isfinite(longitude) and math.isfinite(latitude)
            and -180 <= longitude <= 180 and -90 <= latitude <= 90):
        raise ValueError(f"{source} {identifier}: coordinates outside WGS84")
    return {
        "type": "Feature",
        "geometry": {"type": "Point", "coordinates": [longitude, latitude]},
        "properties": {
            "source": source, "id": str(identifier), "name": str(name or identifier),
            "status": str(status or ""), "last_observation": str(last_observation or ""),
            "details": str(details or ""), "data_reported": data_reported,
            "measurements": [], "measurement_status": "not_checked",
        },
    }


def in_helsinki_area(feature: dict) -> bool:
    lon, lat = feature["geometry"]["coordinates"]
    west, south, east, north = HELSINKI_BBOX
    return west <= lon <= east and south <= lat <= north


def fetch_tms() -> list[dict]:
    payload = fetch_json(TMS_URL)
    if not isinstance(payload, dict) or not isinstance(payload.get("features"), list):
        raise ValueError("Digitraffic station response has no feature list")
    features = []
    for item in payload["features"]:
        properties = item["properties"]
        coordinates = item["geometry"]["coordinates"]
        feature = point("Digitraffic TMS", properties["id"], properties.get("name"),
                        coordinates[0], coordinates[1], properties.get("collectionStatus"))
        if in_helsinki_area(feature):
            features.append(feature)
    observations = fetch_json(f"{TMS_URL}/data")
    if not isinstance(observations, dict) or not isinstance(observations.get("stations"), list):
        raise ValueError("Digitraffic station data response has no station list")
    by_id = {feature["properties"]["id"]: feature for feature in features}
    for feature in features:
        feature["properties"]["measurement_status"] = "no_values"
    for station in observations["stations"]:
        feature = by_id.get(str(station["id"]))
        if feature is None:
            continue
        values = station["sensorValues"]
        if not isinstance(values, list):
            raise ValueError(f"Digitraffic {station['id']}: sensor values are not a list")
        timestamps = []
        measurements = []
        for value in values:
            if not isinstance(value, dict) or not isinstance(value.get("name"), str):
                raise ValueError(f"Digitraffic {station['id']}: invalid sensor value")
            if not value["name"].startswith(("OHITUKSET_", "KESKINOPEUS_")):
                continue
            if not isinstance(value.get("value"), (int, float)) or isinstance(value["value"], bool):
                continue
            timestamp = value.get("timeWindowEnd") or value.get("measuredTime")
            if timestamp:
                timestamp = parse_observation_time(timestamp).isoformat()
                timestamps.append(timestamp)
            direction = next(
                (f"Direction {number}" for number in ("1", "2")
                 if value["name"].endswith(f"SUUNTA{number}")),
                None,
            )
            measurements.append({
                "source": "Digitraffic TMS",
                "temporal_type": "observation",
                "metric": value["name"],
                "value": value["value"],
                "unit": value.get("unit"),
                "direction": direction,
                "measurement_time": timestamp or "",
            })
        properties = feature["properties"]
        properties["measurements"] = measurements
        properties["measurement_status"] = "available" if measurements else "no_values"
        if measurements:
            properties["data_reported"] = True
        if timestamps:
            properties["last_observation"] = max(timestamps)
    return features


def parse_observation_time(value: str, local_zone: ZoneInfo | None = None) -> dt.datetime:
    parsed = dt.datetime.fromisoformat(value.replace("Z", "+00:00"))
    if parsed.tzinfo is None:
        if local_zone is None:
            raise ValueError(f"Observation timestamp has no timezone: {value}")
        first = parsed.replace(tzinfo=local_zone, fold=0)
        second = parsed.replace(tzinfo=local_zone, fold=1)
        if first.utcoffset() != second.utcoffset():
            raise ValueError(f"Ambiguous Helsinki observation time: {value}")
        parsed = first
    return parsed.astimezone(dt.timezone.utc)


def fetch_lam_observation(feature: dict) -> None:
    properties = feature["properties"]
    payload = fetch_json(f"{LAM_URL}getHourById/{properties['id']}?api-version=1.0")
    if not isinstance(payload, list):
        raise ValueError("hourly response is not a list")
    timestamps = []
    measurements = []
    helsinki = ZoneInfo("Europe/Helsinki")
    for direction in payload:
        if (not isinstance(direction, dict) or not isinstance(direction.get("direction"), str)
                or not isinstance(direction.get("data"), list)):
            raise ValueError("invalid directional observations")
        for observation in direction["data"]:
            if not isinstance(observation, dict):
                raise ValueError("invalid traffic observation")
            if (isinstance(observation.get("count"), (int, float))
                    and not isinstance(observation.get("count"), bool)):
                properties["data_reported"] = True
            timestamp = observation.get("time")
            if timestamp:
                timestamp = parse_observation_time(timestamp, helsinki).isoformat()
                timestamps.append(timestamp)
            for key, metric, unit in (
                ("count", "Vehicle count", "vehicles / 5 min"),
                ("speed", "Average speed", "km/h"),
            ):
                value = observation.get(key)
                if value is None:
                    continue
                if (not isinstance(value, (int, float)) or isinstance(value, bool)
                        or not math.isfinite(value)):
                    raise ValueError(f"invalid {key} in traffic observation")
                measurements.append({
                    "source": "Helsinki LAM",
                    "temporal_type": "observation",
                    "metric": metric,
                    "value": value,
                    "unit": unit,
                    "direction": direction["direction"],
                    "measurement_time": timestamp or "",
                })
    properties["measurements"] = measurements
    properties["measurement_status"] = "available" if measurements else "no_values"
    if measurements:
        properties["data_reported"] = True
    if timestamps:
        properties["last_observation"] = max(timestamps)


def fetch_lam(endpoint: str, source: str) -> list[dict]:
    payload = fetch_json(f"{LAM_URL}{endpoint}?api-version=1.0")
    if not isinstance(payload, list):
        raise ValueError(f"{source}: point catalog is not a list")
    features = []
    for item in payload:
        feature = point(source, item["id"], item.get("name"),
                        item["longitude"], item["latitude"],
                        details=f"Classifying: {item.get('classifying')}")
        if in_helsinki_area(feature):
            features.append(feature)
    with ThreadPoolExecutor(max_workers=4) as executor:
        futures = [(feature, executor.submit(fetch_lam_observation, feature)) for feature in features]
        for feature, future in futures:
            try:
                future.result()
            except (OSError, ValueError, KeyError, TypeError) as error:
                feature["properties"]["measurement_status"] = "fetch_failed"
                feature["properties"]["measurement_error"] = str(error)
                print(f"Warning: {source} {feature['properties']['id']} observation check failed: {error}",
                      file=sys.stderr)
    return features


def fetch_lido() -> tuple[list[dict], int, int]:
    features = []
    page = 1
    received = 0
    total = None
    excluded = 0
    outside_area = 0
    while True:
        print(f"LIDO-TIKU: fetching catalog page {page}...", flush=True)
        query = urllib.parse.urlencode({
            "format": "json", "municipality_code": "091", "page": page, "page_size": 1000,
        })
        payload = fetch_json(f"{LIDO_URL}?{query}")
        if not isinstance(payload, dict) or not isinstance(payload.get("count"), int):
            raise ValueError("LIDO-TIKU counter response has no count")
        if total is None:
            total = payload["count"]
        elif total != payload["count"]:
            raise ValueError("LIDO-TIKU catalog changed during pagination; retry")
        result = payload.get("results")
        if not isinstance(result, dict) or not isinstance(result.get("features"), list):
            raise ValueError("LIDO-TIKU counter response has no feature list")
        items = result["features"]
        received += len(items)
        print(f"LIDO-TIKU catalog: {received}/{total} counters received", flush=True)
        for item in items:
            properties = item["properties"]
            if properties["source"] in NON_VEHICLE_LIDO_SOURCES:
                excluded += 1
                continue
            coordinates = item["geometry"]["coordinates"]
            feature = point(
                f"LIDO-TIKU: {properties['source']}", properties["id"],
                properties.get("name"), coordinates[0], coordinates[1],
                f"dataReceived: {properties.get('dataReceived')}",
                properties.get("lastStoredObservation"),
                f"Source ID: {properties.get('sourceId')}",
                bool(properties["lastStoredObservation"]) if "lastStoredObservation" in properties
                else (True if properties.get("dataReceived") is True else None),
            )
            if properties.get("dataReceived") is True:
                feature["properties"]["data_reported"] = True
            if in_helsinki_area(feature):
                features.append(feature)
            else:
                outside_area += 1
        if not payload.get("next"):
            break
        if not items:
            raise ValueError("LIDO-TIKU returned an empty page before the last page")
        page += 1
    if received != total:
        raise ValueError(f"LIDO-TIKU returned {received} of {total} counters")
    total_points = len(features)
    print(f"LIDO-TIKU: fetching observations for {total_points} points (4 concurrent requests)...",
          flush=True)
    with ThreadPoolExecutor(max_workers=4) as executor:
        futures = {
            executor.submit(fetch_lido_observations, feature): feature
            for feature in features
        }
        pending = set(futures)
        completed = 0
        last_report = time.monotonic()
        while pending:
            elapsed = time.monotonic() - last_report
            done, pending = wait(pending, timeout=max(0, PROGRESS_INTERVAL_SECONDS - elapsed),
                                 return_when=FIRST_COMPLETED)
            for future in done:
                properties = futures[future]["properties"]
                try:
                    measurements = future.result()
                except (OSError, ValueError, KeyError, TypeError) as error:
                    properties["measurement_status"] = "fetch_failed"
                    properties["measurement_error"] = str(error)
                    print(f"Warning: {properties['source']} {properties['id']} observation fetch "
                          f"failed: {error}", file=sys.stderr)
                else:
                    properties["measurements"] = measurements
                    properties["measurement_status"] = "available" if measurements else "no_values"
                    if measurements:
                        properties["data_reported"] = True
                completed += 1
            now = time.monotonic()
            if not pending or now - last_report >= PROGRESS_INTERVAL_SECONDS:
                print(f"LIDO-TIKU observations: {completed}/{total_points} points checked",
                      flush=True)
                last_report = now
    return features, excluded, outside_area


def fetch_lido_observations(feature: dict) -> list[dict]:
    properties = feature["properties"]
    query = urllib.parse.urlencode({
        "counter": properties["id"], "format": "json", "measurement_type": "count",
        "order": "-datetime", "page_size": 50,
    })
    payload = fetch_json(f"{LIDO_OBSERVATIONS_URL}?{query}")
    if not isinstance(payload, dict) or not isinstance(payload.get("results"), list):
        raise ValueError("observation response is not a result list")
    observations = [item for item in payload["results"] if isinstance(item, dict)]
    if not observations:
        return []
    latest_time = observations[0].get("datetime")
    measurements = []
    for observation in observations:
        if observation.get("datetime") != latest_time:
            continue
        value = observation.get("value")
        if (not isinstance(value, (int, float)) or isinstance(value, bool)
                or not math.isfinite(value)):
            raise ValueError("latest observation has a non-numeric value")
        measurements.append({
            "source": properties["source"],
            "temporal_type": "observation",
            "metric": observation.get("measurement_type") or "Traffic count",
            "value": value,
            "unit": observation.get("unit"),
            "direction": observation.get("direction"),
            "measurement_time": observation.get("datetime") or "",
            "vehicle_type": observation.get("vehicletype"),
        })
    return measurements


def load_historical(path: Path) -> list[dict]:
    transformer = Transformer.from_crs("EPSG:3879", "EPSG:4326", always_xy=True)
    locations: dict[tuple[str, str, str], dict] = {}
    value_columns = ("ha", "pa", "ka", "ra", "la", "mp", "rv", "autot")
    with path.open(encoding="utf-8-sig", newline="") as stream:
        reader = csv.DictReader(stream, delimiter=";")
        required = {"piste", "nimi", "x_gk25", "y_gk25", "suunta", "aika", "vuosi",
                    *value_columns}
        if not reader.fieldnames or not required.issubset(reader.fieldnames):
            raise ValueError(f"{path}: missing historical CSV columns")
        for row in reader:
            key = row["piste"], row["x_gk25"], row["y_gk25"]
            if not all(key) or not row["vuosi"] or not row["aika"]:
                raise ValueError(f"{path}:{reader.line_num}: missing station, location or year")
            time_value = row["aika"].strip()
            if not time_value.isdigit() or len(time_value) > 4:
                raise ValueError(f"{path}:{reader.line_num}: invalid measurement time")
            time_value = time_value.zfill(4)
            hour, minute = int(time_value[:2]), int(time_value[2:])
            if hour > 23 or minute > 59:
                raise ValueError(f"{path}:{reader.line_num}: invalid measurement time")
            values = {}
            for column in value_columns:
                raw_value = row[column].strip()
                if not raw_value:
                    values[column] = None
                    continue
                try:
                    numeric_value = float(raw_value)
                except ValueError as error:
                    raise ValueError(
                        f"{path}:{reader.line_num}: invalid {column} measurement"
                    ) from error
                if not math.isfinite(numeric_value):
                    raise ValueError(f"{path}:{reader.line_num}: invalid {column} measurement")
                values[column] = int(numeric_value) if numeric_value.is_integer() else numeric_value
            if all(value is None for value in values.values()):
                continue
            if key not in locations:
                lon, lat = transformer.transform(float(key[1]), float(key[2]), errcheck=True)
                locations[key] = {
                    "feature": point("Helsinki historical CSV", key[0], row["nimi"],
                                     lon, lat, status="Historical"),
                    "years": set(),
                }
            locations[key]["years"].add(row["vuosi"])
            locations[key]["feature"]["properties"]["measurements"].append({
                "source": "Helsinki historical CSV",
                "temporal_type": "historical",
                "metric": "Vehicle counts",
                "values": values,
                "unit": "vehicles",
                "interval": "source-defined interval",
                "direction": row["suunta"] or None,
                "measurement_time": f"{row['vuosi']} {hour:02d}:{minute:02d} (local time)",
            })
    if not locations:
        raise ValueError(f"{path}: no historical stations")
    for item in locations.values():
        properties = item["feature"]["properties"]
        properties["details"] = "Source years: " + ", ".join(sorted(item["years"]))
        properties["measurement_status"] = (
            "available" if properties["measurements"] else "no_values"
        )
        properties["data_reported"] = bool(properties["measurements"])
    return [item["feature"] for item in locations.values()]


HTML = """<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width">
<title>Helsinki traffic measurement points</title>
<link rel="stylesheet" href="https://unpkg.com/leaflet@1.9.4/dist/leaflet.css">
<style>
body { margin: 0; font: 14px sans-serif; display: flex; height: 100vh; }
aside { width: 340px; padding: 12px; overflow: auto; box-sizing: border-box; }
#map { flex: 1; } input { width: 95%; padding: 6px; }
li { margin: 6px 0; } button { cursor: pointer; text-align: left; }
.measurements { max-height: 260px; overflow: auto; padding-left: 20px; }
@media (max-width: 700px) { body { flex-direction: column; } aside { width: 100%; height: 38%; } }
</style></head><body>
<aside><h2>Traffic measurement points</h2>
<p>Values are observations returned during export; this page does not refresh data. Historical CSV readings are labeled separately. Sources may overlap.</p>
<input id="search" placeholder="Search name, source or ID">
<label for="freshness">Data availability:</label>
<select id="freshness">
  <option value="all">All points</option>
  <option value="fresh">1. Fresh (up to 15 minutes)</option>
  <option value="recent">2. Recently updated (up to 2 hours)</option>
  <option value="history">3. Recent history (up to 30 days)</option>
  <option value="historical">4. Historical data</option>
  <option value="ultra">4. Historical: ultra stale (2–10 years)</option>
  <option value="none">5. No data reported</option>
  <option value="broken">6. Potentially broken (10+ years)</option>
  <option value="good">Data reported, age unknown *</option>
  <option value="unknown">Unknown</option>
</select>
<p>* Data exists, but its age is unknown. A potentially broken point is not a confirmed fault.</p>
<p id="count"></p><ul id="list"></ul></aside><div id="map"></div>
<script src="https://unpkg.com/leaflet@1.9.4/dist/leaflet.js"></script>
<script>
const data = __DATA__;
const map = L.map("map").setView([60.20, 24.94], 11);
L.tileLayer("https://tile.openstreetmap.org/{z}/{x}/{y}.png", {
  maxZoom: 19, attribution: "&copy; OpenStreetMap contributors"
}).addTo(map);
const colors = ["#0055aa", "#bd3b00", "#007e5a", "#8d2995", "#a27800", "#486400", "#bd1270", "#3b6876", "#705a49"];
const layers = {}, entries = [], bounds = [];
const tierLabels = {
  fresh: "1. Fresh", recent: "2. Recently updated", history: "3. Recent history",
  historical: "4. Historical", ultra: "4. Historical: ultra stale", none: "5. No data reported",
  broken: "6. Potentially broken (10+ years)", good: "Data reported, age unknown *", unknown: "Unknown"
};
function freshness(p, now = Date.now()) {
  if (p.status === "Historical") return "historical";
  if (p.last_observation) {
    const time = Date.parse(p.last_observation);
    if (!Number.isFinite(time) || time > now) return p.data_reported ? "good" : "unknown";
    const age = now - time, day = 86400000, year = 365.2425 * day;
    if (age <= 15 * 60000) return "fresh";
    if (age <= 2 * 3600000) return "recent";
    if (age <= 30 * day) return "history";
    if (age >= 10 * year) return "broken";
    if (age >= 2 * year) return "ultra";
    return "historical";
  }
  if (p.data_reported === true) return "good";
  if (p.data_reported === false) return "none";
  return "unknown";
}
const escapeHtml = value => String(value ?? "").replace(/[&<>"']/g, c =>
  ({"&":"&amp;","<":"&lt;",">":"&gt;",'"':"&quot;","'":"&#39;"})[c]);
function measurementRows(p) {
  const readings = Array.isArray(p.measurements) ? p.measurements : [];
  if (!readings.length) {
    if (p.measurement_status === "fetch_failed")
      return `<p>Measurement lookup failed: ${escapeHtml(p.measurement_error || "unknown error")}</p>`;
    if (p.measurement_status === "no_values")
      return "<p>No measurement values returned for this point.</p>";
    return "<p>Measurement values were not checked.</p>";
  }
  const sorted = readings.slice().sort((a, b) =>
    String(b.measurement_time ?? "").localeCompare(String(a.measurement_time ?? "")));
  const shown = sorted.slice(0, 20);
  const rows = shown.map(m => {
    const values = m.values && typeof m.values === "object"
      ? Object.entries(m.values).map(([key, value]) =>
          `${escapeHtml(key)}: ${value == null ? "not reported" : escapeHtml(value)}`).join(", ")
      : escapeHtml(m.value);
    const kind = m.temporal_type === "historical" ? "Historical" : "API observation";
    const direction = m.direction == null || m.direction === ""
      ? "not supplied" : escapeHtml(m.direction);
    return `<li><b>${kind}: ${escapeHtml(m.metric || "Measurement")}</b> — ${values}` +
      ` ${escapeHtml(m.unit || "Unit not supplied")}` +
      `${m.interval ? ` (${escapeHtml(m.interval)})` : ""}<br>` +
      `Source: ${escapeHtml(m.source || "not supplied")}; ` +
      `Direction: ${direction}; ` +
      `Time: ${escapeHtml(m.measurement_time || "not supplied")}` +
      `${m.vehicle_type ? `; Vehicle type: ${escapeHtml(m.vehicle_type)}` : ""}</li>`;
  }).join("");
  const remainder = readings.length > shown.length
    ? `<p>Showing ${shown.length} of ${readings.length} measurements; all are included in the exported data.</p>`
    : "";
  return `<b>Measurements (${readings.length})</b><ul class="measurements">${rows}</ul>${remainder}`;
}
const sources = [...new Set(data.features.map(f => f.properties.source))].sort();
sources.forEach((source, i) => { layers[source] = L.layerGroup().addTo(map); });
data.features.forEach(feature => {
  const p = feature.properties, [lon, lat] = feature.geometry.coordinates;
  const marker = L.circleMarker([lat, lon], {
    radius: 5, color: colors[sources.indexOf(p.source) % colors.length], fillOpacity: 0.7
  }).addTo(layers[p.source]);
  marker.bindPopup(() => `<b>${escapeHtml(p.name)}</b><br>Source: ${escapeHtml(p.source)}<br>` +
    `ID: ${escapeHtml(p.id)}<br>Status: ${escapeHtml(p.status)}<br>` +
    `Availability: ${escapeHtml(tierLabels[freshness(p)])}<br>` +
    `Last observation: ${escapeHtml(p.last_observation)}<br>${escapeHtml(p.details)}` +
    `<hr>${measurementRows(p)}` +
    `<br>Coordinates: ${lat.toFixed(6)}, ${lon.toFixed(6)}`);
  entries.push({p, marker, lat, lon}); bounds.push([lat, lon]);
});
L.control.layers(null, layers, {collapsed: false}).addTo(map);
if (bounds.length) map.fitBounds(bounds, {padding: [20, 20]});
const list = document.getElementById("list"), search = document.getElementById("search");
const tierFilter = document.getElementById("freshness");
function renderList() {
  const query = search.value.toLowerCase(), fragment = document.createDocumentFragment();
  const selectedTier = tierFilter.value, now = Date.now();
  let count = 0;
  entries.forEach(({p, marker, lat, lon}) => {
    const tier = freshness(p, now), matchesTier = selectedTier === "all" || tier === selectedTier;
    if (matchesTier && !layers[p.source].hasLayer(marker)) layers[p.source].addLayer(marker);
    if (!matchesTier && layers[p.source].hasLayer(marker)) layers[p.source].removeLayer(marker);
    if (!matchesTier || !map.hasLayer(layers[p.source]) ||
        !`${p.name} ${p.source} ${p.id}`.toLowerCase().includes(query)) return;
    count++;
    const li = document.createElement("li"), button = document.createElement("button");
    button.textContent = `${p.name} — ${p.source} (${p.id}) — ${tierLabels[tier]}`;
    button.onclick = () => { map.setView([lat, lon], 16); marker.openPopup(); };
    li.appendChild(button); fragment.appendChild(li);
  });
  list.replaceChildren(fragment);
  document.getElementById("count").textContent = `${count} listed / ${entries.length} total`;
}
search.addEventListener("input", renderList);
tierFilter.addEventListener("change", renderList);
map.on("overlayadd overlayremove", renderList);
setInterval(renderList, 60000);
renderList();
</script></body></html>
"""


def write_outputs(features: list[dict], output_dir: Path) -> None:
    output_dir.mkdir(parents=True, exist_ok=True)
    paths = [output_dir / f"helsinki_traffic_points.{extension}"
             for extension in ("geojson", "csv", "html")]
    existing = [str(path) for path in paths if path.exists()]
    if existing:
        raise FileExistsError("Output already exists; choose an empty --output-dir: " + ", ".join(existing))
    collection = {"type": "FeatureCollection", "features": features}
    encoded = json.dumps(collection, ensure_ascii=False)
    with paths[0].open("x", encoding="utf-8") as stream:
        stream.write(encoded)
    with paths[1].open("x", encoding="utf-8-sig", newline="") as stream:
        writer = csv.writer(stream)
        writer.writerow(["source", "id", "name", "longitude", "latitude",
                         "status", "last_observation", "data_reported", "details",
                         "measurement_status", "measurement_error", "measurements"])
        for feature in features:
            p = feature["properties"]
            writer.writerow([p["source"], p["id"], p["name"],
                             *feature["geometry"]["coordinates"], p["status"],
                             p["last_observation"], p["data_reported"], p["details"],
                             p["measurement_status"], p.get("measurement_error", ""),
                             json.dumps(p["measurements"], ensure_ascii=False)])
    with paths[2].open("x", encoding="utf-8") as stream:
        stream.write(HTML.replace("__DATA__", encoded.replace("</", r"<\/")))


def main() -> int:
    parser = argparse.ArgumentParser(
        description=__doc__,
        epilog="Open helsinki_traffic_points.html in the output directory to view the map. "
               "The exporter also writes CSV and GeoJSON files and will not overwrite them.",
    )
    parser.add_argument(
        "--output-dir", type=Path, default=ROOT / "out" / "helsinki-traffic-points",
        help="output directory (default: %(default)s); choose a new directory for each export",
    )
    parser.add_argument(
        "--historical-csv", type=Path, default=ROOT / "data" / "hki_liikennemaarat.csv",
        help="historical traffic CSV (default: %(default)s)",
    )
    args = parser.parse_args()
    try:
        sources = [
            ("Digitraffic TMS", fetch_tms),
            ("Helsinki LAM", lambda: fetch_lam("getAllPoints", "Helsinki LAM")),
            ("Helsinki LAM Digitraffic catalog",
             lambda: fetch_lam("getAllDigitrafficPoints", "Helsinki LAM: Digitraffic")),
        ]
        features = []
        for label, fetch in sources:
            print(f"{label}: fetching points and observations...", flush=True)
            found = fetch()
            print(f"{label}: {len(found)} points", flush=True)
            features.extend(found)
        lido, excluded, outside_area = fetch_lido()
        print(f"LIDO-TIKU: {len(lido)} points; {excluded} pedestrian/cycle counters and "
              f"{outside_area} outside the Helsinki area excluded", flush=True)
        features.extend(lido)
        print(f"Helsinki historical CSV: loading {args.historical_csv}...", flush=True)
        historical = load_historical(args.historical_csv)
        print(f"Helsinki historical CSV: {len(historical)} station locations", flush=True)
        features.extend(historical)
        print(f"Writing outputs to {args.output_dir.resolve()}...", flush=True)
        write_outputs(features, args.output_dir)
    except (OSError, ValueError, KeyError, IndexError, TypeError) as error:
        print(f"Export failed: {error}", file=sys.stderr)
        return 1
    counts: dict[str, int] = defaultdict(int)
    for feature in features:
        counts[feature["properties"]["source"]] += 1
    for source, count in sorted(counts.items()):
        print(f"  {source}: {count}")
    print(f"Exported {len(features)} records to {args.output_dir.resolve()}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
