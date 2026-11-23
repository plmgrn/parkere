#!/usr/bin/env python3
"""
parkere: API demo.

Calls every data source once, prints whether it works, how long it took, a few
facts about the answer and one trimmed sample record. Nothing is written to disk.

Dependencies: requests (everything else is the standard library).

Usage:
  python api_demo.py                       # run all probes
  python api_demo.py --list                # list probe names
  python api_demo.py --only tms_live,holidays

Design in short:
  BoundingBox     the area of interest (value object)
  HttpClient      the only place that knows about `requests` (retries, timeout, errors)
  Probe           one data source = one small class with a run() method
  run_probe       turns a probe into an Outcome, never lets one source crash the run
  ConsolePrinter  the only place that prints
  build_probes    the registry: adding a source means one class and one line here
"""
from __future__ import annotations

import argparse
import csv
import io
import json
import math
import sys
import time
import xml.etree.ElementTree as ET
from abc import ABC, abstractmethod
from collections import Counter
from dataclasses import dataclass, field
from datetime import date, datetime, timezone
from typing import Any, Iterator

import requests
from requests.adapters import HTTPAdapter
from urllib3.util.retry import Retry

# =============================================================================
# CONFIG
# =============================================================================

SAMPLE_CHARS = 700                       # max characters of the sample record shown per probe
DIGITRAFFIC_HEADERS = {"Digitraffic-User": "parkere/0.1"}   # Digitraffic and Fintraffic ask for this
TMS_BASE = "https://tie.digitraffic.fi/api/tms/v1"
FINTRAFFIC_BASE = "https://parking.fintraffic.fi/api/v1"
TAMPERE_WFS = "https://geodata.tampere.fi/geoserver/ows"
TAMPERE_PARKING_LAYER = "liikennealueet:pysakointi_pysakointipaikat_polygon_gk24"
STATFI_WFS = "https://geo.stat.fi/geoserver/vaestoruutu/wfs"
STATFI_GRID_LAYER = "vaestoruutu:vaki2025_1km"   # one layer per year, bump when a new year appears
OVERPASS_URL = "https://overpass-api.de/api/interpreter"
FINNPARK_URL = "http://parkingdata.finnpark.fi:8080/Datex2/OpenData"   # last known URL, timed out in the previous run
HOLIDAY_URL = "https://date.nager.at/api/v3/PublicHolidays/{year}/FI"
HISTORY_FIRST_YEAR = 2010                # first year probed for raw TMS history files
HISTORY_DEMO_DAY = date(2025, 3, 5)      # a Wednesday, used for the one full-day download

# Raw TMS CSV layout, inferred from the previous run (directions came out as 1 and 2,
# faulty share as 0.0 to 0.6 %). Verify against the Digitraffic docs before relying on it.
COL_HOUR, COL_DIRECTION, COL_FAULTY = 3, 9, 12


# =============================================================================
# Value objects and small pure helpers
# =============================================================================

@dataclass(frozen=True)
class BoundingBox:
    """Area of interest in WGS84 degrees."""
    min_lon: float
    min_lat: float
    max_lon: float
    max_lat: float

    @property
    def center(self) -> tuple[float, float]:
        return (self.min_lon + self.max_lon) / 2, (self.min_lat + self.max_lat) / 2

    def contains(self, lon: float, lat: float) -> bool:
        return self.min_lon <= lon <= self.max_lon and self.min_lat <= lat <= self.max_lat

    def distance_km(self, lon: float, lat: float) -> float:
        """Distance from the centre. Equirectangular approximation, plenty for a demo."""
        c_lon, c_lat = self.center
        dx = math.radians(lon - c_lon) * math.cos(math.radians(c_lat))
        dy = math.radians(lat - c_lat)
        return 6371.0 * math.hypot(dx, dy)

    def as_wfs(self) -> str:
        """WFS 1.0.0 order: lon,lat pairs, then the CRS."""
        return f"{self.min_lon},{self.min_lat},{self.max_lon},{self.max_lat},EPSG:4326"

    def as_overpass(self) -> str:
        """Overpass order: south,west,north,east."""
        return f"{self.min_lat},{self.min_lon},{self.max_lat},{self.max_lon}"


TAMPERE_CENTRE = BoundingBox(23.735, 61.490, 23.800, 61.510)


