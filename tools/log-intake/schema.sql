-- Playtendeux's reports (README.md): npx wrangler d1 execute playtendoh-reports --remote --file schema.sql
-- A database made before reports had a net needs it first (README.md, Upgrading):
--   ALTER TABLE reports ADD COLUMN net TEXT;
CREATE TABLE IF NOT EXISTS reports (
	id INTEGER PRIMARY KEY,
	received INTEGER NOT NULL,   -- seconds since 1970, the intake's clock
	install TEXT NOT NULL,       -- the app's random install ID: counts consoles, names none
	app TEXT NOT NULL,
	commit_id TEXT NOT NULL,
	side TEXT NOT NULL,
	emulator TEXT NOT NULL,
	title_id TEXT NOT NULL,
	name TEXT NOT NULL,
	result TEXT NOT NULL,        -- ended, failed, crashed, closed
	error TEXT,
	seconds INTEGER,
	firmware TEXT NOT NULL,
	model TEXT NOT NULL,         -- base, slim, pro, unknown
	jit INTEGER NOT NULL,
	hen INTEGER NOT NULL,
	settings TEXT NOT NULL,      -- JSON: {"name": number}
	log TEXT,                    -- the boot log's last lines; none came: NULL, and the table leaves the report out
	emulator_logs TEXT,          -- JSON: [{"file": "core.log", "text": its last lines}], the emulator's own
	net TEXT                     -- four hex digits of the sender's network, which some 256 networks share (src/index.js)
);
CREATE INDEX IF NOT EXISTS reports_game ON reports (side, title_id);
CREATE INDEX IF NOT EXISTS reports_received ON reports (received);
CREATE INDEX IF NOT EXISTS reports_net ON reports (net, received);
-- each day's reports and bytes of logs taken, for the day's limits (wrangler.toml's vars); yesterday's and older go
CREATE TABLE IF NOT EXISTS days (
	day INTEGER PRIMARY KEY,     -- days since 1970
	reports INTEGER NOT NULL,
	bytes INTEGER NOT NULL
);
-- the table GET /v1/compatibility.json serves, made every hour, in parts of under 2 MB (a D1 row's most)
CREATE TABLE IF NOT EXISTS published (
	part INTEGER PRIMARY KEY,
	generated INTEGER NOT NULL,
	body TEXT NOT NULL
);
