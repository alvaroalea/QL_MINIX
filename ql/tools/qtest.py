#!/usr/bin/env python3
"""Drive a private sQLux instance through its MCP stdio bridge.

usage: qtest.py --cwd DIR [--wait SECONDS] [--shot out.png]
                [--mem ADDR:LEN ...] [--keys "text"]  -- sqlux -f sqlux.ini
Runs headless (SDL dummy video).  Each call starts and stops its own emulator.
"""
import argparse, base64, json, os, subprocess, sys, time

SQLUX_MCP = os.path.expanduser("~/src/sQLux-mcp/tools/sqlux-mcp.py")
# SQLUX=path in the environment: another MCP-enabled build (e.g. one with the Trump Card)
SQLUX = os.environ.get("SQLUX") or os.path.expanduser("~/src/sQLux-mcp/build/sqlux")


class Q:
    def __init__(self, cwd, ini="sqlux.ini"):
        env = dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")
        self.p = subprocess.Popen(
            ["python3", SQLUX_MCP, "--cwd", cwd, SQLUX, "-f", ini],
            stdin=subprocess.PIPE, stdout=subprocess.PIPE, env=env)
        self.n = 0
        self.rpc("initialize", {"protocolVersion": "2025-06-18"})

    def rpc(self, method, params):
        self.n += 1
        self.p.stdin.write((json.dumps({"jsonrpc": "2.0", "id": self.n,
                                        "method": method, "params": params}) + "\n").encode())
        self.p.stdin.flush()
        return json.loads(self.p.stdout.readline())["result"]

    def call(self, name, **args):
        return self.rpc("tools/call", {"name": name, "arguments": args})

    def mem(self, addr, n):
        r = self.call("read_memory", address=addr, length=n)
        return base64.b64decode(r["structuredContent"]["data"])

    def shot(self, path):
        r = self.call("capture_screen")
        open(path, "wb").write(base64.b64decode(r["content"][0]["data"]))

    def key(self, k, **kw):
        self.call("press_key", key=k, **kw)

    def close(self):
        self.p.stdin.close()
        try:
            self.p.wait(5)
        except subprocess.TimeoutExpired:
            self.p.kill()


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--cwd", required=True)
    ap.add_argument("--ini", default="sqlux.ini")
    ap.add_argument("--wait", type=float, default=5)
    ap.add_argument("--shot")
    ap.add_argument("--mem", action="append", default=[])
    a = ap.parse_args()
    q = Q(a.cwd, a.ini)
    try:
        time.sleep(a.wait)
        if a.shot:
            q.shot(a.shot)
        for m in a.mem:
            ad, ln = m.split(":")
            print(ad, q.mem(int(ad, 0), int(ln, 0)).hex())
    finally:
        q.close()
