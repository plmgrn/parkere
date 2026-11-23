
import requests
import json
import csv
import io
import re
import time
import xml.etree.ElementTree as ET
from pathlib import Path
from urllib.parse import quote

BASE = "http://trafficlights.tampere.fi"
API = BASE + "/api"

OUTPUT = Path("tampere_traffic_download")
OUTPUT.mkdir(exist_ok=True)

HEADERS = {
    "User-Agent": "TampereTrafficDiagnostic/1.0",
    "Accept": "application/json"
}

session = requests.Session()
session.headers.update(HEADERS)

summary = []
metadata = {}
jobs = []
KNOWN_DEVICE = "tre122"
KNOWN_DETECTOR = "a40"


def safe_name(value):
    return re.sub(r"[^a-zA-Z0-9_.-]", "_", str(value))


def request_url(url):
    """Request with retries for temporary server errors."""
    last_error = None

    for attempt in range(3):
        try:
            response = session.get(url, timeout=(15, 60))

            if response.status_code in (429, 502, 503, 504):
                last_error = f"HTTP {response.status_code}"
                time.sleep(2 * (attempt + 1))
                continue

            return response, ""

        except requests.RequestException as exc:
            last_error = str(exc)
            if attempt < 2:
                time.sleep(2 * (attempt + 1))

    return None, last_error


def fetch(url, filename):
    """Download and save the complete response."""
    print("GET", url)

    response, request_error = request_url(url)

    if response is None:
        print("  FAILED:", request_error)
        summary.append([url, "FAILED", "", "", "", "", request_error])
        return None

    status = response.status_code
    content_type = response.headers.get("Content-Type", "")
    body = response.text
    media_type = content_type.split(";", 1)[0].strip().lower()
    content = None

    if "json" in media_type or body.lstrip().startswith(("{", "[")):
        extension = ".json"
        try:
            content = response.json()
            body = json.dumps(content, indent=2, ensure_ascii=False)
        except ValueError:
            pass
    elif "csv" in media_type:
        extension = ".csv"
        content = list(csv.DictReader(io.StringIO(body)))
    elif "xml" in media_type or body.lstrip().startswith("<"):
        extension = ".xml"
        try:
            root = ET.fromstring(body)
            content = [
                element for element in root.iter()
                if element.tag.rsplit("}", 1)[-1] == "siteMeasurements"
            ]
        except ET.ParseError:
            content = None
    else:
        extension = ".txt"

    output_file = OUTPUT / (safe_name(filename) + extension)
    output_file.write_text(body, encoding="utf-8")

    detail = ""
    if isinstance(content, dict) and content.get("errorText"):
        result = "API_ERROR"
        detail = content["errorText"]
    elif status != 200:
        result = "HTTP_ERROR"
    elif isinstance(content, dict) and content.get("results") == []:
        result = "OK_EMPTY"
    elif isinstance(content, list) and not content:
        result = "OK_EMPTY"
    elif content is None:
        result = "INVALID_XML" if extension == ".xml" else "OK_NON_JSON"
    else:
        result = "OK"

    count = ""
    if isinstance(content, dict):
        results = content.get("results")
        if isinstance(results, list):
            count = len(results)
    elif isinstance(content, list):
        count = len(content)

    print(f"  {result} | HTTP {status} | {content_type} | {count} records")
    if detail:
        print(f"  Detail: {detail}")
    print(f"  Saved: {output_file}")

    summary.append([
        url, result, status, content_type, count, len(response.content), detail
    ])

    return content


def discover():
    """Download Swagger and discover public GET operations."""
    print("\n=== 1. DOWNLOADING SWAGGER SPECIFICATION ===")

    spec = fetch(
        API + "/swagger.json",
        "swagger_specification"
    )

    if not isinstance(spec, dict):
        raise RuntimeError("Could not retrieve Swagger specification")

    (OUTPUT / "swagger_specification.json").write_text(
        json.dumps(spec, indent=2, ensure_ascii=False),
        encoding="utf-8"
    )

    paths = spec.get("paths", {})
    base_path = spec.get("basePath", "/api")

    print(f"\nFound {len(paths)} API paths")

    public_gets = []

    for path, methods in paths.items():
        if "/priv/" in path:
            continue

        operation = methods.get("get")

        if operation:
            public_gets.append((path, operation))

    print(f"Found {len(public_gets)} public GET endpoints")

    return public_gets, base_path


