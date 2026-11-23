#!/usr/bin/env python3
"""
parkere: put Digitraffic TMS stations and Tampere traffic-light measurements on a map.

Fetches all TMS stations, keeps the ones inside a Tampere area, adds the road direction
from the sensor constants, and adds current traffic-light measurements at their matching
Tampere intersection locations. Writes two files:
  tms_stations.geojson   TMS stations and traffic-light intersections; open in geojson.io/QGIS
  tms_map.html           double click, shows the points on an OpenStreetMap background

TMS points show station details, road direction, and current traffic counts for each
direction. Traffic-light points show current detector traffic amounts in their popup.
Detector coordinates are not published by the traffic API, so those markers use the City
of Tampere intersection coordinates.

Reuses HttpClient and BoundingBox from api_demo.py (keep both files in the same folder).

Usage:
  python export_tms_map.py
"""
from __future__ import annotations

import json
import re
import sys
from pathlib import Path

from api_demo import (
    DIGITRAFFIC_HEADERS, TMS_BASE, TAMPERE_WFS, BoundingBox, HttpClient, wfs_features,
)

# =============================================================================
# CONFIG
# =============================================================================

# Wider than the city centre box so the approach roads and bypasses show up too.
TAMPERE_REGION = BoundingBox(23.45, 61.35, 24.15, 61.65)
OUT_DIR = Path("./scripts/tms_map/")
ROAD_DIRECTION_CONSTANT = "Tien_suunta"   # sensor constant: road direction in degrees
TMS_DIRECTIONAL_COUNT_SENSORS = {
    "OHITUKSET_5MIN_LIUKUVA_SUUNTA1": 1,
    "OHITUKSET_5MIN_LIUKUVA_SUUNTA2": 2,
}
TAMPERE_TRAFFIC_API = "http://trafficlights.tampere.fi/api/v1"
TAMPERE_TRAFFIC_HEADERS = {"User-Agent": "parkere/0.1"}
TAMPERE_TRAFFIC_LAYER = "liikenneverkot:liikennevaloliittymat_point_gk24_gsview"


# =============================================================================
# Fetching (talks to the network, returns plain data)
# =============================================================================

def fetch_station_features(http: HttpClient) -> list[dict]:
    """All TMS stations nationwide as GeoJSON features."""
    return http.get(f"{TMS_BASE}/stations", headers=DIGITRAFFIC_HEADERS).json()["features"]


def fetch_road_directions(http: HttpClient) -> dict[int, float]:
    """Map station id -> road direction in degrees (only stations that have the constant)."""
    stations = http.get(f"{TMS_BASE}/stations/sensor-constants", headers=DIGITRAFFIC_HEADERS).json()["stations"]
    directions: dict[int, float] = {}
    for station in stations:
        for constant in station["sensorConstantValues"]:
            if constant["name"] == ROAD_DIRECTION_CONSTANT:
                directions[station["id"]] = constant["value"]
    return directions


def fetch_directional_counts(http: HttpClient, stations: list[dict]) -> dict[int, list[dict]]:
    """Fetch current rolling five-minute vehicle counts by direction for each station."""
    counts = {}
    for station in stations:
        station_id = station["properties"]["id"]
        payload = http.get(
            f"{TMS_BASE}/stations/{station_id}/data", headers=DIGITRAFFIC_HEADERS
        ).json()
        if not isinstance(payload, dict):
            raise ValueError(f"TMS data response for station {station_id} is not an object")
        if "stations" in payload:
            station_data = next(
                (item for item in payload["stations"] if item.get("id") == station_id), None
            )
            if station_data is None:
                raise ValueError(f"TMS data response has no data for station {station_id}")
        else:
            station_data = payload
        sensor_values = station_data.get("sensorValues")
        if not isinstance(sensor_values, list):
            raise ValueError(f"TMS data response for station {station_id} has no sensor values")

        readings = []
        for sensor in sensor_values:
            if not isinstance(sensor, dict):
                raise ValueError(f"TMS data for station {station_id} contains an invalid sensor")
            direction = TMS_DIRECTIONAL_COUNT_SENSORS.get(sensor.get("name"))
            if direction is None or sensor.get("value") is None:
                continue
            value = sensor["value"]
            if isinstance(value, bool) or not isinstance(value, (int, float)):
                raise ValueError(
                    f"TMS direction {direction} count for station {station_id} is non-numeric"
                )
            readings.append({
                "direction": direction,
                "value": value,
                "unit": sensor.get("unit"),
                "timestamp": sensor.get("measuredTime"),
            })
        counts[station_id] = readings
    return counts


