#!/usr/bin/env python3
"""Write build/patch.json into a running Azahar over its RPC server (no restart needed).
Pass the folder that holds AzaharRPC.py (Azahar's "scripting" folder)."""
import json, sys
from pathlib import Path
def inject(c):
    for pid, (tid, _) in c.process_list().items():
        if tid == 0x0004000000126300:
            c.set_process(pid)
    recs = json.loads((Path(__file__).resolve().parent.parent / "build/patch.json").read_text())["records"]
    for a, d in sorted(recs, key=lambda r: len(r[1]) == 8):  # hooks last
        c.write_memory(a, bytes.fromhex(d))
if __name__ == "__main__":
    sys.path.insert(0, sys.argv[1])
    from AzaharRPC import AzaharRPC
    inject(AzaharRPC(timeout=3))
