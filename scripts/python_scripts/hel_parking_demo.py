#!/usr/bin/env python3

import requests

URL = "https://pubapi.parkkiopas.fi/public/v1/parking_area/?format=json"

response = requests.get(URL, timeout=20)

print("HTTP status:", response.status_code)
print("Content-Type:", response.headers.get("Content-Type"))
print()

response.raise_for_status()

# Print the JSON exactly as structured data.
data = response.json()

print(data)