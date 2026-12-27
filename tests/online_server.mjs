// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Godot repo's Cloudflare worker (server/worker.js) on plain node:http, with node:sqlite standing in
// for D1 (the same stand-in as server/test_worker.mjs). Only for tests/online.sh.
import http from "node:http";
import { DatabaseSync } from "node:sqlite";
import { readFileSync } from "node:fs";
import worker from "/srv/worker.js";
const db = new DatabaseSync(":memory:");
db.exec(readFileSync("/srv/schema.sql", "utf8"));
const D1 = { prepare(sql) { const st = db.prepare(sql); let args = []; const o = {
  bind(...a) { args = a; return o; }, async all() { return { results: st.all(...args) }; },
  async first() { return st.get(...args) ?? null; }, async run() { st.run(...args); return {}; } }; return o; } };
http.createServer(async (req, res) => {
  const chunks = [];
  for await (const c of req) chunks.push(c);
  const body = chunks.length ? Buffer.concat(chunks) : undefined;
  const r = await worker.fetch(new Request("http://x" + req.url, { method: req.method, headers: req.headers, body: req.method === "GET" ? undefined : body }), { DB: D1 });
  res.writeHead(r.status, Object.fromEntries(r.headers));
  res.end(Buffer.from(await r.arrayBuffer()));
}).listen(8787, "0.0.0.0", () => console.log("ranking server on 8787"));
