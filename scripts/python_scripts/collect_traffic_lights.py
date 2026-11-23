#!/usr/bin/env python3
"""
Gather raw Tampere traffic light API data into an append-only archive.

Retrieval only: bodies are stored verbatim (no parsing, no schema assumptions),
so the archive stays valid even if the API format changes. Parsing belongs to
a later stage that reads the archive.

Usage:
  python scripts/collect_traffic_lights.py --probe                 # check configured API routes
  python scripts/collect_traffic_lights.py                         # one pass over all endpoints
  python scripts/collect_traffic_lights.py --duration-minutes 50 --interval-seconds 60
"""
from __future__ import annotations

import argparse
import datetime as dt
import gzip
import hashlib
import json
import logging
import sys
import time
import urllib.error
import urllib.request
from collections import Counter
from dataclasses import dataclass
from pathlib import Path
from typing import Callable, Protocol
from urllib.parse import urljoin

# ------------------------------------------------------------------ config

USER_AGENT = "parkere-collector/0.1"   # identify ourselves to the API owner, add a contact if you like
HTTP_TIMEOUT_S = 30.0                  # per request
HTTP_RETRIES = 2                       # attempts per endpoint and cycle
HTTP_BACKOFF_S = 2.0                   # wait grows linearly per attempt
DEFAULT_CONFIG = "config/traffic_lights.json"
DEFAULT_OUT_DIR = "data"               # archive goes to <out>/traffic_lights

log = logging.getLogger("collector")


# ------------------------------------------------------------------ data types

@dataclass(frozen=True)
class Endpoint:
    """One URL to poll. `once` marks static data that needs only a single copy."""
    id: str
    url: str
    once: bool = False


@dataclass(frozen=True)
class Config:
    """Parsed configuration file."""
    base_url: str
    endpoints: list[Endpoint]


@dataclass(frozen=True)
class Snapshot:
    """The outcome of one fetch. Failures are data too, so fetchers never raise."""
    endpoint_id: str
    url: str
    fetched_at: dt.datetime
    status: int | None
    content_type: str
    body: str
    error: str | None = None

    @property
    def ok(self) -> bool:
        """True when the server answered with a 2xx status."""
        return self.error is None and self.status is not None and 200 <= self.status < 300


# ------------------------------------------------------------------ abstractions

class Fetcher(Protocol):
    """Anything that can turn an Endpoint into a Snapshot."""

    def fetch(self, endpoint: Endpoint) -> Snapshot: ...


class Sink(Protocol):
    """Anything that can persist snapshots."""

    def append(self, snapshot: Snapshot) -> bool:
        """Persist the snapshot. Returns False when it was intentionally skipped."""

    def has_data(self, endpoint_id: str) -> bool:
        """True when at least one snapshot of this endpoint is already stored."""


# ------------------------------------------------------------------ fetching

class HttpFetcher:
    """Fetches an endpoint over HTTP with a few retries. Always returns a Snapshot."""

    def __init__(self, user_agent: str, timeout_s: float, retries: int, backoff_s: float):
        self._user_agent = user_agent
        self._timeout_s = timeout_s
        self._retries = retries
        self._backoff_s = backoff_s

    def fetch(self, endpoint: Endpoint) -> Snapshot:
        """Download the endpoint, retrying transient failures, and wrap the result."""
        request = urllib.request.Request(endpoint.url, headers={"User-Agent": self._user_agent})
        error = "no attempt made"
        status = None
        content_type = ""

        for attempt in range(1, self._retries + 1):
            fetched_at = dt.datetime.now(dt.timezone.utc)
            try:
                with urllib.request.urlopen(request, timeout=self._timeout_s) as response:
                    # decode leniently, the archive must never crash on odd bytes
                    body = response.read().decode("utf-8", errors="replace")
                    return Snapshot(endpoint.id, endpoint.url, fetched_at, response.status,
                                    response.headers.get("Content-Type", ""), body)
            except urllib.error.HTTPError as http_error:
                error = f"HTTP {http_error.code}"
                status = http_error.code
                content_type = http_error.headers.get("Content-Type", "")
                # client errors will not fix themselves on retry
                if 400 <= http_error.code < 500:
                    break
            except (urllib.error.URLError, TimeoutError, OSError) as net_error:
                error = f"{type(net_error).__name__}: {net_error}"
                status = None
                content_type = ""

            # wait a bit longer after each failed attempt
            if attempt < self._retries:
                time.sleep(self._backoff_s * attempt)

        return Snapshot(endpoint.id, endpoint.url, dt.datetime.now(dt.timezone.utc),
                        status, content_type, "", error)


