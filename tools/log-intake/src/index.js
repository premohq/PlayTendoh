// SPDX-License-Identifier: GPL-3.0-or-later
// Playtendeux's report intake, a Cloudflare Worker (README.md):
//   POST /v1/report               one report from the app (application/json, 64 KB at most): checked,
//                                 rate-limited, scrubbed again and kept in D1. 201, or 400 (dropped by the
//                                 app), 403, 413, 415 or 429 (kept by the app and sent later).
//   GET  /v1/compatibility.json   the table GitHub Pages shows: one row a game, no install ID, no log. Made once an
//                                 hour (publish), never for a request, so no request makes the intake read every report.
//   GET  /v1/reports              the reports themselves, logs and all, for the owner's triage
//                                 (tools/triage/fetch_reports.py), with the READ_TOKEN secret alone: none
//                                 set, it answers 404 as if it were not there. No install ID: a console.
// Of the sender one thing is kept, a four-digit tag of its network that some 256 networks share (networkTag); its
// address itself is only the rate limiter's key.

import { MAX_BYTES, validate, compatibility } from './report.js';

const json = (body, status = 200, headers = {}) =>
	new Response(JSON.stringify(body), { status, headers: { 'content-type': 'application/json', ...headers } });

// How much the intake takes (wrangler.toml's vars, else these): reports from one network a day, and from everyone
// a day, and bytes of logs a day. Past a day's logs a report is kept with its logs emptied; past a day's reports, or a
// network's, the app keeps it and sends it another day.
function limits(env) {
	return {
		network: Number(env.NETWORK_DAILY_REPORTS) || 50,
		reports: Number(env.DAILY_REPORTS) || 5000,
		logs: Number(env.DAILY_LOG_BYTES) || 25 * 1024 * 1024,
	};
}

// The sender's network as four hex digits: SHA-256 of an IPv4 address's first three numbers, or an IPv6 one's first
// three groups, cut to 16 bits, so some 256 networks have each tag and it names none. The table counts networks with
// it rather than install IDs, which anyone can make up, and it limits what one network sends (BLOCKED_NETWORKS: tags
// turned away, the owner's to set).
export async function networkTag(address) {
	let prefix = 'unknown';
	const v4 = /(?:^|:)(\d{1,3})\.(\d{1,3})\.(\d{1,3})\.\d{1,3}$/.exec(address);
	if (v4) prefix = v4.slice(1, 4).map(Number).join('.');
	else if (address.includes(':')) {
		const [head, tail] = address.toLowerCase().split('::');
		const front = head ? head.split(':') : [], back = tail ? tail.split(':') : [];
		const groups = [...front, ...Array(Math.max(0, 8 - front.length - back.length)).fill('0'), ...back];
		prefix = groups.slice(0, 3).map((g) => (parseInt(g, 16) || 0).toString(16)).join(':');
	}
	const digest = new Uint8Array(await crypto.subtle.digest('SHA-256', new TextEncoder().encode('playtendoh network ' + prefix)));
	return [...digest.slice(0, 2)].map((b) => b.toString(16).padStart(2, '0')).join('');
}

// The body as text, or null past most bytes: one that gives no length is read only that far
async function readBody(request, most) {
	if (!request.body) return '';
	const reader = request.body.getReader();
	const parts = [];
	let size = 0;
	for (;;) {
		const { done, value } = await reader.read();
		if (done) break;
		size += value.byteLength;
		if (size > most) {
			await reader.cancel();
			return null;
		}
		parts.push(value);
	}
	const bytes = new Uint8Array(size);
	let at = 0;
	for (const part of parts) {
		bytes.set(part, at);
		at += part.byteLength;
	}
	return new TextDecoder().decode(bytes);
}