def iter_points(coords: Any) -> Iterator[tuple[float, float]]:
    """Yield (lon, lat) from any nested GeoJSON coordinates (Point, Polygon, ...)."""
    if isinstance(coords, (list, tuple)) and coords:
        if isinstance(coords[0], (int, float)):
            yield float(coords[0]), float(coords[1])
        else:
            for part in coords:
                yield from iter_points(part)


def touches(area: BoundingBox, geometry: dict | None) -> bool:
    """True if any vertex of the geometry lies inside the area (fine for small polygons)."""
    coords = (geometry or {}).get("coordinates")
    return any(area.contains(lon, lat) for lon, lat in iter_points(coords))


def age_seconds(iso_timestamp: str) -> float:
    """Seconds since an ISO-8601 timestamp (accepts the trailing 'Z')."""
    parsed = datetime.fromisoformat(iso_timestamp.replace("Z", "+00:00"))
    return (datetime.now(timezone.utc) - parsed).total_seconds()


def local_name(tag: str) -> str:
    """Strip the XML namespace: '{ns}parkingFacility' -> 'parkingFacility'."""
    return tag.rsplit("}", 1)[-1]


# =============================================================================
# HTTP (single responsibility: talk to the network and translate failures)
# =============================================================================

class ApiError(Exception):
    """Anything that stops us from getting a usable response."""


@dataclass(frozen=True)
class HttpResponse:
    url: str
    status: int
    body: bytes
    elapsed_s: float

    def text(self) -> str:
        return self.body.decode("utf-8", errors="replace")

    def json(self) -> Any:
        return json.loads(self.body.decode("utf-8-sig"))


class HttpClient:
    """Thin wrapper over requests: timeouts, retries, one error type."""

    def __init__(self, timeout: tuple[float, float] = (10, 60), retries: int = 2) -> None:
        retry = Retry(total=retries, backoff_factor=1.5, status_forcelist=(429, 500, 502, 503, 504),
                      allowed_methods=frozenset(["GET", "POST"]), raise_on_status=False)
        self._session = requests.Session()
        self._session.mount("https://", HTTPAdapter(max_retries=retry))
        self._session.mount("http://", HTTPAdapter(max_retries=retry))
        self._session.headers["User-Agent"] = "parkere-demo/0.1"
        self._timeout = timeout

    def request(self, method: str, url: str, *, params: dict | None = None, data: dict | None = None,
                headers: dict | None = None, strict: bool = True) -> HttpResponse:
        """strict=False returns non-2xx responses instead of raising (used to inspect status codes)."""
        started = time.perf_counter()
        try:
            raw = self._session.request(method, url, params=params, data=data,
                                        headers=headers, timeout=self._timeout)
        except requests.RequestException as exc:
            raise ApiError(f"{type(exc).__name__}: {exc}") from exc
        if strict and not 200 <= raw.status_code < 300:
            raise ApiError(f"HTTP {raw.status_code} from {raw.url}")
        return HttpResponse(raw.url, raw.status_code, raw.content, time.perf_counter() - started)

    def get(self, url: str, **kwargs: Any) -> HttpResponse:
        return self.request("GET", url, **kwargs)

    def post(self, url: str, **kwargs: Any) -> HttpResponse:
        return self.request("POST", url, **kwargs)


def wfs_features(http: HttpClient, url: str, layer: str, area: BoundingBox,
                 max_features: int = 5000) -> list[dict]:
    """GetFeature as GeoJSON for the area. WFS 1.0.0 keeps the axis order lon,lat."""
    params = {"service": "WFS", "version": "1.0.0", "request": "GetFeature", "typeName": layer,
              "outputFormat": "application/json", "srsName": "EPSG:4326",
              "bbox": area.as_wfs(), "maxFeatures": max_features}
    response = http.get(url, params=params)
    if response.body[:1] == b"<":   # GeoServer reports errors as XML with HTTP 200
        raise ApiError(f"WFS exception: {response.text()[:200]}")
    return response.json()["features"]


def overpass(http: HttpClient, query: str) -> list[dict]:
    """Run an Overpass query and return its elements."""
    return http.post(OVERPASS_URL, data={"data": query}).json()["elements"]


# =============================================================================
# Probe contract
# =============================================================================

@dataclass
class ProbeResult:
    """What a probe learned: readable facts plus one example record."""
    facts: list[str] = field(default_factory=list)
    sample: Any = None


