/* worker.js - the receiving end of the app's one install count.
 *
 * Deployed as a Cloudflare Worker with a D1 database bound as `DB`. See the
 * README beside this file for the exact commands and the queries the owner can
 * run. Two routes:
 *
 *   POST /count   the app's message. One row per install id; a duplicate is
 *                 ignored by the primary key, never counted twice, and updates
 *                 only the "seen again" timestamp.
 *   GET  /stats   totals, for the owner. Requires ?token=<STATS_TOKEN>.
 *
 * Nothing else is read from the request: no headers, no cookies, no address.
 * The body's shape is checked field by field and anything unexpected is
 * rejected, because this endpoint is on the public internet.
 */

const VERSION_RE = /^[0-9][0-9.]{0,15}$/;
const BUILD_RE = /^v[0-9][0-9.]*-[0-9a-f]{6,24}$/;
const ID_RE = /^[0-9a-f]{8,32}$/;
const FW_RE = /^[0-9][0-9.]{0,15}$/;

function bad(why, status = 400) {
  return new Response(JSON.stringify({ ok: false, error: why }), {
    status,
    headers: { "content-type": "application/json" },
  });
}

export default {
  async fetch(req, env) {
    const url = new URL(req.url);

    if (req.method === "POST" && url.pathname === "/count") {
      let body;
      try {
        body = await req.json();
      } catch {
        return bad("not json");
      }
      if (!body || body.schema !== 1) return bad("schema");
      if (!ID_RE.test(String(body.install || ""))) return bad("install");
      if (!VERSION_RE.test(String(body.version || ""))) return bad("version");
      if (!BUILD_RE.test(String(body.build || ""))) return bad("build");
      if (!FW_RE.test(String(body.firmware || ""))) return bad("firmware");
      const neo = body.neo === 1 ? 1 : 0;

      const now = new Date().toISOString();
      try {
        await env.DB.prepare(
          `INSERT OR IGNORE INTO installs
             (install_id, first_seen, last_seen, version, build, firmware, neo)
           VALUES (?, ?, ?, ?, ?, ?, ?)`
        )
          .bind(
            body.install,
            now,
            now,
            body.version,
            body.build,
            body.firmware,
            neo
          )
          .run();
        await env.DB.prepare(
          `UPDATE installs SET last_seen = ?, version = ? WHERE install_id = ?`
        )
          .bind(now, body.version, body.install)
          .run();
      } catch (e) {
        return bad("database", 503);
      }
      return new Response(null, { status: 204 });
    }

    if (req.method === "GET" && url.pathname === "/stats") {
      if (!env.STATS_TOKEN || url.searchParams.get("token") !== env.STATS_TOKEN) {
        return bad("forbidden", 403);
      }
      const total = await env.DB.prepare(`SELECT COUNT(*) AS n FROM installs`).first();
      const byVersion = await env.DB.prepare(
        `SELECT version, COUNT(*) AS n FROM installs GROUP BY version ORDER BY n DESC`
      ).all();
      const byDay = await env.DB.prepare(
        `SELECT substr(first_seen, 1, 10) AS day, COUNT(*) AS n
           FROM installs GROUP BY day ORDER BY day DESC LIMIT 60`
      ).all();
      return new Response(
        JSON.stringify({
          ok: true,
          total_installs: total ? total.n : 0,
          by_version: byVersion.results || [],
          per_day: byDay.results || [],
        }),
        { headers: { "content-type": "application/json" } }
      );
    }

    return new Response(
      "Ultimate Media Player install count. POST /count, GET /stats?token=…\n",
      { status: 200, headers: { "content-type": "text/plain" } }
    );
  },
};