async function take(request, env) {
	if (!(request.headers.get('content-type') || '').toLowerCase().startsWith('application/json')) return json({ error: 'json only' }, 415);
	const declared = Number(request.headers.get('content-length'));
	if (declared > MAX_BYTES) return json({ error: 'size' }, 413);
	const address = request.headers.get('cf-connecting-ip') || 'unknown';
	if (env.ADDRESS_LIMITER && !(await env.ADDRESS_LIMITER.limit({ key: address })).success) return json({ error: 'later' }, 429);
	const net = await networkTag(address);
	if (String(env.BLOCKED_NETWORKS || '').toLowerCase().split(/[\s,]+/).includes(net)) return json({ error: 'not taken' }, 403);
	const body = await readBody(request, MAX_BYTES);
	if (!body) return json({ error: 'size' }, 413);
	let report;
	try {
		report = JSON.parse(body);
	} catch {
		return json({ error: 'not json' }, 400);
	}
	const { row, error } = validate(report);
	if (error) return json({ error }, 400);
	if (env.INSTALL_LIMITER && !(await env.INSTALL_LIMITER.limit({ key: row.install })).success) return json({ error: 'later' }, 429);
	const now = Math.floor(Date.now() / 1000);
	const most = limits(env);
	const sent = await env.DB.prepare('SELECT COUNT(*) AS count FROM reports WHERE net = ? AND received > ?').bind(net, now - 86400).first();
	if (sent && sent.count >= most.network) return json({ error: 'later' }, 429);
	const day = await env.DB.prepare('INSERT INTO days (day, reports, bytes) VALUES (?, 1, ?) ' +
		'ON CONFLICT (day) DO UPDATE SET reports = reports + 1, bytes = bytes + excluded.bytes RETURNING reports, bytes')
		.bind(Math.floor(now / 86400), (row.log || '').length + (row.emulator_logs || '').length)
		.first();
	if (day && day.reports > most.reports) return json({ error: 'later' }, 429);
	if (day && day.bytes > most.logs) {
		row.log = row.log ? '' : null; // it came with one: it still counts (publish)
		row.emulator_logs = null;
	}
	row.net = net;
	const columns = Object.keys(row);
	await env.DB.prepare(`INSERT INTO reports (received, ${columns.join(', ')}) VALUES (?, ${columns.map(() => '?').join(', ')})`)
		.bind(now, ...columns.map((c) => row[c]))
		.run();
	return json({ ok: true }, 201);
}

// characters of the table a row of `published` holds: D1 keeps 2 MB a row at most, and a character is 4 bytes at most
const PART = 480000;

// The table made from the reports and kept (the hourly cron's, and the first request's before there is one). The app
// sends its log with every report, so one that came with none is not the app's and does not count
export async function publish(env, now = Math.floor(Date.now() / 1000)) {
	const { results } = await env.DB.prepare(
		'SELECT received, install, net, app, side, title_id, name, result, error, seconds, firmware, model FROM reports WHERE log IS NOT NULL'
	).all();
	const body = JSON.stringify(compatibility(results, now));
	const parts = [];
	for (let at = 0; at < body.length; ) {
		let end = Math.min(at + PART, body.length);
		if (end < body.length && /[\uD800-\uDBFF]/.test(body[end - 1])) end--; // never half a character
		parts.push(body.slice(at, end));
		at = end;
	}
	await env.DB.batch([
		env.DB.prepare('DELETE FROM published'),
		...parts.map((part, i) => env.DB.prepare('INSERT INTO published (part, generated, body) VALUES (?, ?, ?)').bind(i, now, part)),
	]);
	return body;
}

// The kept table. A plain request gets the edge's copy, ten minutes old at most; one with a query (the Pages
// workflow's ?run=) the kept one, a few rows read whatever the query
async function table(env, ctx, request) {
	const url = new URL(request.url);
	const plain = !url.search;
	const key = new Request(url.origin + url.pathname);
	if (plain) {
		const hit = await caches.default.match(key);
		if (hit) return hit;
	}
	const { results } = await env.DB.prepare('SELECT body FROM published ORDER BY part').all();
	const body = results.length ? results.map((r) => r.body).join('') : await publish(env);
	const response = new Response(body, {
		headers: { 'content-type': 'application/json', 'cache-control': 'public, max-age=600', 'access-control-allow-origin': '*' },
	});
	if (plain) ctx.waitUntil(caches.default.put(key, response.clone()));
	return response;
}

