#!/usr/bin/env python3
"""
Layer by layer reachability diagnosis for the Tampere traffic lights API.

Each layer is tested only if the previous one passed, and the first failing
layer names the likely culprit:

  1. control hosts   known good APIs     -> fails: your machine or network
  2. DNS             local, then public  -> fails: your resolver or the API host is gone
  3. TCP             ports 80 and 443    -> fails: server down or network level filtering
  4. HTTP            scheme x user agent -> shows redirects, refusals, empty payloads

Layer 4 tests the documented data endpoints (swagger basePath /api), not the
docs page, because a reachable docs page does not prove the data works.
The payload rules are shared with the collector (payload_problem).

Standard library only.

Usage:
  python tools/diagnose_api.py
  python tools/diagnose_api.py --path /api/v1/trafficAmount --path /api/v1/congestion
  python tools/diagnose_api.py --no-geo      # skip the public IP country lookup
"""
from __future__ import annotations

import argparse
import http.client
import json
import socket
import ssl
import sys
import urllib.error
import urllib.request
from dataclasses import dataclass

from collect_traffic_lights import payload_problem   # one definition of "empty", shared

# ------------------------------------------------------------------ config

HOST = "trafficlights.tampere.fi"
DEFAULT_PATHS = (                                  # lightweight, public endpoints from the swagger
    "/api/v1/trafficAmount/metadata",              # list of device/detector pairs
    "/api/v1/trafficAmountDatex2",                 # latest value per pair, XML
    "/api/v1/trafficAmount",                       # all pairs, latest minute only
)
CONTROL_URLS = (                                   # both answered from this machine in earlier runs
    "https://tie.digitraffic.fi/api/tms/v1/stations",
    "https://geodata.tampere.fi/geoserver/ows?service=WFS&request=GetCapabilities&version=1.0.0",
)
TIMEOUT_S = 15.0                                   # per connection attempt
PREVIEW_CHARS = 160                                # how much of a reply body to show
NO_AGENT = "none"                                  # label of the variant without User-Agent
USER_AGENTS = {                                    # label -> header value (None = send no header)
    NO_AGENT: None,                                # the swagger marks User-Agent as required
    "collector": "parkere-collector/0.1",
    "browser": "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 Chrome/124.0 Safari/537.36",
    "curl": "curl/8.5.0",
}


# ------------------------------------------------------------------ data types

@dataclass(frozen=True)
class Check:
    """Result of one test. ok is None for informational lines."""
    name: str
    ok: bool | None
    detail: str
    kind: str = ""          # machine readable reason, used to pick the explanation


@dataclass(frozen=True)
class Reply:
    """What one HTTP request returned (or why it returned nothing)."""
    status: int | None
    location: str
    content_type: str
    server: str
    size: int
    preview: str
    problem: str | None     # why a 2xx body is unusable, None when it has data
    error: str


# ------------------------------------------------------------------ layer 1: control hosts

def reach_control(url: str) -> Check:
    """Fetch the first KB of a known good API to prove the machine can reach the internet."""
    request = urllib.request.Request(url, headers={
        "Range": "bytes=0-1023",
        "User-Agent": "parkere-diagnose/0.1",
        "Digitraffic-User": "parkere/0.1",          # Digitraffic asks clients to identify themselves
    })
    try:
        with urllib.request.urlopen(request, timeout=TIMEOUT_S) as response:
            response.read(1024)
            return Check(url, True, f"HTTP {response.status}")
    except urllib.error.HTTPError as error:
        return Check(url, False, f"HTTP {error.code}")
    except (urllib.error.URLError, OSError) as error:
        return Check(url, False, f"{type(error).__name__}: {error}")


def egress_country() -> Check:
    """
    Ask a public service which country our IP appears to be in. The wiki says
    the API is normally Finland-only, and a VPN exit abroad is a classic cause.
    """
    try:
        with urllib.request.urlopen("https://ipinfo.io/country", timeout=TIMEOUT_S) as response:
            code = response.read().decode("utf-8").strip()
    except (urllib.error.URLError, OSError) as error:
        return Check("public IP country", None, f"lookup failed ({error})")
    return Check("public IP country", code == "FI", code)


# ------------------------------------------------------------------ layer 2: DNS

def resolve_local(host: str) -> tuple[Check, list[str]]:
    """Resolve the host with this machine's resolver. Returns the check and the addresses."""
    try:
        infos = socket.getaddrinfo(host, None, proto=socket.IPPROTO_TCP)
    except socket.gaierror as error:
        return Check("local DNS", False, str(error)), []

    addresses = sorted({info[4][0] for info in infos})
    return Check("local DNS", True, ", ".join(addresses)), addresses


