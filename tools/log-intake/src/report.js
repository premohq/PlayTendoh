// SPDX-License-Identifier: GPL-3.0-or-later
// Playtendeux's report intake: what a report may hold (schema 1, docs/REPORTS.md), the second scrub of
// its text, and the compatibility table made from many reports. No Worker API in here, so test.mjs runs
// it with node alone.

// the boot log's 16 KB, the emulator's own three logs at 8 KB each, and the rest
export const MAX_BYTES = 64 * 1024;
const RESULTS = ['ended', 'failed', 'crashed', 'closed'];
const MODELS = ['base', 'slim', 'pro', 'unknown'];
// The sides (port/frontend/launcher.h's SideName) and the title IDs the app's libraries give their games: a game's own
// (a Wii U one 0005..., a 3DS one 0004..., a Switch one 01..., a Switch 2 one 0...), else one made from its file (a 3DS
// game's f..., a DS game's d5..., a Switch or Switch 2 game's 5a..., a libretro side's and the GameCube's and Wii's 6...).
// Anything else no copy of the app sends. A side added to port/retro/registry.h goes here too, before a build with it
// is out (test.mjs checks): the app drops a report turned away for good. n64dd: the 64DD's, coming.
const RETRO = ['gamecube', 'wii', 'n64', 'nes', 'gb', 'gbc', 'gba', 'snes', 'vb', 'pokemini', 'fds', 'sgb', 'gw', 'satellaview', 'vs', 'ique', 'n64dd'];
const TITLE_IDS = {
	wiiu: /^0005/, '3ds': /^(0004|f)/, ds: /^d5/, switch: /^(01|5a)/, switch2: /^(0|5a)/, ...Object.fromEntries(RETRO.map((side) => [side, /^6/])),
};
export const SIDES = Object.keys(TITLE_IDS);
// a side and a title ID some copy of the app gives (the table leaves out a report kept before the intake turned the rest away)
const given = (side, titleId) => Object.hasOwn(TITLE_IDS, side) && typeof titleId === 'string' && /^[0-9a-f]{16}$/.test(titleId) &&
	(TITLE_IDS[side].test(titleId) || titleId === '0'.repeat(16));