class Probe(ABC):
    """One data source. Subclasses only fetch and describe, they never print."""
    name: str = ""
    title: str = ""

    @abstractmethod
    def run(self, http: HttpClient) -> ProbeResult:
        ...


# =============================================================================
# Digitraffic TMS (road traffic measurement stations)
# =============================================================================

@dataclass(frozen=True)
class TmsStation:
    id: int
    tms_number: int           # the number used in raw history file names
    name: str
    distance_km: float        # from the centre of the area
    collecting: bool          # collectionStatus == GATHERING
    properties: dict


class TmsCatalogue:
    """Lists TMS stations once and answers 'which are nearest'. Shared by two probes."""

    def __init__(self, area: BoundingBox) -> None:
        self._area = area
        self._stations: list[TmsStation] | None = None   # filled on first use, then reused

    def nearest(self, http: HttpClient, count: int) -> list[TmsStation]:
        if self._stations is None:
            self._stations = self._load(http)
        active = [s for s in self._stations if s.collecting]
        return sorted(active, key=lambda s: s.distance_km)[:count]

    def _load(self, http: HttpClient) -> list[TmsStation]:
        features = http.get(f"{TMS_BASE}/stations", headers=DIGITRAFFIC_HEADERS).json()["features"]
        stations = []
        for feature in features:
            coords = (feature.get("geometry") or {}).get("coordinates")
            if not coords:
                continue
            props = feature["properties"]
            stations.append(TmsStation(
                id=props["id"], tms_number=props["tmsNumber"], name=props.get("name", ""),
                distance_km=self._area.distance_km(coords[0], coords[1]),
                collecting=props.get("collectionStatus") == "GATHERING", properties=props))
        return stations


class TmsLiveProbe(Probe):
    name, title = "tms_live", "Digitraffic TMS: live 5 minute counts and speeds"
    SENSORS = ("OHITUKSET_5MIN_LIUKUVA_SUUNTA1", "OHITUKSET_5MIN_LIUKUVA_SUUNTA2",
               "KESKINOPEUS_5MIN_LIUKUVA_SUUNTA1", "KESKINOPEUS_5MIN_LIUKUVA_SUUNTA2")

    def __init__(self, catalogue: TmsCatalogue, station_count: int = 3) -> None:
        self._catalogue, self._count = catalogue, station_count

    def run(self, http: HttpClient) -> ProbeResult:
        result = ProbeResult()
        for station in self._catalogue.nearest(http, self._count):
            values = self._sensor_values(http, station)
            wanted = [values[n] for n in self.SENSORS if n in values]
            readings = ", ".join(f"{v['name'].replace('_5MIN_LIUKUVA_', ' ')}={v['value']:g} {v['unit']}"
                                 for v in wanted) or "no sensor values"
            freshest = min((age_seconds(v["measuredTime"]) for v in wanted), default=math.nan)
            result.facts.append(f"{station.name} (id {station.id}, {station.distance_km:.1f} km away): "
                                f"{readings}; newest value {freshest:.0f} s old")
            result.sample = result.sample or {"station": station.properties, "sensors": wanted[:2]}
        return result

    @staticmethod
    def _sensor_values(http: HttpClient, station: TmsStation) -> dict[str, dict]:
        payload = http.get(f"{TMS_BASE}/stations/{station.id}/data", headers=DIGITRAFFIC_HEADERS).json()
        if "stations" in payload:               # bulk shape, tolerate it
            payload = payload["stations"][0]
        return {v["name"]: v for v in payload["sensorValues"]}


def raw_history_url(tms_number: int, day: date) -> str:
    """Raw per-vehicle CSV of one station and day: lamraw_<tms>_<yy>_<day of year>.csv."""
    return f"{TMS_BASE}/history/raw/lamraw_{tms_number}_{day.year % 100}_{day.timetuple().tm_yday}.csv"