def resolve_public(host: str) -> Check:
    """Ask Cloudflare (DNS over HTTPS) whether the name exists at all, bypassing the local resolver."""
    request = urllib.request.Request(
        f"https://cloudflare-dns.com/dns-query?name={host}&type=A",
        headers={"Accept": "application/dns-json"},
    )
    try:
        with urllib.request.urlopen(request, timeout=TIMEOUT_S) as response:
            data = json.loads(response.read().decode("utf-8"))
    except (urllib.error.URLError, OSError, ValueError) as error:
        return Check("public DNS", None, f"lookup failed ({error})")

    # status 3 is NXDOMAIN, type 1 answers are IPv4 addresses
    answers = [a["data"] for a in data.get("Answer", []) if a.get("type") == 1]
    if answers:
        return Check("public DNS", True, ", ".join(answers))
    if data.get("Status") == 3:
        return Check("public DNS", False, "NXDOMAIN, the name does not exist", "nxdomain")
    return Check("public DNS", False, f"no A records (status {data.get('Status')})", "noanswer")


# ------------------------------------------------------------------ layer 3: TCP

def connect_tcp(address: str, port: int) -> Check:
    """Open a plain TCP connection and classify how it ends."""
    name = f"TCP {address}:{port}"
    try:
        with socket.create_connection((address, port), timeout=TIMEOUT_S):
            return Check(name, True, "connected", "ok")
    except TimeoutError:
        return Check(name, False, "timed out (packets dropped)", "timeout")
    except ConnectionRefusedError:
        return Check(name, False, "refused (host up, nothing listening)", "refused")
    except OSError as error:
        return Check(name, False, f"{type(error).__name__}: {error}", "error")


# ------------------------------------------------------------------ layer 4: HTTP

def http_get(scheme: str, host: str, path: str, user_agent: str | None) -> Reply:
    """One GET without following redirects, so we see exactly what the server says."""
    connection_class = http.client.HTTPSConnection if scheme == "https" else http.client.HTTPConnection
    connection = connection_class(host, timeout=TIMEOUT_S)      # constructing does not connect yet

    headers = {"Accept": "*/*"}
    if user_agent:
        headers["User-Agent"] = user_agent

    try:
        connection.request("GET", path, headers=headers)
        response = connection.getresponse()
        text = response.read(5_000_000).decode("utf-8", "replace")   # cap, we only need to judge the payload

        # judge the payload only when the server claims success
        ok = 200 <= response.status < 300
        return Reply(response.status, response.getheader("Location") or "",
                     response.getheader("Content-Type") or "", response.getheader("Server") or "",
                     len(text), text[:PREVIEW_CHARS].replace("\n", " ").strip(),
                     payload_problem(text) if ok else None, "")
    except (OSError, http.client.HTTPException, ssl.SSLError) as error:
        return Reply(None, "", "", "", 0, "", None, f"{type(error).__name__}: {error}")
    finally:
        connection.close()


def has_data(reply: Reply) -> bool:
    """True for a 2xx reply whose payload passes the shared emptiness rules."""
    return reply.status is not None and 200 <= reply.status < 300 and reply.problem is None


def interpret(replies: dict[tuple[str, str], Reply], geo_ok: bool | None) -> str:
    """Turn the scheme x user agent matrix into a conclusion (pure, no I/O)."""
    # the docs require a User-Agent, so the variant without one must not decide the verdict
    judged = {key: r for key, r in replies.items() if key[1] != NO_AGENT}
    working = sorted(f"{scheme}/{label}" for (scheme, label), r in judged.items() if has_data(r))
    statuses = [r.status for r in judged.values() if r.status is not None]

    if working and len(working) == len(judged):
        return ("API OK from this machine. If the collector still gets nothing, the fault is "
                "in the script or config (path, parameters).")
    if working:
        return (f"MIXED: only {', '.join(working)} return data. The server treats clients "
                "differently, so make the collector send exactly that scheme and user agent.")
    if any(s in (301, 302, 307, 308) for s in statuses):
        return "MOVED: the server redirects (see Location above). Update base_url in the config."
    if any(s in (401, 403) for s in statuses):
        return ("REFUSED: an access policy rejects us (geo, IP range, user agent or credentials). "
                "Compare with a second network, see the notes below.")
    if 404 in statuses:
        return "NOT FOUND: this path does not exist. Compare it with the swagger paths."
    if any(s >= 500 for s in statuses):
        return "SERVER ERROR: the API itself is failing. Nothing to fix on your side."
    if any(200 <= s < 300 for s in statuses):
        problems = sorted({r.problem for r in judged.values() if r.problem})
        hint = ("Your public IP is not Finnish, so disconnect any VPN and run again."
                if geo_ok is False else
                "The service answers but has nothing to return: upstream data outage, or the "
                "default time window is empty. Try --path with a wider endpoint.")
        return f"NO DATA: HTTP is fine but the payload is unusable ({'; '.join(problems)}). {hint}"
    return "NO HTTP ANSWER on any variant, see the errors above (TLS problems show up here)."


