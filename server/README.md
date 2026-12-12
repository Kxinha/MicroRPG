# Online ranking

The Cloudflare Worker handles reads and score submissions for the deepest run board and the UTC daily board. LAN sessions still use ENet. The board shows the saved player name and the hero name separately. Client scores are self-reported. The Worker checks their format and keeps one best result per installation and board.

## Test locally

Run `node --experimental-sqlite server/test_worker.mjs` with Node.js 22 or later. This exercises the Worker and the schema with an in-memory SQLite database.

To run through Wrangler locally, copy `wrangler.example.toml` to `wrangler.toml` in this directory. From this directory, run `npx wrangler d1 execute DB --local --file=schema.sql` and then `npx wrangler dev`. Start the game with `MICRORPG_RANK_URL=http://127.0.0.1:8787` to use the local ranking.

## Configure a beta endpoint

Create a dedicated beta D1 database and fill in its real ID and name in your Wrangler config. Apply `schema.sql` to the beta database with `npx wrangler d1 execute DB --remote --file=schema.sql`, then deploy the beta Worker with `npx wrangler deploy`. Point `MICRORPG_RANK_URL` at the HTTPS URL reported by Wrangler. See the [D1 Wrangler commands](https://developers.cloudflare.com/workers/wrangler/commands/d1/) and the [Workers Wrangler commands](https://developers.cloudflare.com/workers/wrangler/commands/workers/).