class TmsHistoryProbe(Probe):
    name, title = "tms_history", "Digitraffic TMS: raw history availability and one day of data"

    def __init__(self, catalogue: TmsCatalogue) -> None:
        self._catalogue = catalogue

    def run(self, http: HttpClient) -> ProbeResult:
        station = self._catalogue.nearest(http, 1)[0]
        result = ProbeResult()
        result.facts.append(f"station {station.name} (tms {station.tms_number}), "
                            f"same calendar day in each year, HTTP status per year:")
        result.facts.append(self._availability(http, station))
        result.facts.extend(self._day_summary(http, station, result))
        return result

    @staticmethod
    def _availability(http: HttpClient, station: TmsStation) -> str:
        """Ask for the first 256 bytes of one file per year and report the status codes."""
        statuses = []
        for year in range(HISTORY_FIRST_YEAR, date.today().year + 1):
            url = raw_history_url(station.tms_number, HISTORY_DEMO_DAY.replace(year=year))
            try:
                code = http.get(url, headers={**DIGITRAFFIC_HEADERS, "Range": "bytes=0-255"},
                                strict=False).status
            except ApiError:
                code = "ERR"
            statuses.append(f"{year}:{code}")
        return " ".join(statuses)

    @staticmethod
    def _day_summary(http: HttpClient, station: TmsStation, result: ProbeResult) -> list[str]:
        url = raw_history_url(station.tms_number, HISTORY_DEMO_DAY)
        rows = [r for r in csv.reader(io.StringIO(http.get(url, headers=DIGITRAFFIC_HEADERS).text()),
                                      delimiter=";") if len(r) > COL_FAULTY]
        if not rows:
            raise ValueError(f"{url} has no parsable rows")
        valid = [r for r in rows if r[COL_FAULTY].strip() == "0"]
        per_hour = Counter(int(r[COL_HOUR]) for r in valid)
        per_direction = Counter(r[COL_DIRECTION] for r in valid)
        busiest_hour, busiest_count = per_hour.most_common(1)[0]
        result.sample = {"raw_rows": [";".join(r) for r in rows[:3]]}
        return [f"{HISTORY_DEMO_DAY}: {len(rows)} vehicle rows, {100 * (1 - len(valid) / len(rows)):.1f} % flagged faulty",
                f"vehicles per direction: {dict(per_direction)}, busiest hour {busiest_hour}:00 with {busiest_count}"]


# =============================================================================
# Tampere parking areas (WFS) and Statistics Finland grid (WFS)
# =============================================================================

class TampereParkingProbe(Probe):
    name, title = "tampere_parking", "City of Tampere WFS: parking places and rules"

    def __init__(self, area: BoundingBox) -> None:
        self._area = area

    def run(self, http: HttpClient) -> ProbeResult:
        features = wfs_features(http, TAMPERE_WFS, TAMPERE_PARKING_LAYER, self._area)
        props = [f["properties"] for f in features]
        spaces_by_type: Counter = Counter()
        for p in props:
            spaces_by_type[p.get("kohteen_tyyppi")] += p.get("paikkamaara") or 0
        paid = [p for p in props if p.get("rajoitustyyppi") == "maksullinen pysäköinti"]
        result = ProbeResult(facts=[
            f"{len(features)} parking polygons, {sum(spaces_by_type.values())} spaces in total",
            f"spaces by type: {dict(spaces_by_type)}",
            f"{len(paid)} polygons are paid parking (opening hours, max stay and zone are attributes)",
        ])
        sample = next(iter(paid), props[0] if props else None)
        result.sample = {k: v for k, v in (sample or {}).items() if v is not None}
        return result


class StatFiGridProbe(Probe):
    name, title = "statfi_grid", "Statistics Finland: 1 km population grid"

    def __init__(self, area: BoundingBox) -> None:
        self._area = area

    def run(self, http: HttpClient) -> ProbeResult:
        cells = [f["properties"] for f in wfs_features(http, STATFI_WFS, STATFI_GRID_LAYER, self._area)]
        residents = sum(c["vaesto"] for c in cells)
        return ProbeResult(
            facts=[f"{len(cells)} grid cells touch the area, {residents} residents in those cells "
                   f"(an overestimate, the cells are larger than the area)"],
            sample=cells[0] if cells else None)


# =============================================================================
# Live occupancy candidates: Fintraffic Parking and Finnpark DATEX II
# =============================================================================

