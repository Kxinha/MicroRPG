#!/usr/bin/env python3
"""UDP relay between a MicroRPG client and host that behaves like a bad VPN.
usage: proxy.py LISTEN_PORT HOST_PORT --loss 0.03 --delay 60 --jitter 20 --kbps 0 --blackout START:SECONDS ...
Prints bytes per second each way."""
import argparse, heapq, random, socket, sys, time
ap = argparse.ArgumentParser()
ap.add_argument("listen", type=int); ap.add_argument("host", type=int)
ap.add_argument("--loss", type=float, default=0.0); ap.add_argument("--delay", type=float, default=0.0)
ap.add_argument("--jitter", type=float, default=0.0); ap.add_argument("--kbps", type=float, default=0.0)
ap.add_argument("--blackout", action="append", default=[]); ap.add_argument("--time", type=float, default=60)
a = ap.parse_args()
random.seed(7)
s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); s.bind(("127.0.0.1", a.listen)); s.setblocking(False)
h = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); h.bind(("127.0.0.1", 0)); h.setblocking(False)
client = None; q = []; t0 = time.time(); seq = 0
free_at = {"up": 0.0, "down": 0.0}  # bandwidth line per direction
stats = {"up": 0, "down": 0, "drop": 0}; last = t0
blk = [tuple(map(float, b.split(":"))) for b in a.blackout]
def dark(now):
    e = now - t0
    return any(st <= e < st + ln for st, ln in blk)
def push(dirn, data, now):
    global seq
    if dark(now) or random.random() < a.loss: stats["drop"] += 1; return
    t = now + (a.delay + random.uniform(-a.jitter, a.jitter)) / 1000.0
    if a.kbps > 0:  # a narrow pipe: packets wait their turn, the queue holds 1 s at most
        start = max(now, free_at[dirn]); dur = len(data) * 8 / (a.kbps * 1000.0)
        if start - now > 1.0: stats["drop"] += 1; return
        free_at[dirn] = start + dur; t = max(t, start + dur)
    seq += 1; heapq.heappush(q, (t, seq, dirn, data))
while time.time() - t0 < a.time:
    now = time.time()
    for sock, dirn in ((s, "up"), (h, "down")):
        while True:
            try: data, addr = sock.recvfrom(65535)
            except BlockingIOError: break
            if dirn == "up": client = addr
            stats[dirn] += len(data); push(dirn, data, now)
    while q and q[0][0] <= now:
        _, _, dirn, data = heapq.heappop(q)
        if dirn == "up": h.sendto(data, ("127.0.0.1", a.host))
        elif client: s.sendto(data, client)
    if now - last >= 5.0:
        print("proxy t=%3.0f  host->client %.1f KB/s  client->host %.1f KB/s  dropped %d" % (now - t0, stats["down"] / 5120, stats["up"] / 5120, stats["drop"]), flush=True)
        stats = {"up": 0, "down": 0, "drop": stats["drop"]}; last = now
    time.sleep(0.0005)