def fetch_traffic_amounts(http: HttpClient) -> tuple[list[dict], str | None]:
    """Fetch the currently available detector traffic amounts."""
    payload = http.get(
        f"{TAMPERE_TRAFFIC_API}/trafficAmount", headers=TAMPERE_TRAFFIC_HEADERS
    ).json()
    if not isinstance(payload, dict) or not isinstance(payload.get("results"), list):
        raise ValueError("Tampere traffic-amount response has no results list")

    measurements = []
    for measurement in payload["results"]:
        if not isinstance(measurement, dict):
            raise ValueError("Tampere traffic-amount response contains a non-object result")
        if "trafficAmount" not in measurement:
            continue
        if not isinstance(measurement.get("device"), str) or not isinstance(
            measurement.get("detector"), str
        ):
            raise ValueError("Tampere traffic-amount result has no device or detector name")
        amount = measurement["trafficAmount"]
        if amount is None:
            continue
        if isinstance(amount, bool) or not isinstance(amount, (int, float)):
            raise ValueError("Tampere traffic-amount result has a non-numeric amount")
        measurements.append(measurement)

    metadata = payload.get("meta", {})
    if not isinstance(metadata, dict):
        raise ValueError("Tampere traffic-amount response has invalid metadata")
    unit = metadata.get("unitTrafficAmount")
    return measurements, unit if isinstance(unit, str) else None


# =============================================================================
# Transforming (pure functions, no I/O)
# =============================================================================

def select_in_area(features: list[dict], area: BoundingBox) -> list[dict]:
    """Keep only features whose point lies inside the area."""
    selected = []
    for feature in features:
        coords = (feature.get("geometry") or {}).get("coordinates")
        if coords and area.contains(coords[0], coords[1]):
            selected.append(feature)
    return selected


def to_map_feature(feature: dict, road_directions: dict[int, float],
                   directional_counts: dict[int, list[dict]]) -> dict:
    """Slim a station feature down to what the map needs."""
    props = feature["properties"]
    return {
        "type": "Feature",
        "geometry": {"type": "Point", "coordinates": feature["geometry"]["coordinates"][:2]},
        "properties": {
            "name": props.get("name"),
            "id": props["id"],
            "tmsNumber": props.get("tmsNumber"),
            "status": props.get("collectionStatus"),
            "bearing": props.get("bearing"),                         # from the station list
            "roadDirection": road_directions.get(props["id"]),       # from the sensor constants
            "directionalTraffic": directional_counts.get(props["id"], []),
        },
    }


def normalize_intersection_number(value: object) -> str:
    """Normalize numeric IDs so API IDs such as TRE084 match GIS ID 84."""
    text = str(value).strip()
    return text.zfill(3) if text.isdigit() else text.casefold()


