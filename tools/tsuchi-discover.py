#!/usr/bin/env python3
"""Find TsuchiOS handhelds on the LAN via mDNS names.

  python tools/tsuchi-discover.py
  python tools/tsuchi-discover.py --json

The device defaults to `tsuchi.local`; extra devices on the same network get
`tsuchi-2.local`, `tsuchi-3.local`, ... (see docs/agent-control.md).
"""
import argparse
import json
import socket


def resolve(name, port=22, timeout=1.5):
    socket.setdefaulttimeout(timeout)
    try:
        info = socket.getaddrinfo(name, port, socket.AF_INET, socket.SOCK_STREAM)
        return sorted({i[4][0] for i in info})
    except OSError:
        return []


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--json", action="store_true")
    ap.add_argument("--limit", type=int, default=9)
    a = ap.parse_args()
    found = []
    for i in range(1, max(2, a.limit) + 1):
        name = "tsuchi.local" if i == 1 else "tsuchi-%d.local" % i
        ips = resolve(name)
        if ips:
            found.append({"host": name, "ip": ips[0], "port": 22})
    if a.json:
        print(json.dumps({"devices": found}))
    else:
        for d in found:
            print("%s\t%s" % (d["host"], d["ip"]))
        if not found:
            print("no TsuchiOS device answered on tsuchi.local .. tsuchi-%d.local" % a.limit)


if __name__ == "__main__":
    main()
