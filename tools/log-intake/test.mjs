// SPDX-License-Identifier: GPL-3.0-or-later
// The intake's checks with node alone (tools/tests/test-reports.sh runs them): what is accepted and
// turned away, the second scrub, and the table, which must hold no install ID and no log and counts networks;
// then the Worker itself (src/index.js) over SQLite made from schema.sql as D1 is (node:sqlite, Node 22.13 or
// newer), given a report the app wrote when there is one (argv), and the reports read back for the owner's triage.
import { readFileSync } from 'node:fs';
import { scrub, validate, compatibility, SESSIONS_A_NETWORK, SIDES } from './src/report.js';
import worker, { rebuildSite, readQuery, READ_MOST, networkTag } from './src/index.js';
import { webcrypto } from 'node:crypto';

// the Worker's Web Crypto (crypto.subtle), which Node gives as a global only from 19 on: Node 18 (Ubuntu 24.04's) has it here
if (!globalThis.crypto) globalThis.crypto = webcrypto;

let failures = 0;
const check = (ok, what) => {
	console.log(`${ok ? 'PASS' : 'FAIL'}  intake: ${what}`);
	failures += ok ? 0 : 1;
};

const id = 'a'.repeat(32);
const good = {
	schema: 1, install: id, app: '6.0.0', commit: '76f7fd0', side: 'wiiu', emulator: 'cemu', titleId: '000500001010ec00', name: 'Mario Kart 8',
	started: 1762700000, firmware: '11.60', model: 'pro', jit: true, hen: true, settings: { frameGeneration: 1, 'bad name': 2, volume: 'x' },
	result: 'ended', seconds: 2520, log: '[net] 192.168.1.37 a4:5e:60:c1:9b:7d jordan@example.com /mnt/usb0/Jordan/Mario Kart 8.wua',
};

const { row } = validate(good);
check(row && row.result === 'ended' && row.seconds === 2520 && row.model === 'pro' && row.jit === 1, 'a good report is taken');
check(row && row.settings === '{"frameGeneration":1}', 'only number settings with plain names');
for (const item of ['192.168.1.37', 'a4:5e:60:c1:9b:7d', 'jordan@example.com', 'Jordan', '/mnt/usb0'])
	check(row && !row.log.includes(item), `the log has no "${item}"`);
check(row && row.log.includes('<path>/Mario Kart 8.wua'), "a path is cut to its file's name");
check(scrub('fe80::1c2d:3eff:fe4f:5a6b and 2a02:8108:1234:5678:9abc:def0:1234:5678') === '<ip> and <ip>', 'IPv6 addresses');
check(scrub('12:34:56 ps5log::Line 0100f2c0115b6000 30/60 fps') === '12:34:56 ps5log::Line 0100f2c0115b6000 30/60 fps', 'times, names, title IDs and 30/60 stay');
check(scrub('[driver] radv/ps5 submissions: 120 in 10 s, 30/60 fps') === '[driver] radv/ps5 submissions: 120 in 10 s, 30/60 fps', 'the driver line stays whole');
check(scrub('games in /mnt/usb0/Family Games/Okafor/Wii U') === 'games in <path>', 'a path with spaces goes whole');
check(scrub('copy of "C:\\Users\\Jordan\\Zelda.wua" made') === 'copy of "<path>/Zelda.wua" made', 'a Windows path is cut to its file');
check(scrub('[saves] /data/playtendeux/user/80000001/userdata.dat written') === '[saves] <path>/userdata.dat written', "a save's path is cut to its file");

const withLogs = validate({ ...good, result: 'crashed', logs: [
	{ file: 'crash-20261110.txt', text: '[crash] SIGSEGV in the JIT, player Jordan at 10.0.0.9 /data/porpoise/debug/x.log' },
	{ file: '../../etc/passwd', text: 'x'.repeat(20000) },
	{ file: 'core.log', text: 'one' }, { file: 'fourth.log', text: 'never kept' }, 'not a log',
] }).row;
const kept = withLogs && JSON.parse(withLogs.emulator_logs);
check(kept && kept.length === 3 && kept[0].file === 'crash-20261110.txt' && !JSON.stringify(kept).includes('fourth'), "the emulator's logs: three at most");
check(kept && !kept[0].text.includes('10.0.0.9') && !kept[0].text.includes('/data/porpoise') && kept[0].text.includes('<path>/x.log'), 'and scrubbed again');
check(kept && !kept[1].file.includes('/') && kept[1].text.length === 8 * 1024, 'a file name without folders, a log cut to 8 KB');
check(validate(good).row.emulator_logs === null && validate({ ...good, logs: 'x' }).row.emulator_logs === null, 'none, or not a list: nothing kept');