// The app scrubs before it sends (port/app/reports.cpp); these are the patterns again, so a report from
// an older or altered app is no worse.
export function scrub(text) {
	return String(text)
		.replace(/[A-Za-z0-9._+-]+@[A-Za-z0-9.-]+\.[A-Za-z]{2,}/g, '<email>')
		.replace(/\b[0-9A-Fa-f]{2}([:-])(?:[0-9A-Fa-f]{2}\1){4}[0-9A-Fa-f]{2}\b/g, '<mac>')
		.replace(/(?<![\w.])(?:\d{1,3}\.){3}\d{1,3}(?![\w]|\.\d)/g, '<ip>')
		.replace(/(?<![\w:])(?=[0-9A-Fa-f:]*::|(?:[0-9A-Fa-f]{0,4}:){6})[0-9A-Fa-f]{0,4}(?::[0-9A-Fa-f]{0,4}){2,7}(?:%\w+)?(?![\w:])/g, '<ip>')
		.replace(/\b[0-9A-Fa-f]{32,}\b/g, '<hex>')
		.replace(/[A-Za-z][A-Za-z0-9+.-]*:\/\/[^\s]*/g, '<path>')
		// a path: from a slash after a space, a quote, = or : (or a drive's letter) to the line's end, as the
		// app cuts it; what follows its last slash stays when it is a file's name
		.replace(/(^|[\s"'(=:])((?:[A-Za-z]:)?[\\/](?=[^\s\\/])[^\n]*)/gm, (all, lead, path) => {
			const last = path.split(/[\\/]/).pop();
			return lead + (/\.[A-Za-z0-9]{1,5}\b/.test(last) ? '<path>/' + last : '<path>');
		})
}

function text(value, most) {
	return typeof value === 'string' ? value.replace(/[\u0000-\u0008\u000b-\u001f\u007f]/g, '').slice(0, most) : null;
}

// The emulator's own logs of the session (Cemu's, Porpoise's, Eden's...): [{file, text}], three at most,
// a file's name and its last 8 KB, scrubbed again; JSON for the database, or null
function emulatorLogs(logs) {
	if (!Array.isArray(logs)) return null;
	const kept = [];
	for (const log of logs.slice(0, 3)) {
		if (!log || typeof log !== 'object') continue;
		const file = (text(log.file, 64) || '').replace(/[^\w .+-]/g, '');
		const body = text(log.text, 8 * 1024);
		if (file && body) kept.push({ file: scrub(file), text: scrub(body) });
	}
	return kept.length ? JSON.stringify(kept) : null;
}

// The report as the database keeps it, or a reason it is turned away
export function validate(report) {
	if (!report || typeof report !== 'object' || Array.isArray(report)) return { error: 'not an object' };
	if (report.schema !== 1) return { error: 'unknown schema' };
	const install = text(report.install, 32);
	if (!install || !/^[0-9a-f]{32}$/.test(install)) return { error: 'bad install id' };
	const side = text(report.side, 24);
	if (!side || !Object.hasOwn(TITLE_IDS, side)) return { error: 'bad side' };
	const titleId = text(report.titleId, 16);
	if (!titleId || !given(side, titleId)) return { error: 'bad title id' };
	if (!RESULTS.includes(report.result)) return { error: 'bad result' };
	const settings = {};
	if (report.settings && typeof report.settings === 'object')
		for (const [name, value] of Object.entries(report.settings).slice(0, 40))
			if (/^[A-Za-z0-9]{1,40}$/.test(name) && Number.isInteger(value)) settings[name] = value;
	const seconds = Number.isInteger(report.seconds) && report.seconds >= 0 && report.seconds < 86400 ? report.seconds : null;
	return {
		row: {
			install,
			app: /^[0-9A-Za-z.+-]{1,24}$/.test(report.app) ? report.app : 'unknown',
			commit_id: (text(report.commit, 16) || '').replace(/[^0-9a-f]/g, '') || 'unknown',
			side,
			emulator: (text(report.emulator, 32) || 'unknown').replace(/[^a-z0-9-]/g, ''),
			title_id: titleId,
			name: scrub(text(report.name, 80) || ''),
			result: report.result,
			error: report.error ? scrub(text(report.error, 300)) : null,
			seconds,
			firmware: /^\d{1,2}\.\d{2}$/.test(report.firmware) ? report.firmware : 'unknown',
			model: MODELS.includes(report.model) ? report.model : 'unknown',
			jit: report.jit === true ? 1 : 0,
			hen: report.hen === true ? 1 : 0,
			settings: JSON.stringify(settings),
			// empty: the app could not read its log; null: no log came, which the app never sends (index.js's publish)
			log: typeof report.log === 'string' ? scrub(text(report.log, 16 * 1024) || '') : null,
			emulator_logs: emulatorLogs(report.logs),
		},
	};
}

function median(values) {
	if (!values.length) return null;
	const sorted = [...values].sort((a, b) => a - b);
	return sorted[Math.floor(sorted.length / 2)];
}

// A network's say in a game: its newest sessions, at most this many, however many reports it sent
export const SESSIONS_A_NETWORK = 5;

// What works: one row a game, from the reports' rows (as the database gives them). It names no install
// ID and holds no log: the site makes the app's marks from it (status.json: tools/compat_feed.py), for the games the
// databases the app carries name. Install IDs are the sender's to make up, so the table
// counts networks (a report's net, index.js's networkTag; a report from before there were any: its install): consoles
// are networks, each counts its newest SESSIONS_A_NETWORK sessions of a game, a game's name is the one the most
// networks gave it (the first given of as many), and its common error one two networks or more gave. well and badly are
// how many networks it went well on (half its sessions there or more ended from its menu) and how many it did not: a
// game's mark goes by those, so one network has one say however much it sends.
export function compatibility(rows, now) {
	const games = new Map();
	for (const row of [...rows].sort((a, b) => b.received - a.received)) {
		if (!given(row.side, row.title_id)) continue;
		const key = row.side + ':' + row.title_id;
		const network = row.net || row.install;
		let game = games.get(key);
		if (!game) {
			game = { side: row.side, titleId: row.title_id, names: new Map(), networks: new Map(), sessions: 0, ended: 0, failed: 0, crashed: 0, closed: 0,
				says: new Map(), minutes: [], firmware: new Set(), models: new Set(), errors: new Map(), apps: new Set(), lastSeen: 0 };
			games.set(key, game);
		}
		const told = game.networks.get(network) || 0;
		game.networks.set(network, told + 1);
		if (row.name) {
			const name = game.names.get(row.name) || { networks: new Set(), first: row.received };
			name.networks.add(network);
			name.first = Math.min(name.first, row.received);
			game.names.set(row.name, name);
		}
		if (told >= SESSIONS_A_NETWORK) continue;
		game.sessions++;
		game[row.result]++;
		if (row.result !== 'closed') {
			const says = game.says.get(network) || { ended: 0, told: 0 };
			says.told++;
			if (row.result === 'ended') says.ended++;
			game.says.set(network, says);
		}
		if (row.result === 'ended' && row.seconds != null) game.minutes.push(Math.round(row.seconds / 60));
		if (row.firmware !== 'unknown') game.firmware.add(row.firmware);
		if (row.model !== 'unknown') game.models.add(row.model);
		if (row.error) game.errors.set(row.error, (game.errors.get(row.error) || new Set()).add(network));
		game.apps.add(row.app);
		game.lastSeen = Math.max(game.lastSeen, row.received);
	}
	const most = (map) => [...map.entries()].sort((a, b) => b[1].networks.size - a[1].networks.size || a[1].first - b[1].first)[0];
	const list = [...games.values()].map((g) => {
		const named = most(g.names);
		// a session closed under it says nothing of the game, so of those that ended, failed or crashed, four in five
		// ended or more: works, on however many consoles (the table says how many); none ended: fails; none said
		// anything: few. The app's marks ask for more (tools/compat_feed.py's mark)
		const told = g.ended + g.failed + g.crashed;
		const status = told === 0 ? 'few' : g.ended === 0 ? 'fails' : g.ended >= told * 0.8 ? 'works' : 'mixed';
		const well = [...g.says.values()].filter((says) => says.ended * 2 >= says.told).length;
		const error = [...g.errors.entries()].sort((a, b) => b[1].size - a[1].size)[0];
		return {
			side: g.side, titleId: g.titleId, name: named ? named[0] : '', status, consoles: g.networks.size, sessions: g.sessions,
			well, badly: g.says.size - well, ended: g.ended, failed: g.failed, crashed: g.crashed, closed: g.closed, medianMinutes: median(g.minutes),
			firmware: [...g.firmware].sort(), models: [...g.models].sort(), apps: [...g.apps].sort(),
			commonError: error && error[1].size >= 2 ? error[0] : null, lastSeen: new Date(g.lastSeen * 1000).toISOString().slice(0, 10),
		};
	});
	list.sort((a, b) => a.side.localeCompare(b.side) || a.name.localeCompare(b.name));
	return { schema: 1, generated: new Date(now * 1000).toISOString(), games: list };
}