class FintrafficProbe(Probe):
    name, title = "fintraffic", "Fintraffic Parking (Liipi): facilities, hubs, live utilization"

    def __init__(self, area: BoundingBox) -> None:
        self._area = area

    def run(self, http: HttpClient) -> ProbeResult:
        facilities = {f["id"]: f for f in self._get_list(http, "facilities", {"limit": -1})}
        hubs = self._get_list(http, "hubs")
        utilizations = http.get(f"{FINTRAFFIC_BASE}/utilizations", headers=DIGITRAFFIC_HEADERS).json()

        hubs_here = [h for h in hubs if touches(self._area, h["location"])]
        ids_here = {i for i, f in facilities.items() if touches(self._area, f["location"])}
        ids_here |= {i for h in hubs_here for i in h["facilityIds"]}   # hubs list facilities that may not be located inside

        result = ProbeResult(facts=[
            f"{len(facilities)} facilities and {len(hubs)} hubs nationwide, "
            f"{len(utilizations)} live utilization rows nationwide",
            f"hubs in area: {[h['name']['fi'] for h in hubs_here]}; facility ids in area: {sorted(ids_here)}"])
        live = {u["facilityId"]: u for u in utilizations}
        for fid in sorted(ids_here):
            result.facts.append(self._describe(fid, facilities.get(fid), live.get(fid)))
        result.sample = next((u for u in utilizations if u["facilityId"] in ids_here), utilizations[0])
        return result

    @staticmethod
    def _get_list(http: HttpClient, endpoint: str, params: dict | None = None) -> list[dict]:
        return http.get(f"{FINTRAFFIC_BASE}/{endpoint}", params=params,
                        headers=DIGITRAFFIC_HEADERS).json()["results"]

    @staticmethod
    def _describe(fid: int, facility: dict | None, utilization: dict | None) -> str:
        if facility is None:
            return f"facility {fid}: listed by a hub but missing from /facilities"
        name = facility["name"]["fi"]
        capacity = facility.get("builtCapacity")
        live = (f"{utilization['spacesAvailable']}/{utilization['capacity']} free, "
                f"{age_seconds(utilization['timestamp']) / 3600:.1f} h old") if utilization else "no live row"
        return f"facility {fid} {name}: {facility['type']}, {facility['status']}, capacity {capacity}, {live}"


class FinnparkProbe(Probe):
    name, title = "finnpark", "Finnpark DATEX II: live car park status (Tampere)"

    def run(self, http: HttpClient) -> ProbeResult:
        response = http.get(FINNPARK_URL)
        root = ET.fromstring(response.body)
        tags = Counter(local_name(e.tag) for e in root.iter())
        return ProbeResult(
            facts=[f"root element {local_name(root.tag)}, {tags['parkingFacility']} parkingFacility "
                   f"and {tags['parkingFacilityStatus']} parkingFacilityStatus elements"],
            sample=response.text()[:SAMPLE_CHARS])


# =============================================================================
# OpenStreetMap (Overpass)
# =============================================================================

class OsmParkingAreasProbe(Probe):
    name, title = "osm_areas", "OpenStreetMap: amenity=parking"

    def __init__(self, area: BoundingBox) -> None:
        self._area = area

    def run(self, http: HttpClient) -> ProbeResult:
        elements = overpass(http, f'[out:json][timeout:60];nwr["amenity"="parking"]({self._area.as_overpass()});out tags center;')
        tags = [e.get("tags", {}) for e in elements]
        with_capacity = [e for e in elements if "capacity" in e.get("tags", {})]
        return ProbeResult(
            facts=[f"{len(elements)} elements, {len(with_capacity)} with a capacity tag",
                   f"parking= values: {dict(Counter(t.get('parking', '(none)') for t in tags))}",
                   f"access= values: {dict(Counter(t.get('access', '(none)') for t in tags))}"],
            sample=next(iter(with_capacity), elements[0] if elements else None))


class OsmStreetParkingProbe(Probe):
    name, title = "osm_street", "OpenStreetMap: street parking lanes and micro-mapped spaces"
    LANE_KEY = '~"^parking(:lane)?:(left|right|both)"~"."'   # current and deprecated tagging scheme

    def __init__(self, area: BoundingBox) -> None:
        self._area = area

    def run(self, http: HttpClient) -> ProbeResult:
        bbox = self._area.as_overpass()
        ways = overpass(http, f'[out:json][timeout:60];way["highway"][{self.LANE_KEY}]({bbox});out tags;')
        counted = overpass(http, f'[out:json][timeout:60];nwr["amenity"="parking_space"]({bbox});out count;')
        oriented = [w for w in ways if any(k.endswith(":orientation") for k in w.get("tags", {}))]
        return ProbeResult(
            facts=[f"{len(ways)} street ways carry parking lane tags, {len(oriented)} with an orientation",
                   f"{counted[0]['tags']['total']} amenity=parking_space elements (single mapped spaces)"],
            sample=next(iter(ways), None))


# =============================================================================
# Public holidays
# =============================================================================