def to_traffic_features(measurements: list[dict], intersections: list[dict],
                        unit: str | None) -> tuple[list[dict], list[str]]:
    """Place live device readings at the matching City of Tampere intersection points."""
    by_number: dict[str, list[dict]] = {}
    for intersection in intersections:
        properties = intersection.get("properties") or {}
        number = properties.get("liva_nro")
        coords = (intersection.get("geometry") or {}).get("coordinates")
        if number is None or not coords or not coords[0]:
            continue
        by_number.setdefault(normalize_intersection_number(number), []).append(intersection)

    measurements_by_device: dict[str, list[dict]] = {}
    for measurement in measurements:
        measurements_by_device.setdefault(measurement["device"], []).append(measurement)

    mapped: dict[tuple[str, tuple[float, float]], dict] = {}
    unmapped = []
    for device, device_measurements in measurements_by_device.items():
        device_numbers = re.findall(r"\d+", device)
        matching_intersections = []
        for number in device_numbers:
            for intersection in by_number.get(normalize_intersection_number(number), []):
                properties = intersection["properties"]
                coords = tuple(intersection["geometry"]["coordinates"][0][:2])
                key = (str(properties["liva_nro"]), coords)
                if all(existing[0] != key for existing in matching_intersections):
                    matching_intersections.append((key, intersection))

        if not matching_intersections:
            unmapped.append(device)
            continue

        shared_across_intersections = len({
            str(intersection["properties"]["liva_nro"])
            for _, intersection in matching_intersections
        }) > 1
        for key, intersection in matching_intersections:
            properties = intersection["properties"]
            coords = intersection["geometry"]["coordinates"][0][:2]
            feature = mapped.setdefault(key, {
                "type": "Feature",
                "geometry": {"type": "Point", "coordinates": coords},
                "properties": {
                    "source": "traffic_light",
                    "name": properties.get("paikka") or f"Intersection {properties['liva_nro']}",
                    "intersectionId": properties["liva_nro"],
                    "devices": [],
                    "measurements": [],
                },
            })
            feature_properties = feature["properties"]
            feature_properties["devices"].append(device)
            feature_properties["measurements"].extend(
                {
                    "device": device,
                    "detector": measurement["detector"],
                    "trafficAmount": measurement["trafficAmount"],
                    "unit": unit,
                    "timestamp": measurement.get("tsPeriodEnd"),
                    "periodSeconds": measurement.get("countPeriod"),
                    "sharedAcrossIntersections": shared_across_intersections,
                }
                for measurement in device_measurements
            )

    features = list(mapped.values())
    for feature in features:
        properties = feature["properties"]
        properties["devices"] = sorted(set(properties["devices"]))
        properties["measurements"].sort(key=lambda item: (item["device"], item["detector"]))
    return features, sorted(unmapped)


# =============================================================================
# Writing (the only functions that touch the disk)
# =============================================================================

HTML_TEMPLATE = """<!doctype html>
<html lang="en"><head><meta charset="utf-8"><title>Traffic measurements, Tampere</title>
<link rel="stylesheet" href="https://unpkg.com/leaflet@1.9.4/dist/leaflet.css">
<style>html,body,#map{height:100%;margin:0} .legend{background:#fff;padding:6px 10px;font:13px sans-serif}</style>
</head><body><div id="map"></div>
<script src="https://unpkg.com/leaflet@1.9.4/dist/leaflet.js"></script>
<script>
const data = __GEOJSON__;
const map = L.map("map");
L.tileLayer("https://tile.openstreetmap.org/{z}/{x}/{y}.png",
  {maxZoom: 19, attribution: "&copy; OpenStreetMap contributors"}).addTo(map);
const tmsLayer = L.layerGroup().addTo(map);
const trafficLayer = L.layerGroup().addTo(map);
L.control.layers(null, {
  "TMS road stations": tmsLayer,
  "Traffic-light intersections": trafficLayer
}).addTo(map);

function escapeHtml(value) {
  return String(value ?? "").replace(/&/g, "&amp;").replace(/</g, "&lt;")
    .replace(/>/g, "&gt;").replace(/"/g, "&quot;").replace(/'/g, "&#39;");
}

// Point 150 m away from (lat, lon) along a compass bearing (degrees), flat-earth approximation.
function offset(lat, lon, bearing, meters) {
  const rad = bearing * Math.PI / 180;
  const dLat = meters * Math.cos(rad) / 111320;
  const dLon = meters * Math.sin(rad) / (111320 * Math.cos(lat * Math.PI / 180));
  return [lat + dLat, lon + dLon];
}

const bounds = [];
for (const f of data.features) {
  const [lon, lat] = f.geometry.coordinates, p = f.properties;
  bounds.push([lat, lon]);
  if (p.source === "traffic_light") {
    const readings = p.measurements.map(m =>
      `<li>${escapeHtml(m.detector)}: ${escapeHtml(m.trafficAmount)} ${escapeHtml(m.unit || "")}` +
      `${m.timestamp ? ` (${escapeHtml(m.timestamp)})` : ""}</li>`
    ).join("");
    const sharedNote = p.measurements.some(m => m.sharedAcrossIntersections)
      ? "<br><i>Readings cover multiple mapped intersections.</i>" : "";
    L.circleMarker([lat, lon], {
      radius: 7, color: "#1769aa", fillColor: "#42a5f5", fillOpacity: 0.9
    }).bindPopup(`<b>${escapeHtml(p.name)}</b><br>Intersection ${escapeHtml(p.intersectionId)}` +
                 `<br>device(s): ${escapeHtml(p.devices.join(", "))}` +
                 `<br>${p.measurements.length} detector readings${sharedNote}<ul>${readings}</ul>`)
      .bindTooltip(p.name).addTo(trafficLayer);
    continue;
  }
  const active = p.status === "GATHERING";
  const directionalTraffic = (p.directionalTraffic || []).map(m =>
    `<li>Direction ${escapeHtml(m.direction)}: ${escapeHtml(m.value)} ${escapeHtml(m.unit || "")}` +
    `${m.timestamp ? ` (${escapeHtml(m.timestamp)})` : ""}</li>`
  ).join("");
  const directionalTrafficPopup = directionalTraffic
    ? `<br><b>Traffic by direction (5-min rolling)</b><ul>${directionalTraffic}</ul>`
    : "<br>No current directional count data";
  L.circleMarker([lat, lon], {radius: 7, color: active ? "#1b7f3b" : "#999", fillOpacity: 0.8})
    .bindPopup(`<b>${escapeHtml(p.name)}</b><br>id ${p.id}, tms ${p.tmsNumber}<br>status: ${p.status}` +
               `<br>bearing: ${p.bearing}<br>road direction: ${p.roadDirection}` +
               directionalTrafficPopup)
    .bindTooltip(p.name).addTo(tmsLayer);
  // Short line along the road direction (falls back to the station bearing).
  const dir = p.roadDirection ?? p.bearing;
  if (dir !== null && dir !== undefined) {
    L.polyline([[lat, lon], offset(lat, lon, dir, 150)], {color: "#d62728", weight: 3})
      .addTo(tmsLayer);
  }
}
if (bounds.length) map.fitBounds(bounds);
else map.setView([61.5, 23.75], 12);
const legend = L.control({position: "bottomleft"});
legend.onAdd = () => { const d = L.DomUtil.create("div", "legend");
  d.innerHTML = "green = TMS collecting, grey = not<br>blue = traffic-light intersection<br>" +
                "red line = TMS road direction"; return d; };
legend.addTo(map);
</script></body></html>
"""