for (const [what, bad] of [
	['another schema', { ...good, schema: 2 }],
	['a bad install ID', { ...good, install: 'Jordan' }],
	['a bad title ID', { ...good, titleId: '../etc' }],
	['an unknown result', { ...good, result: 'great' }],
	['a bad side', { ...good, side: 'Wii U<script>' }],
	['not an object', [1, 2]],
])
	check(!!validate(bad).error, `turned away: ${what}`);
check(validate({ ...good, firmware: 'Jordan', model: 'CFI-7016', seconds: 999999 }).row.firmware === 'unknown', 'odd fields become unknown');
check(validate({ ...good, app: 'Somebody <b>was</b> here' }).row.app === 'unknown', "an app version that is not one: unknown");
for (const [what, side, titleId] of [
	['a side the app has none of', 'lol', '000500001010ec00'],
	['a Switch title ID no Switch game has', 'switch', 'badc0de500000001'],
	["a Wii U one on the GameCube's side", 'gamecube', '000500001010ec00'],
	['a DS game with a 3DS ID', 'ds', '0004000000030600'],
])
	check(!!validate({ ...good, side, titleId }).error, `turned away: ${what}`);
check(['0100f2c0115b6000', '5a0000001d00ab4a'].every((titleId) => !validate({ ...good, side: 'switch', titleId }).error) &&
	['040074a01bf12000', '5a0000001d00ab4a'].every((titleId) => !validate({ ...good, side: 'switch2', titleId }).error) &&
	!validate({ ...good, side: '3ds', titleId: 'f1e2d3c4b5a69788' }).error && !validate({ ...good, side: 'ds', titleId: 'd500414d00454b43' }).error &&
	!validate({ ...good, side: 'nes', titleId: '6123456789abcdef' }).error && !validate({ ...good, titleId: '0'.repeat(16) }).error,
	'the title IDs the app gives: its own, or made from the file');

const rows = [];
const add = (install, result, received, extra = {}) => rows.push({ ...validate({ ...good, install: install.repeat(32), result, ...extra }).row, received });
add('a', 'ended', 100);
add('b', 'ended', 200, { model: 'base', firmware: '9.00' });
add('c', 'ended', 300);
add('c', 'crashed', 400, { error: 'SIGSEGV in ps5emu::Run' });
add('a', 'failed', 500, { titleId: '0100f2c0115b6000', side: 'switch', name: 'Zelda', error: 'keys missing' });
check(compatibility(rows, 1000).games.find((g) => g.titleId === '0100f2c0115b6000').commonError === null, 'why it failed, from one console: not shown');
add('b', 'failed', 510, { titleId: '0100f2c0115b6000', side: 'switch', name: 'Zelda', error: 'keys missing' });
const table = compatibility(rows, 1000);
const mk8 = table.games.find((g) => g.titleId === '000500001010ec00');
const zelda = table.games.find((g) => g.titleId === '0100f2c0115b6000');
check(mk8 && mk8.consoles === 3 && mk8.sessions === 4 && mk8.ended === 3 && mk8.crashed === 1 && mk8.status === 'mixed', 'the table counts consoles and endings');
check(mk8 && mk8.medianMinutes === 42 && mk8.models.join() === 'base,pro' && mk8.firmware.join() === '11.60,9.00', 'play time, models and firmware');
check(zelda && zelda.status === 'fails' && zelda.commonError === 'keys missing', 'a game that never ended: fails, with why two consoles gave');
const once = compatibility([{ ...validate({ ...good, install: 'e'.repeat(32), result: 'ended' }).row, received: 700 }], 1000).games[0];
check(once && once.status === 'works' && once.consoles === 1, 'a game that ended well on one console: works');
// closed under it says nothing, as status.json and the site count: four ended and one crashed, with ten closed, works
// (the table had said mixed of a game status.json called playable)
const session = (install, result, received) => ({ ...validate({ ...good, install: install.repeat(32), result }).row, received });
const closedToo = compatibility([...'12345'].map((i, n) => session(i, n < 4 ? 'ended' : 'crashed', 100 + n))
	.concat([...'6789abcdef'].map((i, n) => session(i, 'closed', 200 + n))), 1000).games[0];