class HolidayProbe(Probe):
    name, title = "holidays", "Nager.Date: Finnish public holidays"

    def run(self, http: HttpClient) -> ProbeResult:
        today = date.today()
        holidays = http.get(HOLIDAY_URL.format(year=today.year)).json()
        upcoming = [h for h in holidays if date.fromisoformat(h["date"]) >= today][:3]
        return ProbeResult(
            facts=[f"{len(holidays)} public holidays in {today.year}",
                   "next: " + ", ".join(f"{h['date']} {h['localName']}" for h in upcoming)],
            sample=upcoming[0] if upcoming else holidays[0])


# =============================================================================
# Running and presenting
# =============================================================================

@dataclass
class Outcome:
    probe: Probe
    result: ProbeResult | None
    error: str | None
    elapsed_s: float

    @property
    def ok(self) -> bool:
        return self.error is None


def run_probe(probe: Probe, http: HttpClient) -> Outcome:
    """Run one probe. A failing source becomes an Outcome, it never stops the others."""
    started = time.perf_counter()
    result, error = None, None
    try:
        result = probe.run(http)
    except ApiError as exc:
        error = str(exc)
    except (KeyError, IndexError, TypeError, ValueError, ET.ParseError) as exc:
        error = f"unexpected response shape: {type(exc).__name__}: {exc}"   # JSONDecodeError is a ValueError
    return Outcome(probe, result, error, time.perf_counter() - started)


class ConsolePrinter:
    """The only class that prints."""

    def show(self, outcome: Outcome) -> None:
        mark = "OK  " if outcome.ok else "FAIL"
        print(f"\n[{mark}] {outcome.probe.title}  ({outcome.elapsed_s:.1f} s)")
        if outcome.error:
            print(f"  {outcome.error}")
            return
        for fact in outcome.result.facts:
            print(f"  - {fact}")
        if outcome.result.sample is not None:
            print("  sample:")
            print(self._indent(self._trim(outcome.result.sample)))

    def summary(self, outcomes: list[Outcome]) -> None:
        print("\n=== SUMMARY ===")
        for o in outcomes:
            print(f"{'OK  ' if o.ok else 'FAIL'}  {o.probe.name:<16} {o.elapsed_s:5.1f} s")

    @staticmethod
    def _trim(sample: Any) -> str:
        text = sample if isinstance(sample, str) else json.dumps(sample, ensure_ascii=False, indent=1, default=str)
        return text if len(text) <= SAMPLE_CHARS else text[:SAMPLE_CHARS] + "\n... (trimmed)"

    @staticmethod
    def _indent(text: str) -> str:
        return "\n".join("    " + line for line in text.splitlines())


def build_probes(area: BoundingBox) -> list[Probe]:
    """The registry. Add a data source by writing a Probe class and listing it here."""
    catalogue = TmsCatalogue(area)   # shared, so the station list is downloaded only once
    return [
        TmsLiveProbe(catalogue),
        TmsHistoryProbe(catalogue),
        TampereParkingProbe(area),
        FintrafficProbe(area),
        FinnparkProbe(),
        OsmParkingAreasProbe(area),
        OsmStreetParkingProbe(area),
        StatFiGridProbe(area),
        HolidayProbe(),
    ]


def main() -> int:
    parser = argparse.ArgumentParser(description="Demo of the parkere data sources.")
    parser.add_argument("--only", default="", help="comma separated probe names")
    parser.add_argument("--list", action="store_true", help="list probe names and exit")
    args = parser.parse_args()

    if hasattr(sys.stdout, "reconfigure"):          # Finnish letters on a Windows console
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")

    probes = build_probes(TAMPERE_CENTRE)
    if args.list:
        print("\n".join(f"{p.name:<16} {p.title}" for p in probes))
        return 0

    wanted = {n.strip() for n in args.only.split(",") if n.strip()}
    unknown = wanted - {p.name for p in probes}
    if unknown:
        parser.error(f"unknown probe(s): {', '.join(sorted(unknown))}")

    http, printer, outcomes = HttpClient(), ConsolePrinter(), []
    for probe in probes:
        if wanted and probe.name not in wanted:
            continue
        outcome = run_probe(probe, http)
        printer.show(outcome)
        outcomes.append(outcome)
    printer.summary(outcomes)
    return 0 if all(o.ok for o in outcomes) else 1


if __name__ == "__main__":
    sys.exit(main())