// -- GET /v1/reports ---------------------------------------------------------------------------------
// Filters (each optional): after (a report's id: those after it, oldest first, for what came since the
// last fetch), before (those before it, newest first, the page after the newest; neither: the newest
// first), since (seconds since 1970), side, emulator, title (a title
// ID), app (a version), commit (its first characters), result (ended, failed, crashed, closed, a comma
// between), limit (1 to READ_MOST, 50 by default) and logs=0 (the reports without their logs).
export const READ_MOST = 200;
const RESULTS = ['ended', 'failed', 'crashed', 'closed'];
const NAMED = /^[a-z0-9][a-z0-9-]{0,23}$/;

export function readQuery(params) {
	const where = [], values = [];
	const number = (name) => {
		const text = params.get(name);
		if (text === null) return null;
		return /^\d{1,12}$/.test(text) ? Number(text) : NaN;
	};
	const after = number('after'), before = number('before'), since = number('since'), limit = number('limit');
	if ([after, before, since, limit].some(Number.isNaN)) return { error: 'after, before, since and limit are whole numbers' };
	if (after !== null) where.push('id > ?'), values.push(after);
	if (before !== null) where.push('id < ?'), values.push(before);
	if (since !== null) where.push('received >= ?'), values.push(since);
	for (const [name, column, shape] of [['side', 'side', NAMED], ['emulator', 'emulator', NAMED], ['title', 'title_id', /^[0-9a-f]{16}$/],
		['app', 'app', /^[0-9][0-9a-z.-]{0,23}$/]]) {
		const value = params.get(name);
		if (value === null) continue;
		if (!shape.test(value)) return { error: `a bad ${name}` };
		where.push(`${column} = ?`), values.push(value);
	}
	const commit = params.get('commit');
	if (commit !== null) {
		if (!/^[0-9a-f]{4,40}$/.test(commit)) return { error: 'a bad commit' };
		where.push('commit_id LIKE ?'), values.push(`${commit}%`);
	}
	const results = params.get('result');
	if (results !== null) {
		const asked = results.split(',');
		if (!asked.length || asked.some((r) => !RESULTS.includes(r))) return { error: `result: ${RESULTS.join(', ')}` };
		where.push(`result IN (${asked.map(() => '?').join(', ')})`), values.push(...asked);
	}
	const logs = params.get('logs') !== '0';
	const ascending = after !== null;
	values.push(Math.min(Math.max(limit ?? 50, 1), READ_MOST));
	const columns = 'id, received, install, app, commit_id, side, emulator, title_id, name, result, error, seconds, firmware, model, jit, hen, settings' +
		(logs ? ', log, emulator_logs' : '');
	return {
		sql: `SELECT ${columns} FROM reports${where.length ? ` WHERE ${where.join(' AND ')}` : ''} ORDER BY id ${ascending ? 'ASC' : 'DESC'} LIMIT ?`,
		values, logs,
	};
}

const hex = (bytes) => [...new Uint8Array(bytes)].map((b) => b.toString(16).padStart(2, '0')).join('');
const digest = async (text) => new Uint8Array(await crypto.subtle.digest('SHA-256', new TextEncoder().encode(text)));

// the token, compared by digest, so the time taken says nothing of it
async function authorized(request, token) {
	const given = (request.headers.get('authorization') || '').replace(/^Bearer\s+/i, '');
	if (!given) return false;
	const [a, b] = await Promise.all([digest(token), digest(given)]);
	let differ = 0;
	for (let i = 0; i < a.length; i++) differ |= a[i] ^ b[i];
	return differ === 0;
}

// an install ID as a console: a hash of it keyed by the token, the same for every report of one console,
// to count them, and never the ID (docs/CRASH-TRIAGE.md, principle 6)
const consoleOf = async (token, install) => hex(await digest(`${token}:${install}`)).slice(0, 12);

const parsed = (text, otherwise) => {
	try {
		return text ? JSON.parse(text) : otherwise;
	} catch {
		return otherwise;
	}
};

