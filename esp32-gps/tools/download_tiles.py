#!/usr/bin/env python3
"""Download map tiles for an area onto your SD card, for the ESP32 GPS offline map.

Tiles are saved as  <out>/tiles/<z>/<x>/<y>.png  (or .jpg), which is what the firmware reads.

You must pass a tile URL from a provider whose terms allow offline / cached use,
usually with your own API key, for example:
  --url "https://api.maptiler.com/maps/streets-v2/256/{z}/{x}/{y}.png?key=YOUR_KEY"
Check your provider's terms first. Do NOT use tile.openstreetmap.org: its usage
policy forbids bulk downloading.

Example (5 km around a point, zoom 10-16, SD card mounted at /media/sd):
  python3 download_tiles.py --lat 48.8584 --lon 2.2945 --radius-km 5 \
      --zoom 10-16 --out /media/sd --url "https://.../{z}/{x}/{y}.png?key=..."
"""
import argparse
import math
import os
import sys
import time
import urllib.request


def tile_xy(lat, lon, z):
    lat = max(min(lat, 85.0511), -85.0511)
    n = 2 ** z
    x = (lon + 180.0) / 360.0 * n
    r = math.radians(lat)
    y = (1.0 - math.log(math.tan(r) + 1.0 / math.cos(r)) / math.pi) / 2.0 * n
    return int(x), int(y)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--lat", type=float, required=True)
    ap.add_argument("--lon", type=float, required=True)
    ap.add_argument("--radius-km", type=float, default=5.0)
    ap.add_argument("--zoom", default="10-16", help="e.g. 12-16 or 15")
    ap.add_argument("--url", required=True, help="tile URL template with {z} {x} {y}")
    ap.add_argument("--out", required=True, help="SD card root (tiles/ is created inside)")
    ap.add_argument("--delay", type=float, default=0.2, help="seconds between requests")
    ap.add_argument("--max-tiles", type=int, default=5000, help="safety limit")
    args = ap.parse_args()

    if "tile.openstreetmap.org" in args.url:
        sys.exit("tile.openstreetmap.org forbids bulk downloads. Use a provider that allows offline use.")

    if "-" in args.zoom:
        z0, z1 = (int(v) for v in args.zoom.split("-"))
    else:
        z0 = z1 = int(args.zoom)

    dlat = args.radius_km / 111.32
    dlon = args.radius_km / (111.32 * max(math.cos(math.radians(args.lat)), 0.01))
    jobs = []
    for z in range(z0, z1 + 1):
        x0, y0 = tile_xy(args.lat + dlat, args.lon - dlon, z)
        x1, y1 = tile_xy(args.lat - dlat, args.lon + dlon, z)
        for x in range(x0, x1 + 1):
            for y in range(y0, y1 + 1):
                jobs.append((z, x, y))

    print(f"{len(jobs)} tiles for zoom {z0}-{z1}")
    if len(jobs) > args.max_tiles:
        sys.exit(f"More than --max-tiles ({args.max_tiles}). Use a smaller radius or zoom range.")

    done = skipped = failed = 0
    for i, (z, x, y) in enumerate(jobs, 1):
        d = os.path.join(args.out, "tiles", str(z), str(x))
        if any(os.path.exists(os.path.join(d, f"{y}.{e}")) for e in ("png", "jpg")):
            skipped += 1
            continue
        url = args.url.format(z=z, x=x, y=y)
        try:
            req = urllib.request.Request(url, headers={"User-Agent": "esp32-gps-tile-fetch/1.0"})
            with urllib.request.urlopen(req, timeout=20) as r:
                data = r.read()
                ctype = r.headers.get("Content-Type", "")
            ext = "jpg" if ("jpeg" in ctype or data[:2] == b"\xff\xd8") else "png"
            os.makedirs(d, exist_ok=True)
            with open(os.path.join(d, f"{y}.{ext}"), "wb") as f:
                f.write(data)
            done += 1
        except Exception as e:
            failed += 1
            print(f"  failed z{z}/{x}/{y}: {e}")
        if i % 50 == 0:
            print(f"  {i}/{len(jobs)}")
        time.sleep(args.delay)

    print(f"Done: {done} downloaded, {skipped} already there, {failed} failed")


if __name__ == "__main__":
    main()