def write_geojson(features: list[dict], path: Path) -> None:
    collection = {"type": "FeatureCollection", "features": features}
    path.write_text(json.dumps(collection, ensure_ascii=False, indent=1), encoding="utf-8")


def write_map(features: list[dict], path: Path) -> None:
    """One self-contained HTML file: the GeoJSON is embedded, no server needed."""
    collection = json.dumps({"type": "FeatureCollection", "features": features}, ensure_ascii=False)
    collection = collection.replace("</", "<\\/")   # keep the data from closing the script tag
    path.write_text(HTML_TEMPLATE.replace("__GEOJSON__", collection), encoding="utf-8")


# =============================================================================
# Main
# =============================================================================

def main() -> int:
    http = HttpClient()
    stations = select_in_area(fetch_station_features(http), TAMPERE_REGION)
    directions = fetch_road_directions(http)
    directional_counts = fetch_directional_counts(http, stations)
    tms_features = [to_map_feature(s, directions, directional_counts) for s in stations]
    measurements, unit = fetch_traffic_amounts(http)
    intersections = wfs_features(http, TAMPERE_WFS, TAMPERE_TRAFFIC_LAYER, TAMPERE_REGION)
    traffic_features, unmapped = to_traffic_features(measurements, intersections, unit)
    features = tms_features + traffic_features

    write_geojson(features, OUT_DIR / "tms_stations.geojson")
    write_map(features, OUT_DIR / "tms_map.html")

    missing = sum(1 for f in tms_features if f["properties"]["roadDirection"] is None)
    print(f"{len(tms_features)} TMS stations in the area, {missing} without a road direction")
    if unmapped:
        unmapped_devices = set(unmapped)
        unmapped_readings = sum(
            1 for measurement in measurements if measurement["device"] in unmapped_devices
        )
        print(f"Warning: no matching intersection location for {len(unmapped)} device(s): "
              f"{', '.join(unmapped)} ({unmapped_readings} readings)")
    else:
        unmapped_readings = 0
    print(f"{len(measurements) - unmapped_readings} traffic-amount readings represented at "
          f"{len(traffic_features)} mapped intersections")
    if traffic_features:
        print("Note: a device serving multiple intersections is shown at each linked location.")
    print("wrote tms_stations.geojson and tms_map.html")
    return 0


if __name__ == "__main__":
    sys.exit(main())