async function read(request, env) {
	const token = env.READ_TOKEN || '';
	if (token.length < 32) return json({ error: 'not found' }, 404);
	const address = request.headers.get('cf-connecting-ip') || 'unknown';
	if (env.ADDRESS_LIMITER && !(await env.ADDRESS_LIMITER.limit({ key: address })).success) return json({ error: 'later' }, 429);
	if (!(await authorized(request, token))) return json({ error: 'token' }, 401, { 'www-authenticate': 'Bearer' });
	const query = readQuery(new URL(request.url).searchParams);
	if (query.error) return json({ error: query.error }, 400);
	const { results } = await env.DB.prepare(query.sql).bind(...query.values).all();
	const reports = [];
	for (const row of results) {
		const report = {
			id: row.id, received: row.received, console: await consoleOf(token, row.install), app: row.app, commit: row.commit_id,
			side: row.side, emulator: row.emulator, titleId: row.title_id, name: row.name, result: row.result, error: row.error ?? null,
			seconds: row.seconds ?? null, firmware: row.firmware, model: row.model, jit: !!row.jit, hen: !!row.hen, settings: parsed(row.settings, {}),
		};
		if (query.logs) {
			report.log = row.log ?? null;
			report.logs = parsed(row.emulator_logs, []);
		}
		reports.push(report);
	}
	// next: the id to ask after (or before) next time, the last one served (none: the one asked with); more: a
	// full page, so there may be more
	const asked = new URL(request.url).searchParams, from = asked.get('after') ?? asked.get('before');
	const next = reports.length ? reports[reports.length - 1].id : from === null ? null : Number(from);
	return json({ reports, next, more: reports.length === query.values[query.values.length - 1] }, 200, { 'cache-control': 'no-store' });
}

const DAILY = '17 3 * * *';

// The Pages workflow started on the default branch, with PAGES_TOKEN (a fine-grained token for this repository
// alone, Actions: read and write; `npx wrangler secret put PAGES_TOKEN`). None: nothing is started, and the Worker's
// log says so each hour, as it says what GitHub answered when it is not a start
export async function rebuildSite(env, fetcher = fetch) {
	if (!env.PAGES_TOKEN) {
		console.log('pages dispatch: no PAGES_TOKEN, the site is not built again (README.md, Every hour, for sure)');
		return false;
	}
	const repository = env.PAGES_REPOSITORY || 'premohq/Playtendeux';
	const response = await fetcher(`https://api.github.com/repos/${repository}/actions/workflows/pages.yml/dispatches`, {
		method: 'POST',
		headers: {
			authorization: `Bearer ${env.PAGES_TOKEN}`,
			accept: 'application/vnd.github+json',
			'user-agent': 'playtendoh-reports',
			'x-github-api-version': '2022-11-28',
		},
		body: JSON.stringify({ ref: env.PAGES_BRANCH || 'Playtendeux' }),
	});
	if (response.status !== 204) console.log('pages dispatch', response.status);
	return response.status === 204;
}

export default {
	async fetch(request, env, ctx) {
		const { pathname } = new URL(request.url);
		try {
			if (pathname === '/v1/report' && request.method === 'POST') return await take(request, env);
			if (pathname === '/v1/compatibility.json' && request.method === 'GET') return await table(env, ctx, request);
			if (pathname === '/v1/reports' && request.method === 'GET') return await read(request, env);
			return json({ error: 'not found' }, 404);
		} catch (e) {
			console.log('intake error', String((e && e.message) || e).slice(0, 200));
			return json({ error: 'intake error' }, 500);
		}
	},
	// once a day (wrangler.toml's first cron): reports over 180 days old go, and the days' counts before yesterday.
	// Every hour (its second): the table made again, then the site built from it, as GitHub runs the Pages workflow's
	// own hourly schedule only every few hours
	async scheduled(event, env, ctx) {
		const now = Math.floor(Date.now() / 1000);
		if (event.cron === DAILY) {
			await env.DB.prepare('DELETE FROM reports WHERE received < ?').bind(now - 180 * 86400).run();
			await env.DB.prepare('DELETE FROM days WHERE day < ?').bind(Math.floor(now / 86400) - 1).run();
			return;
		}
		await publish(env, now);
		await rebuildSite(env);
	},
};