# ------------------------------------------------------------------ reporting

def show(checks: list[Check]) -> None:
    """Print one line per check."""
    marks = {True: "[ OK ]", False: "[FAIL]", None: "[ -- ]"}
    for check in checks:
        print(f"  {marks[check.ok]} {check.name}: {check.detail}")


def conclude(message: str) -> None:
    """Print a conclusion block."""
    print(f"\n>>> {message}\n")


def explain_tcp(checks: list[Check]) -> str:
    """Pick the explanation for a failed TCP stage from how the attempts failed."""
    kinds = {c.kind for c in checks}
    if kinds == {"refused"}:
        return "API SIDE: the host is up but nothing listens on 80/443. The service is stopped or moved."
    if "timeout" in kinds:
        return ("Packets are dropped. Either the server is down or a firewall/geo filter drops us "
                "at network level. Check the public IP country above, then try a second network.")
    return "TCP could not connect, see the errors above."


# ------------------------------------------------------------------ stages

def stage_control() -> bool:
    """Layer 1. Returns False when even the known good APIs fail."""
    print("1. control hosts (known good APIs)")
    checks = [reach_control(url) for url in CONTROL_URLS]
    show(checks)
    if not any(c.ok for c in checks):
        conclude("YOUR MACHINE/NETWORK: even known good APIs fail. Check internet, VPN, proxy, "
                 "firewall or antivirus, and the system clock. The API is not the cause.")
        return False
    return True


def stage_dns(host: str) -> list[str]:
    """Layer 2. Returns the resolved addresses, or an empty list after printing a conclusion."""
    print("\n2. DNS")
    local, addresses = resolve_local(host)
    show([local])
    if addresses:
        return addresses

    # local resolution failed, so ask the public DNS to tell resolver trouble from a dead name
    public = resolve_public(host)
    show([public])
    if public.ok:
        conclude("YOUR RESOLVER: the name exists publicly but not locally. Try another DNS server "
                 "(1.1.1.1), flush the DNS cache, and check VPN or corporate DNS.")
    elif public.kind == "nxdomain":
        conclude("API SIDE: the host name resolves nowhere. The service was most likely removed or renamed.")
    else:
        conclude("DNS inconclusive, see the lines above.")
    return []


def stage_tcp(addresses: list[str]) -> bool:
    """Layer 3. Returns False after printing a conclusion when nothing connects."""
    print("\n3. TCP")
    checks = [connect_tcp(address, port) for address in addresses for port in (80, 443)]
    show(checks)
    if not any(c.ok for c in checks):
        conclude(explain_tcp(checks))
        return False
    return True


def stage_http(host: str, paths: list[str], geo_ok: bool | None) -> None:
    """Layer 4. Tries every scheme x user agent for every path and interprets the matrix."""
    for path in paths:
        print(f"\n4. HTTP  {host}{path}")
        replies: dict[tuple[str, str], Reply] = {}

        for scheme in ("http", "https"):
            for label, agent in USER_AGENTS.items():
                reply = http_get(scheme, host, path, agent)
                replies[(scheme, label)] = reply
                print(f"  {scheme:5} {label:9} status={reply.status} type={reply.content_type or '-'} "
                      f"bytes={reply.size} server={reply.server or '-'} problem={reply.problem or '-'}")
                if reply.location:
                    print(f"        Location: {reply.location}")
                if reply.error:
                    print(f"        error: {reply.error}")
                elif reply.preview:
                    print(f"        body: {reply.preview}")

        conclude(interpret(replies, geo_ok))


# ------------------------------------------------------------------ wiring

def parse_args() -> argparse.Namespace:
    """Define and parse the command line."""
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--host", default=HOST)
    parser.add_argument("--path", action="append", default=None, help="endpoint path, repeatable")
    parser.add_argument("--no-geo", action="store_true", help="skip the public IP country lookup")
    return parser.parse_args()


def main() -> int:
    """Run the stages in order, stopping at the first failing layer."""
    args = parse_args()

    if not stage_control():
        return 1

    # the country lookup contacts a third party (ipinfo.io), so it can be switched off
    geo_ok: bool | None = None
    if not args.no_geo:
        geo = egress_country()
        show([geo])
        geo_ok = geo.ok

    addresses = stage_dns(args.host)
    if not addresses or not stage_tcp(addresses):
        return 1

    stage_http(args.host, args.path or list(DEFAULT_PATHS), geo_ok)
    return 0


if __name__ == "__main__":
    sys.exit(main())