check(closedToo.status === 'works' && closedToo.closed === 10 && closedToo.sessions === 15, 'closed under it says nothing of the game');
check(compatibility([session('f', 'closed', 700)], 1000).games[0].status === 'few', 'only closed under it: few, as the site says');
// reports kept from before the intake turned away a side or a title ID no copy of the app gives
const keptBefore = [session('1', 'ended', 100), { ...session('2', 'failed', 200), side: 'virtualboy' },
	{ ...session('3', 'failed', 300), side: 'switch', title_id: 'badc0de500000001' }];
check(compatibility(keptBefore, 1000).games.length === 1, 'a report kept from before, of a side or title ID the app never gives: not on the table');
const renamed = [['1', 100], ['2', 200], ['3', 300], ['4', 900], ['5', 950]].map(([install, received], i) =>
	({ ...validate({ ...good, install: install.repeat(32), name: i < 3 ? 'Mario Kart 8' : 'Somebody was here' }).row, received }));
check(compatibility(renamed, 1000).games[0].name === 'Mario Kart 8', "a game's name: the one most consoles gave, not the newest");
const spam = Array.from({ length: 6 }, (_, i) => ({ ...renamed[4], received: 960 + i }));
check(compatibility([renamed[0], renamed[1], ...spam], 1000).games[0].name === 'Mario Kart 8', 'counted by consoles, not by reports');
check(compatibility([renamed[3], renamed[2]], 1000).games[0].name === 'Mario Kart 8' &&
	compatibility([renamed[2], { ...renamed[3], received: 50 }], 1000).games[0].name === 'Somebody was here', 'of as many, the first given');
// many install IDs from one network: one console, its newest sessions, and its say in a name only once
const net = (install, network, received, extra = {}) => ({ ...validate({ ...good, install: install.repeat(32), ...extra }).row, net: network, received });
const flood = Array.from({ length: 30 }, (_, i) => net((i % 16).toString(16), 'beef', 2000 + i, { result: 'failed', name: 'Somebody was here' }));
const flooded = compatibility([net('1', '0a0a', 100), net('2', '0b0b', 200), ...flood], 3000).games[0];
check(flooded.consoles === 3 && flooded.sessions === 2 + SESSIONS_A_NETWORK && flooded.failed === SESSIONS_A_NETWORK && flooded.status === 'mixed',
	`thirty reports from one network: one console, its newest ${SESSIONS_A_NETWORK} sessions`);
check(flooded.well === 2 && flooded.badly === 1, 'and one say in how the game runs');
const mixed = compatibility([net('1', '0a0a', 100), net('1', '0a0a', 110, { result: 'crashed' }), net('2', '0b0b', 200, { result: 'crashed' }),
	net('2', '0b0b', 210, { result: 'failed' }), net('2', '0b0b', 220), net('3', '0c0c', 300, { result: 'closed' })], 3000).games[0];
check(mixed.well === 1 && mixed.badly === 1 && mixed.consoles === 3, "a console's say: well when half its sessions ended well, none when all were closed");
check(flooded.name === 'Mario Kart 8', "and a name one network gave, however many install IDs it made up: not the game's");
add('d', 'crashed', 600, { logs: [{ file: 'core.log', text: 'the emulator log' }] });
const published = JSON.stringify(compatibility(rows, 1000));
check(!published.includes('a'.repeat(32)) && !published.includes('"log"') && !published.includes('install') &&
	!published.includes('emulator log') && !published.includes('core.log'), "the table has no install ID and no log, the emulator's neither");

// -- the sender's network: four hex digits, the same for one /24 or /48 however it is written -------------
const tag = await networkTag('198.51.100.7');
check(/^[0-9a-f]{4}$/.test(tag) && tag === (await networkTag('198.51.100.250')) && tag !== (await networkTag('198.51.101.7')),
	'a network tag: an IPv4 address, by its first three numbers');
check((await networkTag('2001:db8:42::1')) === (await networkTag('2001:0db8:0042:0000:0000:0000:0000:0002')) &&
	(await networkTag('2001:db8:42::1')) !== (await networkTag('2001:db8:43::1')) && (await networkTag('::ffff:198.51.100.9')) === tag,
	'and an IPv6 one, by its first three groups');

// -- the reports read back, for the owner's triage (GET /v1/reports, READ_TOKEN) -------------------------
const q = (text) => readQuery(new URLSearchParams(text));
const newest = q('');
check(newest.sql.endsWith('ORDER BY id DESC LIMIT ?') && newest.values.join() === '50' && newest.sql.includes('emulator_logs'),
	'read: the newest 50 first, with their logs');
