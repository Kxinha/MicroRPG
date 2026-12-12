// MicroRPG online ranking. Only keeps scores: the game itself stays on LAN.
// One line per PC (pid) per board, it only ever improves. D1 table "runs", see schema.sql.
const CLASSES = ["Warrior", "Rogue", "Mage", "Paladin", "Ranger", "Shaman", "Summoner", "Cleric"];
const HEAD = { "content-type": "application/json", "access-control-allow-origin": "*", "cache-control": "no-store" };
const json = (o, s = 200) => new Response(JSON.stringify(o), { status: s, headers: HEAD });
const day = (ms) => new Date(ms).toISOString().slice(0, 10);

function boardOk(b) {
  if (b === "deep") return true;
  return /^daily-\d{4}-\d{2}-\d{2}$/.test(b);
}

export default {
  async fetch(req, env) {
    const url = new URL(req.url);
    if (req.method === "OPTIONS") return new Response(null, { headers: { ...HEAD, "access-control-allow-methods": "GET, POST", "access-control-allow-headers": "content-type" } });
    if (url.pathname === "/top" && req.method === "GET") {
      const board = url.searchParams.get("board") || "deep";
      if (!boardOk(board)) return json({ error: "board" }, 400);
      const top = await env.DB.prepare("SELECT user, name, cls, score, floor, t, lv FROM runs WHERE board = ? ORDER BY score DESC, t ASC, pid ASC LIMIT 50").bind(board).all();
      const out = { board, top: top.results, players: 0, me: 0 };
      const n = await env.DB.prepare("SELECT COUNT(*) AS n FROM runs WHERE board = ?").bind(board).first();
      out.players = n ? n.n : 0;
      const pid = url.searchParams.get("pid") || "";
      if (/^[0-9a-f]{16}$/.test(pid)) {
        const mine = await env.DB.prepare("SELECT score, t FROM runs WHERE board = ? AND pid = ?").bind(board, pid).first();
        if (mine) {
          const above = await env.DB.prepare("SELECT COUNT(*) AS n FROM runs WHERE board = ? AND (score > ? OR (score = ? AND (t < ? OR (t = ? AND pid < ?))))")
            .bind(board, mine.score, mine.score, mine.t, mine.t, pid).first();
          out.me = (above ? above.n : 0) + 1;
        }
      }
      return json(out);
    }
    if (url.pathname === "/submit" && req.method === "POST") {
      const text = await req.text();
      if (text.length > 600) return json({ error: "size" }, 413);
      let b;
      try { b = JSON.parse(text); } catch { return json({ error: "json" }, 400); }
      if (!b || typeof b !== "object" || Array.isArray(b)) return json({ error: "json" }, 400);
      const { board, pid, user, name, cls, floor, score, t, lv } = b;
      if (![board, pid, user, name, cls].every((field) => typeof field === "string") ||
          !boardOk(board) || !/^[0-9a-f]{16}$/.test(pid) || !/^[A-Za-z0-9_.\u00C0-\u024F-]{3,16}$/.test(user) ||
          !/^[\x20-\x7e\u00C0-\u024F]{1,14}$/.test(name) || name.trim() !== name || !CLASSES.includes(cls)) return json({ error: "fields" }, 400);
      if (![floor, score, t, lv].every(Number.isSafeInteger)) return json({ error: "range" }, 400);
      if (!(floor >= 1 && floor <= 1000000 && score >= 1 && score <= 100000000 && t >= 0 && t <= 1e8 && lv >= 1 && lv <= 100000)) return json({ error: "range" }, 400);
      if (board.startsWith("daily-")) {
        const now = Date.now(), d = board.slice(6);
        if (d !== day(now) && d !== day(now - 86400000)) return json({ error: "day" }, 400); // a run that crossed midnight still counts
        if (floor > 30 || score !== floor) return json({ error: "range" }, 400);
      } else if (score < floor || (score - floor) % 100 !== 0) {
        return json({ error: "range" }, 400);
      }
      await env.DB.prepare(
        "INSERT INTO runs (board, pid, user, name, cls, score, floor, t, lv, at) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?) " +
        "ON CONFLICT (board, pid) DO UPDATE SET user = excluded.user, name = excluded.name, cls = excluded.cls, score = excluded.score, floor = excluded.floor, t = excluded.t, lv = excluded.lv, at = excluded.at " +
        "WHERE excluded.score > runs.score OR (excluded.score = runs.score AND excluded.t < runs.t)"
      ).bind(board, pid, user, name, cls, score, floor, t, lv, Date.now()).run();
      return json({ ok: true });
    }
    return json({ error: "not found" }, 404);
  },
  // Old daily boards are removed after 30 days, the deep one stays
  async scheduled(_ev, env) {
    const cut = "daily-" + day(Date.now() - 30 * 86400000);
    await env.DB.prepare("DELETE FROM runs WHERE board LIKE 'daily-%' AND board < ?").bind(cut).run();
  },
};