# ------------------------------------------------------------------ storage

class DailyGzipSink:
    """
    Appends snapshots as JSON lines to one gzip file per endpoint and UTC day:
        <root>/<endpoint_id>/<YYYY-MM-DD>.jsonl.gz
    Appending creates a new gzip member, which readers treat as one stream.
    """

    def __init__(self, root: Path):
        self._root = root

    def append(self, snapshot: Snapshot) -> bool:
        """Write one envelope line. Always stores, so it always returns True."""
        day = snapshot.fetched_at.date().isoformat()
        path = self._root / snapshot.endpoint_id / f"{day}.jsonl.gz"
        path.parent.mkdir(parents=True, exist_ok=True)

        # the body is kept as raw text, so any format (JSON, CSV, XML) fits
        envelope = {
            "fetched_at": snapshot.fetched_at.isoformat(),
            "url": snapshot.url,
            "status": snapshot.status,
            "content_type": snapshot.content_type,
            "body": snapshot.body,
        }
        with gzip.open(path, "at", encoding="utf-8") as handle:
            handle.write(json.dumps(envelope, ensure_ascii=False) + "\n")
        return True

    def has_data(self, endpoint_id: str) -> bool:
        """True when any daily file exists for the endpoint."""
        folder = self._root / endpoint_id
        return folder.is_dir() and any(folder.glob("*.jsonl.gz"))


class DeduplicatingSink:
    """
    Decorator that skips a snapshot whose body equals the previous stored one.
    The last hash per endpoint is kept in a small state file between runs.
    """

    def __init__(self, inner: Sink, state_path: Path):
        self._inner = inner
        self._state_path = state_path
        self._hashes: dict[str, str] = self._load_state()

    def append(self, snapshot: Snapshot) -> bool:
        """Forward to the inner sink unless the body is unchanged."""
        digest = hashlib.sha256(snapshot.body.encode("utf-8")).hexdigest()
        if self._hashes.get(snapshot.endpoint_id) == digest:
            return False

        stored = self._inner.append(snapshot)
        if stored:
            self._hashes[snapshot.endpoint_id] = digest
            self._save_state()
        return stored

    def has_data(self, endpoint_id: str) -> bool:
        """Delegate to the wrapped sink."""
        return self._inner.has_data(endpoint_id)

    def _load_state(self) -> dict[str, str]:
        """Read the hash state, starting empty when missing or unreadable."""
        try:
            return json.loads(self._state_path.read_text(encoding="utf-8"))
        except (OSError, ValueError):
            return {}

    def _save_state(self) -> None:
        """Persist the hash state."""
        self._state_path.parent.mkdir(parents=True, exist_ok=True)
        self._state_path.write_text(json.dumps(self._hashes), encoding="utf-8")


# ------------------------------------------------------------------ orchestration

class Collector:
    """Polls a list of endpoints through a Fetcher and hands results to a Sink."""

    def __init__(self, fetcher: Fetcher, sink: Sink, endpoints: list[Endpoint],
                 sleep: Callable[[float], None] = time.sleep,
                 clock: Callable[[], float] = time.monotonic):
        self._fetcher = fetcher
        self._sink = sink
        self._endpoints = endpoints
        self._sleep = sleep    # injectable so loops can be tested without waiting
        self._clock = clock

    def run(self, interval_s: float, duration_s: float) -> Counter:
        """
        Run one cycle (duration_s <= 0) or repeat cycles every interval_s
        until duration_s has passed. Returns counts per outcome.
        """
        totals: Counter = Counter()
        deadline = self._clock() + duration_s
        next_tick = self._clock()

        while True:
            totals.update(self.run_cycle())
            if duration_s <= 0:
                break

            # schedule against fixed ticks so slow requests do not cause drift
            next_tick += interval_s
            if next_tick >= deadline:
                break
            self._sleep(max(0.0, next_tick - self._clock()))

        return totals

    def run_cycle(self) -> Counter:
        """Poll every endpoint once. One failing endpoint never stops the others."""
        outcomes: Counter = Counter()
        for endpoint in self._endpoints:
            outcomes[self._collect(endpoint)] += 1
        return outcomes

    def _collect(self, endpoint: Endpoint) -> str:
        """Handle one endpoint. Returns 'stored', 'unchanged', 'skipped' or 'failed'."""
        # static data is fetched until one copy exists, then never again
        if endpoint.once and self._sink.has_data(endpoint.id):
            return "skipped"

        snapshot = self._fetcher.fetch(endpoint)
        if not snapshot.ok:
            log.warning("%s failed: %s (status %s)", endpoint.id, snapshot.error, snapshot.status)
            return "failed"

        return "stored" if self._sink.append(snapshot) else "unchanged"