def download_metadata(public_gets, base_path):
    """Fetch metadata before constructing device-specific requests."""
    print("\n=== 2. FETCHING ALL METADATA ===")

    for path, operation in public_gets:
        if not path.endswith("/metadata"):
            continue

        name = path.strip("/").replace("/", "_")

        data = fetch(
            BASE + base_path + path,
            "metadata_" + name
        )

        category = path.split("/")[2]
        if isinstance(data, dict):
            records = data.get("results", [])
        elif isinstance(data, list):
            records = data
        else:
            records = []
        if isinstance(records, list):
            metadata[category] = records

    for category, records in metadata.items():
        print(f"{category}: {len(records)} configured detectors")


def build_jobs(public_gets, base_path):
    """Create one request for each applicable device/detector."""
    print("\n=== 3. DISCOVERING DATA REQUESTS ===")

    all_devices = set()

    for records in metadata.values():
        for record in records:
            if isinstance(record, dict) and record.get("device"):
                all_devices.add(record["device"])

    for path, operation in public_gets:
        if path.endswith("/metadata"):
            continue

        if "/priv/" in path:
            continue

        category = path.split("/")[2] if len(path.split("/")) > 2 else ""

        records = metadata.get(category, [])
        pairs = sorted({
            (r["device"], r["detector"])
            for r in records
            if isinstance(r, dict) and r.get("device") and r.get("detector")
        })

        if "{deviceName}" in path and "{detectorName}" in path:
            if category == "trafficAmount" and not pairs:
                pairs = [(KNOWN_DEVICE, KNOWN_DETECTOR)]

            for device, detector in pairs:
                actual = path.replace(
                    "{deviceName}", quote(device, safe="")
                ).replace(
                    "{detectorName}", quote(detector, safe="")
                )
                jobs.append((actual, f"{category}_{device}_{detector}"))

        elif "{deviceName}" in path:
            devices = sorted({
                device for device, detector in pairs
            })

            # Device-state endpoint can use devices from all metadata.
            if category == "deviceState":
                devices = sorted(all_devices or {KNOWN_DEVICE})

            for device in devices:
                actual = path.replace(
                    "{deviceName}", quote(device, safe="")
                )
                jobs.append((actual, f"{category}_{device}"))

        else:
            jobs.append((
                path,
                path.strip("/").replace("/", "_")
            ))

    print(f"Prepared {len(jobs)} data requests")


def download_all(base_path):
    print("\n=== 4. DOWNLOADING ALL AVAILABLE DATA ===")

    seen = set()

    for path, filename in jobs:
        if path in seen:
            continue

        seen.add(path)

        fetch(
            BASE + base_path + path,
            "data_" + filename
        )

        time.sleep(0.2)


def save_report():
    print("\n=== 5. SAVING REPORT ===")

    with open(
        OUTPUT / "api_report.csv",
        "w",
        newline="",
        encoding="utf-8-sig"
    ) as file:
        writer = csv.writer(file)
        writer.writerow([
            "URL",
            "Result",
            "HTTP Status",
            "Content Type",
            "Records",
            "Response Bytes",
            "Error"
        ])
        writer.writerows(summary)

    counts = {}
    for row in summary:
        counts[row[1]] = counts.get(row[1], 0) + 1

    print("\n=== FINAL SUMMARY ===")

    for result, count in counts.items():
        print(f"{result}: {count}")

    print("\nTotal requests:", len(summary))
    print("Output directory:", OUTPUT.resolve())


def main():
    public_gets, base_path = discover()

    download_metadata(public_gets, base_path)

    build_jobs(public_gets, base_path)

    download_all(base_path)

    save_report()

    print("\nDIAGNOSTIC COMPLETE")


if __name__ == "__main__":
    main()