const since = q('after=41&side=switch2&result=crashed,failed&title=0100f2c0115b6000&commit=76f7fd&limit=999&logs=0');
check(since.sql.includes('id > ?') && since.sql.includes('side = ?') && since.sql.includes('result IN (?, ?)') && since.sql.includes('title_id = ?') &&
	since.sql.includes('commit_id LIKE ?') && since.sql.endsWith('ORDER BY id ASC LIMIT ?') && !since.sql.includes('log') &&
	since.values.join() === `41,switch2,0100f2c0115b6000,76f7fd%,crashed,failed,${READ_MOST}`,
	'read: after an id, oldest first; side, results, title and commit; at most 200; logs=0 leaves them out');
for (const [what, text] of [['a word for a number', 'after=x'], ['an unknown result', 'result=great'], ['SQL in a side', "side=x' OR 1=1"],
	['a bad title', 'title=../etc'], ['a bad commit', 'commit=zz']])
	check(!!q(text).error, `read: turned away: ${what}`);
const older = q('before=500&limit=10');
check(older.sql.includes('id < ?') && older.sql.endsWith('ORDER BY id DESC LIMIT ?') && older.values.join() === '500,10', 'read: before an id, newest first');

// -- every side the app has is taken: port/retro/registry.h's kSystems, after the launcher's own (launcher.h's SideName) --
const registry = readFileSync(new URL('../../port/retro/registry.h', import.meta.url), 'utf8');
const systems = registry.slice(registry.indexOf('kSystems{{'), registry.indexOf('}};', registry.indexOf('kSystems{{')));
const sides = ['wiiu', '3ds', 'ds', 'switch', 'switch2', ...[...systems.matchAll(/^\s*\{"([a-z0-9]+)", "/gm)].map((m) => m[1])];
check(sides.length > 15 && sides.every((side) => SIDES.includes(side)),
	`every side the app has is taken (src/report.js's sides; missing: ${sides.filter((side) => !SIDES.includes(side)).join(', ') || 'none'})`);

// -- the Worker, over SQLite made from schema.sql as the intake's D1 is ----------------------------------
let sqlite = null;
try {
	sqlite = await import('node:sqlite');
} catch {
	console.log('SKIP  intake: the Worker over SQLite (node:sqlite: Node 22.13 or newer)');
}
if (sqlite) {
	const db = new sqlite.DatabaseSync(':memory:');
	db.exec(readFileSync(new URL('./schema.sql', import.meta.url), 'utf8'));
	const statements = [];
	const statement = (sql, values = []) => ({
		bind: (...given) => statement(sql, given),
		go() {
			statements.push(sql);
			return db.prepare(sql);
		},
		async run() { this.go().run(...values); return { success: true }; },
		async first() { return this.go().get(...values) ?? null; },
		async all() { return { results: this.go().all(...values) }; },
		async batched() { this.go().run(...values); },
	});
	const DB = {
		prepare: (sql) => statement(sql),
		async batch(list) {
			db.exec('BEGIN');
			try {
				for (const one of list) await one.batched();
				db.exec('COMMIT');
			} catch (e) {
				db.exec('ROLLBACK');
				throw e;
			}
		},
	};
	const env = {
		DB, NETWORK_DAILY_REPORTS: '6', DAILY_REPORTS: '12', DAILY_LOG_BYTES: String(1 << 20), BLOCKED_NETWORKS: await networkTag('192.0.2.1'),
		INSTALL_LIMITER: { async limit() { return { success: true }; } },
		ADDRESS_LIMITER: { async limit({ key }) { return { success: key !== '203.0.113.9' }; } },
	};
	const edge = new Map();
	globalThis.caches = { default: { async match(r) { return edge.get(r.url)?.clone(); }, async put(r, response) { edge.set(r.url, response); } } };
	const ctx = { waitUntil() {} };
	const reports = () => db.prepare('SELECT * FROM reports ORDER BY id').all();
	let address = 0;
	const post = (body, headers = {}) => worker.fetch(new Request('https://intake.test/v1/report', {
		method: 'POST', body, headers: { 'content-type': 'application/json', 'cf-connecting-ip': `198.51.${address++ % 200}.7`, ...headers } }), env, ctx);
	const app = process.argv[2] ? readFileSync(process.argv[2], 'utf8') : JSON.stringify({ ...good, result: 'crashed', logs: [{ file: 'core.log', text: 'x' }] });
	check((await post(app, { 'cf-connecting-ip': '198.51.100.7' })).status === 201 && reports().length === 1,
		process.argv[2] ? 'Worker: the report the app wrote is taken' : 'Worker: a report is taken');
	const saved = reports()[0] || {};
	check(typeof saved.received === 'number' && saved.title_id && saved.net === tag && !Object.values(saved).includes('198.51.100.7') && !('logPlaces' in saved),
		"Worker: kept with its time and its network's tag, never its address");
	if (process.argv[2]) {
		const logs = JSON.parse(saved.emulator_logs || '[]');
		check(saved.result === 'crashed' && saved.emulator === 'porpoise' && logs.length === 3 && logs[0].file.startsWith('crash-'),
			"Worker: the app's crash and its emulator's three logs, crash first");
	}
	check((await post('{', {})).status === 400, 'Worker: not JSON: 400, the app drops it');
	check((await post(JSON.stringify({ ...good, schema: 9 }))).status === 400, 'Worker: another schema: 400');
	check((await post(JSON.stringify({ ...good, side: 'switch', titleId: 'badc0de500000001' }))).status === 400, 'Worker: a title ID the app never gives: 400');
	check((await post(app, { 'content-type': 'text/plain' })).status === 415, 'Worker: not JSON by its type: 415');
	check((await post('x'.repeat(70 * 1024))).status === 413, 'Worker: over 64 KB: 413');
	const endless = new ReadableStream({ pull(c) { c.enqueue(new TextEncoder().encode('x'.repeat(8192))); } });
	check((await worker.fetch(new Request('https://intake.test/v1/report', { method: 'POST', body: endless, duplex: 'half',
		headers: { 'content-type': 'application/json' } }), env, ctx)).status === 413, 'Worker: a body with no length, read only to 64 KB: 413');
	check((await post(app, { 'cf-connecting-ip': '203.0.113.9' })).status === 429, 'Worker: over the limit: 429, the app sends it later');
	check((await post(app, { 'cf-connecting-ip': '192.0.2.77' })).status === 403 && reports().length === 1, 'Worker: a network the owner turned away: 403');
	const one = { 'cf-connecting-ip': '203.0.113.50' };
	const fromOne = [];
	for (let i = 0; i < 8; i++)
		fromOne.push((await post(JSON.stringify({ ...good, install: (i + 1).toString(16).repeat(32) }), one)).status);
	check(fromOne.slice(0, 6).every((s) => s === 201) && fromOne.slice(6).every((s) => s === 429),
		'Worker: one network, however many install IDs: NETWORK_DAILY_REPORTS a day, then 429');
	env.DAILY_LOG_BYTES = '200';
	const logged = await post(JSON.stringify({ ...good, install: 'c'.repeat(32), log: 'y'.repeat(300) }));
	check(logged.status === 201 && reports().at(-1).log === '', "Worker: past the day's log bytes: kept, its logs emptied");
	const rest = [];
	for (let i = 0; i < 6; i++) rest.push((await post(JSON.stringify({ ...good, install: 'd'.repeat(32), log: null }))).status);
	check(rest.includes(429) && reports().length === 12, "Worker: past the day's reports: 429, nothing more kept");

	statements.length = 0;
	const first = await (await worker.fetch(new Request('https://intake.test/v1/compatibility.json'), env, ctx)).json();
	const servedText = JSON.stringify(first);
	check(first.games.length === (process.argv[2] ? 2 : 1) && !servedText.includes(saved.install) && !servedText.includes('number 1999') &&
		!servedText.includes('<path>'), 'Worker: the table, with no install ID and no log');
	const mk8 = first.games.find((g) => g.titleId === good.titleId);
	const counts = db.prepare('SELECT COUNT(*) AS sessions, COUNT(DISTINCT net) AS networks, COUNT(DISTINCT install) AS installs FROM reports WHERE log IS NOT NULL AND title_id = ?').get(good.titleId);
	check(mk8 && mk8.consoles === counts.networks && counts.installs > counts.networks && mk8.sessions === counts.sessions - 1,
		`Worker: consoles counted by network, its newest ${SESSIONS_A_NETWORK} sessions each (six install IDs from one: one, five)`);
	const unlogged = reports().filter((r) => r.title_id === good.titleId && r.log === null).length;
	check(unlogged > 0 && mk8.sessions + unlogged + 1 === reports().filter((r) => r.title_id === good.titleId).length,
		'Worker: a report that came with no log, which the app never sends: kept, not counted');
	await worker.scheduled({ cron: '41 * * * *' }, env, ctx);
	statements.length = 0;
	for (let i = 0; i < 5; i++) await worker.fetch(new Request(`https://intake.test/v1/compatibility.json?run=${i}`), env, ctx);
	await worker.fetch(new Request('https://intake.test/v1/compatibility.json'), env, ctx);
	check(!statements.some((sql) => /FROM reports/.test(sql)) && statements.length === 5,
		'Worker: made each hour, kept: a request, with a query or not, never reads the reports');
	check((await worker.fetch(new Request('https://intake.test/v1/reports'), env, ctx)).status === 404, 'Worker: nothing else is served');
	check((await worker.fetch(new Request('https://intake.test/v1/reports', { headers: { authorization: 'Bearer x' } }), env, ctx)).status === 404,
		'Worker: no READ_TOKEN: the reports are not served at all');

	// the reports read back (GET /v1/reports), from the same database
	const token = 't'.repeat(40);
	const reading = { ...env, READ_TOKEN: token };
	const get = (path, auth, headers = {}) => worker.fetch(new Request(`https://intake.test${path}`,
		{ headers: { ...(auth ? { authorization: auth } : {}), ...headers } }), reading, ctx);
	check((await get('/v1/reports')).status === 401 && (await get('/v1/reports', 'Bearer wrong')).status === 401, 'read: no token or a wrong one: 401');
	check((await get('/v1/reports?result=great', `Bearer ${token}`)).status === 400, 'read: a bad filter: 400');
	const stored = reports();
	const answer = await get('/v1/reports?after=0', `Bearer ${token}`);
	const body = await answer.json(), text = JSON.stringify(body);
	check(answer.status === 200 && answer.headers.get('cache-control') === 'no-store' && body.reports.length === stored.length &&
		body.next === stored.at(-1).id, 'read: the reports, never cached, and where to go on from');
	const consoles = new Map();
	body.reports.forEach((r, i) => consoles.set(stored[i].install, (consoles.get(stored[i].install) || new Set()).add(r.console)));
	check(!text.includes(saved.install) && !('install' in body.reports[0]) && body.reports.every((r) => /^[0-9a-f]{12}$/.test(r.console)) &&
		stored.length > consoles.size && [...consoles.values()].every((seen) => seen.size === 1),
		'read: no install ID, a console the same for the same one');
	check(Array.isArray(body.reports[0].logs) && typeof body.reports[0].settings === 'object' && body.reports[0].jit === true,
		"read: the emulator's logs and the settings as JSON");
	const empty = await (await get('/v1/reports?after=99999', `Bearer ${token}`)).json();
	check(empty.reports.length === 0 && empty.next === 99999 && empty.more === false, 'read: nothing new: the same place, no more');
	check((await get('/v1/reports', `Bearer ${token}`, { 'cf-connecting-ip': '203.0.113.9' })).status === 429, 'read: over the limit: 429');

	statements.length = 0;
	await worker.scheduled({ cron: '17 3 * * *' }, env, ctx);
	const hourly = statements.filter((sql) => sql.startsWith('DELETE FROM reports')).length;
	await worker.scheduled({ cron: '41 * * * *' }, env, ctx);
	check(hourly === 1 && statements.filter((sql) => sql.startsWith('DELETE FROM reports')).length === 1 &&
		statements.some((sql) => sql.startsWith('DELETE FROM days')), "Worker: old reports and days' counts go once a day, not every hour");
}

// -- every hour: the site built again, only with a token -------------------------------------------------
const asked = [];
const github = async (url, init) => { asked.push({ url, init }); return new Response(null, { status: 204 }); };
check((await rebuildSite({}, github)) === false && asked.length === 0, 'Worker: no token, no rebuild asked for');
check((await rebuildSite({ PAGES_TOKEN: 't' }, github)) === true && asked.length === 1
	&& asked[0].url === 'https://api.github.com/repos/premohq/Playtendeux/actions/workflows/pages.yml/dispatches'
	&& JSON.parse(asked[0].init.body).ref === 'Playtendeux' && asked[0].init.headers.authorization === 'Bearer t',
	'Worker: with a token, the Pages workflow started on Playtendeux');

console.log(failures ? 'intake: FAILED' : 'intake: all passed');
process.exit(failures ? 1 : 0);