# ------------------------------------------------------------------ probe

def run_probe(fetcher: Fetcher, endpoints: list[Endpoint], out_dir: Path) -> int:
    """
    Fetch each configured API endpoint once, print its response details, and
    save successful bodies for inspection.
    """
    if not endpoints:
        print("No API endpoints configured; add endpoints to the config first.", file=sys.stderr)
        return 2

    failed = False
    for endpoint in endpoints:
        snapshot = fetcher.fetch(endpoint)
        print(f"{endpoint.id}: {snapshot.url}")
        print(
            f"status: {snapshot.status}  content-type: {snapshot.content_type}  "
            f"error: {snapshot.error}"
        )

        if not snapshot.ok:
            failed = True
            print(
                "Probe failed. This does not distinguish a geo-restriction from a timeout, "
                "network filtering, DNS failure, or service outage."
            )
            continue

        stamp = snapshot.fetched_at.strftime("%Y%m%dT%H%M%SZ")
        saved = out_dir / "probe" / endpoint.id / f"{stamp}.txt"
        saved.parent.mkdir(parents=True, exist_ok=True)
        saved.write_text(snapshot.body, encoding="utf-8")
        print(f"saved: {saved}")
        print("first 400 chars:\n" + snapshot.body[:400])

    return 1 if failed else 0


# ------------------------------------------------------------------ wiring

def load_config(path: Path) -> Config:
    """Read the JSON config and resolve endpoint paths against the base URL."""
    raw = json.loads(path.read_text(encoding="utf-8"))
    base_url = raw["base_url"]
    endpoints = [
        Endpoint(id=item["id"], url=urljoin(base_url, item["path"]), once=item.get("once", False))
        for item in raw.get("endpoints", [])
    ]
    return Config(base_url, endpoints)


def parse_args() -> argparse.Namespace:
    """Define and parse the command line."""
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--config", default=DEFAULT_CONFIG)
    parser.add_argument("--out", default=DEFAULT_OUT_DIR)
    parser.add_argument("--probe", action="store_true", help="check configured API endpoints and exit")
    parser.add_argument("--interval-seconds", type=float, default=60.0)
    parser.add_argument("--duration-minutes", type=float, default=0.0,
                        help="0 = a single pass, otherwise keep polling for this long")
    return parser.parse_args()


def main() -> int:
    """Entry point. Returns 1 when nothing could be fetched at all."""
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(message)s", stream=sys.stderr)
    args = parse_args()
    config = load_config(Path(args.config))
    out_dir = Path(args.out)
    fetcher = HttpFetcher(USER_AGENT, HTTP_TIMEOUT_S, HTTP_RETRIES, HTTP_BACKOFF_S)

    if args.probe:
        return run_probe(fetcher, config.endpoints, out_dir)

    if not config.endpoints:
        print("No endpoints configured. Run with --probe first and fill in the config.", file=sys.stderr)
        return 2

    # dedup wraps the file sink, the collector only sees the Sink interface
    archive = out_dir / "traffic_lights"
    sink = DeduplicatingSink(DailyGzipSink(archive), archive / "_state.json")
    collector = Collector(fetcher, sink, config.endpoints)

    totals = collector.run(args.interval_seconds, args.duration_minutes * 60.0)
    print(dict(totals))

    # an all-failed run (for example a geo block) must show up as a failed job
    return 0 if totals["stored"] + totals["unchanged"] + totals["skipped"] > 0 else 1


if __name__ == "__main__":
    sys.exit(main())