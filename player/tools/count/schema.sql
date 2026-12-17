-- The whole database is one table. One row per install, keyed by the id the app
-- makes for itself, so a repeated message cannot become a second user.
CREATE TABLE IF NOT EXISTS installs (
  install_id TEXT PRIMARY KEY,   -- 8..32 hex chars, random on the console
  first_seen TEXT NOT NULL,      -- ISO 8601, set once
  last_seen  TEXT NOT NULL,      -- updated only if the same id is seen again
  version    TEXT,
  build      TEXT,
  firmware   TEXT,
  neo        INTEGER
);

CREATE INDEX IF NOT EXISTS installs_first_seen ON installs (first_seen);
