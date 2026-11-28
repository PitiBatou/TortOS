/* Over The Hare's Play Activity and Performance tabs, beside its
 * Files. They read /api/rg/ (src/rikugame_web.h) and draw their charts as
 * SVG here. The tabs live in the page, not in the address: Hare's own hash
 * is the folder being browsed. */
(function () {
'use strict';

const DAY = 86400;
const $ = s => document.querySelector(s);
const esc = s => String(s).replace(/[&<>"]/g, c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' })[c]);
const enc = encodeURIComponent;
/* For a URL inside CSS's url('...'), where an apostrophe would end the string */
const encCSS = s => enc(s).replace(/'/g, '%27');
const fmtH = s => { const m = Math.round(s / 60); return m < 60 ? m + ' min' : (m / 60).toFixed(m < 600 ? 1 : 0) + ' h'; };
const fmtHM = s => { if (s < 60) return Math.round(s) + ' s'; const m = Math.round(s / 60), h = Math.floor(m / 60); return h ? h + 'h' + String(m % 60).padStart(2, '0') : m + ' min'; };
const dayKey = ts => { const d = new Date(ts * 1000); return d.getFullYear() + '-' + String(d.getMonth() + 1).padStart(2, '0') + '-' + String(d.getDate()).padStart(2, '0'); };
const dayLabel = k => new Date(k + 'T12:00').toLocaleDateString(undefined, { month: 'short', day: 'numeric' });
const clock = ts => new Date(ts * 1000).toLocaleTimeString(undefined, { hour: '2-digit', minute: '2-digit' });
/* A listed name's version in brackets (an arcade set's), shown dimmer and
 * left out of a search */
const mainName = t => t.replace(/\s*[([].*$/, '') || t;
const nameHTML = t => { const m = mainName(t); return m === t ? esc(t) : `${esc(m)} <span style="color:var(--dim);font-weight:400">${esc(t.slice(m.length).trim())}</span>`; };
const moby = t => 'https://www.mobygames.com/search/?q=' + enc(mainName(t));
const raGame = id => 'https://retroachievements.org/game/' + id;
const SVGNS = 'http://www.w3.org/2000/svg';
function svgEl(tag, attrs) { const e = document.createElementNS(SVGNS, tag); for (const k in attrs) e.setAttribute(k, attrs[k]); return e; }

let app, playEl, perfEl, tip, view = 'files';
let P = null, PERF = null;
let range = 'today', sortBy = 'time', openGame = null, sel = null;
const showAll = {};

function showTip(e, html) { tip.innerHTML = html; tip.hidden = false; tip.style.left = Math.min(e.clientX + 12, innerWidth - tip.offsetWidth - 8) + 'px'; tip.style.top = (e.clientY + 14) + 'px'; }
function hideTip() { tip.hidden = true; }

async function getJSON(url) {
	const r = await fetch(url, { credentials: 'same-origin' });
	if (!r.ok) throw new Error(r.status === 401 ? 'Sign in first.' : 'The device answered ' + r.status + '.');
	return r.json();
}

/* ---------- the data ---------- */

async function loadPlay() {
	const d = await getJSON('/api/rg/play');
	const games = {};
	for (const [k, g] of Object.entries(d.games)) {
		const set = g.set && g.set.ach ? { game: g.set.game, title: g.set.title, ach: g.set.ach.map(a => ({ id: a[0], pts: a[1], t: a[2], d: a[3], e: a[4], at: a[5], badge: a[6] })) } : null;
		games[k] = { title: g.title, art: !!g.art, set };
	}
	const sessions = d.sessions.map(s => ({ start: s[0], secs: s[1], tag: s[2], stem: s[3], title: (games[s[2] + '\t' + s[3]] || {}).title || s[3] })).sort((a, b) => a.start - b.start);
	P = { now: Date.now() / 1000, user: d.user, sys: d.systems, games, sessions };
}
const sysName = t => (P.sys[t] || [t])[0];
const sysCol = t => (P.cols && P.cols[t]) || (P.sys[t] || [0, '#8c8c8c'])[1];

/* Each shelf's accent, except where two shelves in view share a colour (the
 * PC Engine and its CD, NES and Master System): the less played one turns
 * round the colour wheel until the charts can tell them apart */
function rgb(h) { const n = parseInt(h.slice(1), 16); return [n >> 16, (n >> 8) & 255, n & 255]; }
function turn(h, deg) {
	let [r, g, b] = rgb(h).map(v => v / 255); const mx = Math.max(r, g, b), mn = Math.min(r, g, b), l = (mx + mn) / 2, d = mx - mn;
	let hue = 0, sat = d ? d / (1 - Math.abs(2 * l - 1)) : 0;
	if (d) hue = mx === r ? ((g - b) / d) % 6 : mx === g ? (b - r) / d + 2 : (r - g) / d + 4;
	if (sat < .25) sat = .55;
	hue = ((hue * 60 + deg) % 360 + 360) % 360;
	const c = (1 - Math.abs(2 * l - 1)) * sat, x = c * (1 - Math.abs((hue / 60) % 2 - 1)), m = l - c / 2;
	const [r1, g1, b1] = hue < 60 ? [c, x, 0] : hue < 120 ? [x, c, 0] : hue < 180 ? [0, c, x] : hue < 240 ? [0, x, c] : hue < 300 ? [x, 0, c] : [c, 0, x];
	return '#' + [r1, g1, b1].map(v => Math.round((v + m) * 255).toString(16).padStart(2, '0')).join('');
}
function distinctCols(S, more) {
	const time = {}; S.forEach(s => time[s.tag] = (time[s.tag] || 0) + s.secs);
	const tags = [...new Set([...Object.keys(time).sort((a, b) => time[b] - time[a]), ...(more || [])])];
	const taken = [], far = c => taken.every(o => { const a = rgb(c), b = rgb(o); return Math.hypot(a[0] - b[0], a[1] - b[1], a[2] - b[2]) > 70; });
	P.cols = {};
	tags.forEach(t => { const base = (P.sys[t] || [0, '#8c8c8c'])[1]; let c = base; for (let k = 1; k < 12 && !far(c); k++) c = turn(base, 30 * k * (k % 2 ? 1 : -1)); P.cols[t] = c; taken.push(c); });
}

/* ---------- Play Activity ---------- */

const RANGES = [['today', 'Today'], ['7', 'Last 7 days'], ['30', 'Last 30 days'], ['all', 'All time']];
function inRange() {
	const today = dayKey(P.now);
	if (range === 'all') return P.sessions;
	if (range === 'today') return P.sessions.filter(s => dayKey(s.start) === today);
	const from = P.now - (+range) * DAY;
	return P.sessions.filter(s => s.start >= from);
}
function chips(el, list, cur, set) {
	el.innerHTML = '';
	list.forEach(([k, l]) => { const b = document.createElement('button'); b.className = 'rg-chip'; b.textContent = l; b.setAttribute('aria-pressed', k === cur); b.onclick = () => set(k); el.append(b); });
}
const setOf = g => (P.games[g.tag + '\t' + g.stem] || {}).set;
function setStats(st) { const e = st.ach.filter(a => a.e); return { n: e.length, of: st.ach.length, pts: e.reduce((x, a) => x + a.pts, 0), ptsOf: st.ach.reduce((x, a) => x + a.pts, 0), pend: e.filter(a => a.e === 'p').length }; }
function cover(g) {
	const c = sysCol(g.tag), info = P.games[g.tag + '\t' + g.stem] || {};
	return info.art ? `<div class="rg-cover" style="background-image:url('/api/rg/art?t=${encCSS(g.tag)}&f=${encCSS(g.stem)}')"></div>`
	                : `<div class="rg-cover" style="background:linear-gradient(160deg, ${c}, #11131a)">${esc(g.tag)}</div>`;
}
function badge(a) {
	if (a.badge) return `<img class="rg-badge" loading="lazy" alt="" src="https://media.retroachievements.org/Badge/${enc(a.badge)}${a.e ? '' : '_lock'}.png" onerror="this.outerHTML='<div class=&quot;rg-badge&quot; style=&quot;background:var(--panel-hi);color:var(--dim)&quot;>${a.pts}</div>'">`;
	const h = (a.id * 47) % 360;
	return `<div class="rg-badge" style="background:${a.e ? `hsl(${h} 70% 62%)` : 'var(--panel-hi)'};color:${a.e ? 'var(--ground)' : 'var(--dim)'}">${a.pts}</div>`;
}

function renderPlay() {
	const el = playEl;
	el.innerHTML = `
		<div class="rg-row"><h2>Play Activity</h2><div class="rg-chips" data-range></div></div>
		<div class="rg-stats" data-stats></div>
		<div class="rg-row"><h2 data-ghead></h2><div class="rg-chips" data-sort></div></div>
		<div class="rg-games" data-games></div>
		<div class="rg-panel" style="margin-top:16px"><h3 data-dhead></h3><svg class="rg-chart" data-daily></svg><div class="rg-legend" data-legend></div></div>
		<div class="rg-grid2">
			<div class="rg-panel"><h3>By system</h3><div class="rg-sysbars" data-sys></div></div>
			<div class="rg-panel"><h3>When you play</h3><div class="rg-heat" data-heat></div></div>
		</div>
		<div class="rg-row"><h2>RetroAchievements</h2><a data-prof target="_blank" rel="noopener"></a></div>
		<div class="rg-stats" data-rastats></div>
		<div class="rg-grid2">
			<div class="rg-panel"><h3>Completion by system</h3><div class="rg-sysbars" data-rasys></div></div>
			<div class="rg-panel"><h3>Closest to mastering</h3><div class="rg-closest" data-raclose></div></div>
		</div>
		<div class="rg-panel" style="margin-top:10px"><h3>Unlocks by day</h3><svg class="rg-chart" data-radays></svg><p data-ranote style="margin:6px 0 0;color:var(--dim);font-size:13px"></p></div>
		<div class="rg-row"><h2>Notes</h2></div>
		<ul class="rg-notes" data-notes></ul>`;
	const q = s => el.querySelector(s);
	chips(q('[data-range]'), RANGES, range, k => { range = k; renderPlay(); });
	chips(q('[data-sort]'), [['time', 'Time played'], ['sessions', 'Sessions'], ['recent', 'Recent']], sortBy, k => { sortBy = k; renderPlay(); });
	const S = inRange(), total = S.reduce((a, s) => a + s.secs, 0), today = dayKey(P.now);
	/* The shelves in the time charts first, then those in the RetroAchievements panels */
	distinctCols(S, Object.entries(P.games).filter(([, g]) => g.set && g.set.ach.some(a => a.e)).map(([k]) => k.split('\t')[0]));
	const games = new Map();
	S.forEach(s => { const k = s.tag + '\t' + s.stem; const g = games.get(k) || { tag: s.tag, stem: s.stem, title: s.title, secs: 0, n: 0, first: s.start, last: s.start, days: new Set(), list: [] }; g.secs += s.secs; g.n++; g.first = Math.min(g.first, s.start); g.last = Math.max(g.last, s.start); g.days.add(dayKey(s.start)); g.list.push(s); games.set(k, g); });
	const days = new Set(S.map(s => dayKey(s.start)));
	q('[data-stats]').innerHTML = [[fmtH(total), 'played'], [S.length, 'sessions'], [games.size, 'games'], [days.size, 'days played']].map(([v, k]) => `<div class="rg-stat"><div class="v">${v}</div><div class="k">${k}</div></div>`).join('');

	/* the games first */
	q('[data-ghead]').textContent = range === 'today' ? 'Played today' : 'Most played';
	const G = [...games.values()].sort(sortBy === 'time' ? (a, b) => b.secs - a.secs : sortBy === 'sessions' ? (a, b) => b.n - a.n : (a, b) => b.last - a.last);
	const gl = q('[data-games]');
	if (!G.length) gl.innerHTML = `<div class="rg-empty">${range === 'today' ? 'Nothing played yet today.' : 'Nothing played in this period.'}</div>`;
	G.slice(0, 15).forEach(g => {
		const key = g.tag + '\t' + g.stem, open = openGame === key, st = setOf(g), ss = st && setStats(st);
		const d = document.createElement('div'); d.className = 'rg-game'; d.setAttribute('aria-expanded', open); d.tabIndex = 0;
		const recs = (PERF || []).filter(r => r.tag === g.tag && r.stem === g.stem).length;
		d.innerHTML = `${cover(g)}<div style="min-width:0"><div class="t">${nameHTML(g.title)}${ss ? `<span class="rg-rapill">${ss.n}/${ss.of}</span>` : ''}</div>
			<div class="s">${esc(sysName(g.tag))} · ${range === 'today' ? 'at ' + g.list.map(x => clock(x.start)).slice(-3).join(', ') : 'last played ' + dayLabel(dayKey(g.last))}</div>${ss ? `<div class="rg-prog"><span style="width:${(ss.n / ss.of * 100).toFixed(1)}%"></span></div>` : ''}</div>
			<div class="m">${fmtHM(g.secs)}<small>${g.n} session${g.n > 1 ? 's' : ''}</small></div>`;
		if (open) {
			const longest = g.list.reduce((m, s) => s.secs > m.secs ? s : m, g.list[0]);
			const det = document.createElement('div'); det.className = 'rg-detail';
			det.innerHTML = `<div>First played ${dayLabel(dayKey(g.first))}, on ${g.days.size} day${g.days.size > 1 ? 's' : ''}; average session ${fmtHM(g.secs / g.n)}; longest ${fmtHM(longest.secs)} on ${dayLabel(dayKey(longest.start))}.</div>
				<div class="rg-links"><a href="${moby(g.title)}" target="_blank" rel="noopener">MobyGames ↗</a>${st ? `<a href="${raGame(st.game)}" target="_blank" rel="noopener">RetroAchievements ↗</a>` : ''}${recs ? `<a href="#" data-recs>${recs} recording${recs > 1 ? 's' : ''}</a>` : ''}</div>`;
			if (st) {
				const list = [...st.ach].sort((a, b) => (!!b.e - !!a.e) || (b.at - a.at)), all = !!showAll[key];
				det.insertAdjacentHTML('beforeend', `<div><b>${ss.n} of ${ss.of} achievements, ${ss.pts} of ${ss.ptsOf} points</b>${ss.pend ? ` · ${ss.pend} waiting to sync to your account` : ''}</div>
					<div class="rg-achs">${list.slice(0, all ? list.length : 9).map(a => `<div class="rg-ach${a.e ? '' : ' locked'}">${badge(a)}<div style="min-width:0"><div class="at">${esc(a.t)}</div><div class="ad">${esc(a.d)}</div></div><div class="ap">${a.pts} pts<small>${a.e ? (a.e === 'p' ? 'pending sync' : a.at ? dayLabel(dayKey(a.at)) : 'earned') : 'locked'}</small></div></div>`).join('')}</div>
					${list.length > 9 ? `<button class="rg-btn" data-all>${all ? 'Show fewer' : 'Show all ' + list.length}</button>` : ''}`);
				const more = det.querySelector('[data-all]'); if (more) more.onclick = e => { e.stopPropagation(); showAll[key] = !all; renderPlay(); };
			}
			const r = det.querySelector('[data-recs]'); if (r) r.onclick = e => { e.preventDefault(); e.stopPropagation(); perfFilter = { tag: g.tag, stem: g.stem }; show('perf'); };
			det.onclick = e => e.stopPropagation();
			d.append(det);
		}
		d.onclick = () => { openGame = open ? null : key; renderPlay(); };
		d.onkeydown = e => { if (e.key === 'Enter' && e.target === d) d.onclick(); };
		gl.append(d);
	});

	/* the day, or the days */
	const per = {}; S.forEach(s => { const k = dayKey(s.start); (per[k] = per[k] || {})[s.tag] = (per[k][s.tag] || 0) + s.secs; });
	const tags = [...new Set(S.map(s => s.tag))].sort((a, b) => S.filter(s => s.tag === b).reduce((x, s) => x + s.secs, 0) - S.filter(s => s.tag === a).reduce((x, s) => x + s.secs, 0));
	q('[data-dhead]').textContent = range === 'today' ? 'Your day, ' + dayLabel(today) : 'Time played each day';
	if (range === 'today') dayTimeline(q('[data-daily]'), S, today);
	else dailyBars(q('[data-daily]'), S, per, tags);
	q('[data-legend]').innerHTML = tags.map(t => `<span><i class="rg-dot" style="background:${sysCol(t)}"></i>${esc(sysName(t))}</span>`).join('');

	const bySys = tags.map(t => [t, S.filter(s => s.tag === t).reduce((a, s) => a + s.secs, 0)]);
	const maxS = Math.max(1, ...bySys.map(x => x[1]));
	q('[data-sys]').innerHTML = bySys.map(([t, v]) => `<div class="rg-sysbar"><span class="name"><span class="rg-dot" style="background:${sysCol(t)}"></span>${esc(sysName(t))}</span><span class="track"><span style="width:${(v / maxS * 100).toFixed(1)}%;background:${sysCol(t)}"></span></span><span class="h">${fmtH(v)}</span></div>`).join('') || '<p style="color:var(--dim)">Nothing yet.</p>';

	const heat = Array.from({ length: 7 }, () => Array(24).fill(0));
	S.forEach(s => { for (let t = s.start; t < s.start + s.secs; t += 300) { const d = new Date(t * 1000); heat[(d.getDay() + 6) % 7][d.getHours()] += Math.min(300, s.start + s.secs - t); } });
	const hm = Math.max(1, ...heat.flat()), wd = ['Mon', 'Tue', 'Wed', 'Thu', 'Fri', 'Sat', 'Sun'];
	let hh = '<span class="lab"></span>' + Array.from({ length: 24 }, (_, h) => `<span class="lab">${h % 6 ? '' : h}</span>`).join('');
	heat.forEach((row, d) => { hh += `<span class="lab">${wd[d]}</span>` + row.map((v, h) => `<span title="${wd[d]} ${h}:00, ${fmtHM(v)}" style="${v ? `background:color-mix(in srgb, var(--accent) ${Math.round(15 + 85 * v / hm)}%, var(--panel-hi))` : ''}"></span>`).join(''); });
	q('[data-heat]').innerHTML = hh;

	const ra = renderRA(q);

	/* notes */
	const notes = [];
	if (bySys.length && total) notes.push(['', `${sysName(bySys[0][0])} is ${Math.round(bySys[0][1] / total * 100)}% of your play time${range === 'all' ? '' : ' in this period'}.`]);
	if (G.length) { const t = [...games.values()].sort((a, b) => b.secs - a.secs)[0]; notes.push(['good', `Most played: ${t.title}, ${fmtHM(t.secs)} over ${t.n} session${t.n > 1 ? 's' : ''}.`]); }
	const longest = S.reduce((m, s) => s.secs > (m ? m.secs : 0) ? s : m, null);
	if (longest && range !== 'today') notes.push(['', `Longest session: ${longest.title}, ${fmtHM(longest.secs)} on ${dayLabel(dayKey(longest.start))}.`]);
	const short = S.filter(s => s.secs < 60).length; if (short) notes.push(['warn', `${short} session${short > 1 ? 's' : ''} lasted under a minute: launches backed out of, or quick checks.`]);
	if (range !== 'today') { const best = Object.entries(per).sort((a, b) => Object.values(b[1]).reduce((x, y) => x + y, 0) - Object.values(a[1]).reduce((x, y) => x + y, 0))[0]; if (best) notes.push(['', `Busiest day: ${dayLabel(best[0])}, ${fmtHM(Object.values(best[1]).reduce((x, y) => x + y, 0))}.`]); }
	if (ra.earned) { const b = ra.sets.filter(o => o.s.n).sort((a, b) => b.s.n - a.s.n)[0]; notes.push(['good', `RetroAchievements: ${ra.earned} unlocked for ${ra.pts} points, most in ${b.title} (${b.s.n} of ${b.s.of}).`]); }
	if (ra.pend) notes.push(['warn', `${ra.pend} achievement${ra.pend > 1 ? 's' : ''} waiting to be sent to your RetroAchievements account; they go next time the device is online.`]);
	const untouched = ra.sets.filter(o => !o.s.n && S.some(s => s.tag === o.tag && s.stem === o.stem && s.secs > 600));
	if (untouched.length) notes.push(['', `Played over 10 minutes with no unlock yet: ${untouched.slice(0, 3).map(o => o.title).join(', ')}.`]);
	q('[data-notes]').innerHTML = notes.map(([c, t]) => `<li class="${c}">${esc(t)}</li>`).join('') || '<li>Nothing to say yet.</li>';
}

function dailyBars(svg, S, per, tags) {
	const allDays = [], first = range === 'all' ? (P.sessions[0] || { start: P.now }).start : P.now - (+range - 1) * DAY;
	for (let d = new Date(first * 1000), end = new Date(P.now * 1000); d <= end; d.setDate(d.getDate() + 1)) allDays.push(dayKey(d / 1000));
	const top = Math.max(1, Math.ceil(Math.max(0, ...allDays.map(k => Object.values(per[k] || {}).reduce((a, b) => a + b, 0) / 3600))));
	const W = 960, H = 220, L = 34, B = 24, bw = (W - L - 8) / Math.max(1, allDays.length);
	svg.setAttribute('viewBox', `0 0 ${W} ${H}`);
	for (let h = 0; h <= top; h += Math.max(1, Math.round(top / 4))) { const y = H - B - (h / top) * (H - B - 10); svg.append(svgEl('line', { x1: L, x2: W, y1: y, y2: y, stroke: 'var(--line)' })); const t = svgEl('text', { x: L - 6, y: y + 4, 'text-anchor': 'end' }); t.textContent = h + 'h'; svg.append(t); }
	allDays.forEach((k, i) => {
		let y = H - B; const x = L + i * bw + bw * .15, w = bw * .7;
		tags.forEach(t => { const v = (per[k] || {})[t] || 0; if (!v) return; const h = (v / 3600 / top) * (H - B - 10); y -= h;
			const r = svgEl('rect', { x, y, width: w, height: Math.max(h, 1), fill: sysCol(t), rx: 2 });
			r.addEventListener('mousemove', e => showTip(e, `${dayLabel(k)} · <b>${esc(sysName(t))}</b> ${fmtHM(v)}`)); r.addEventListener('mouseleave', hideTip); svg.append(r); });
		if (allDays.length <= 14 || i % Math.ceil(allDays.length / 10) === 0) { const t = svgEl('text', { x: x + w / 2, y: H - 6, 'text-anchor': 'middle' }); t.textContent = dayLabel(k); svg.append(t); }
	});
}

function dayTimeline(svg, S, today) {
	const byGame = new Map(); S.forEach(s => { const k = s.tag + '\t' + s.stem; if (!byGame.has(k)) byGame.set(k, []); byGame.get(k).push(s); });
	const lanes = [...byGame.values()].sort((a, b) => b.reduce((x, s) => x + s.secs, 0) - a.reduce((x, s) => x + s.secs, 0));
	const W = 960, LANE = 26, T = 8, B = 24, L = 190, H = T + Math.max(1, lanes.length) * LANE + B;
	svg.setAttribute('viewBox', `0 0 ${W} ${H}`);
	/* The hours played, three at least, rather than the whole day */
	const day0 = new Date(today + 'T00:00').getTime() / 1000;
	let h0 = S.length ? Math.floor((Math.min(...S.map(s => s.start)) - day0) / 3600) : 0;
	let h1 = S.length ? Math.ceil((Math.max(...S.map(s => s.start + s.secs)) - day0) / 3600) : 24;
	if (h1 - h0 < 3) { h1 = Math.min(24, h0 + 3); h0 = Math.max(0, h1 - 3); }
	const span = (h1 - h0) * 3600, d0 = day0 + h0 * 3600, X = ts => L + Math.max(0, Math.min(1, (ts - d0) / span)) * (W - L - 8);
	for (let h = h0, st = h1 - h0 > 8 ? 3 : 1; h <= h1; h += st) { const x = X(day0 + h * 3600); svg.append(svgEl('line', { x1: x, x2: x, y1: T, y2: H - B, stroke: 'var(--line)' })); const t = svgEl('text', { x, y: H - 6, 'text-anchor': h === h1 ? 'end' : 'middle' }); t.textContent = h + ':00'; svg.append(t); }
	if (!lanes.length) { const t = svgEl('text', { x: W / 2, y: T + 16, 'text-anchor': 'middle' }); t.textContent = 'Nothing played yet today'; svg.append(t); return; }
	lanes.forEach((list, i) => {
		const y = T + i * LANE, name = list[0].title, lab = svgEl('text', { x: L - 10, y: y + LANE / 2 + 4, 'text-anchor': 'end' });
		lab.textContent = name.length > 26 ? name.slice(0, 25) + '…' : name; svg.append(lab);
		list.forEach(s => { const x = X(s.start), w = Math.max(3, X(s.start + s.secs) - x);
			const r = svgEl('rect', { x, y: y + 5, width: w, height: LANE - 10, rx: 3, fill: sysCol(s.tag) });
			r.addEventListener('mousemove', e => showTip(e, `<b>${esc(name)}</b> · ${clock(s.start)}, ${fmtHM(s.secs)}`)); r.addEventListener('mouseleave', hideTip); svg.append(r); });
	});
}

function renderRA(q) {
	const sets = Object.entries(P.games).filter(([, g]) => g.set).map(([k, g]) => ({ tag: k.split('\t')[0], stem: k.split('\t')[1], title: g.title, st: g.set, s: setStats(g.set) }));
	const earned = sets.reduce((x, o) => x + o.s.n, 0), pts = sets.reduce((x, o) => x + o.s.pts, 0), pend = sets.reduce((x, o) => x + o.s.pend, 0);
	const mastered = sets.filter(o => o.s.n && o.s.n === o.s.of).length, started = sets.filter(o => o.s.n).length;
	const prof = q('[data-prof]'); prof.textContent = P.user ? 'Your profile ↗' : ''; prof.href = 'https://retroachievements.org/user/' + enc(P.user || '');
	q('[data-rastats]').innerHTML = [[earned, 'achievements'], [pts, 'points'], [started + ' / ' + sets.length, 'games started'], [mastered, 'mastered']].map(([v, k]) => `<div class="rg-stat"><div class="v">${v}</div><div class="k">${k}</div></div>`).join('');
	const bySys = {}; sets.forEach(o => { const b = bySys[o.tag] = bySys[o.tag] || { n: 0, of: 0 }; b.n += o.s.n; b.of += o.s.of; });
	q('[data-rasys]').innerHTML = Object.entries(bySys).filter(([, b]) => b.n).sort((a, b) => b[1].n / b[1].of - a[1].n / a[1].of).map(([t, b]) => `<div class="rg-sysbar"><span class="name"><span class="rg-dot" style="background:${sysCol(t)}"></span>${esc(sysName(t))}</span><span class="track"><span style="width:${(b.n / b.of * 100).toFixed(1)}%;background:#ffd24a"></span></span><span class="h">${b.n}/${b.of}</span></div>`).join('') || '<p style="color:var(--dim)">None yet.</p>';
	q('[data-raclose]').innerHTML = sets.filter(o => o.s.n && o.s.n < o.s.of).sort((a, b) => (a.s.of - a.s.n) - (b.s.of - b.s.n)).slice(0, 5).map(o => `<div><b>${esc(o.title)}</b><span style="color:var(--dim)">${o.s.of - o.s.n} to go</span></div>`).join('') || '<p style="color:var(--dim)">None started yet.</p>';
	/* unlocks by day, from the times kept since the feature came */
	const per = {}; let undated = 0;
	sets.forEach(o => o.st.ach.filter(a => a.e).forEach(a => { if (!a.at) { undated++; return; } const k = dayKey(a.at); (per[k] = per[k] || {})[o.tag] = (per[k][o.tag] || 0) + 1; }));
	const svg = q('[data-radays]'), allDays = [];
	const first = Math.min(P.now - 29 * DAY, ...Object.keys(per).map(k => new Date(k + 'T12:00').getTime() / 1000));
	for (let d = new Date(first * 1000), end = new Date(P.now * 1000); d <= end; d.setDate(d.getDate() + 1)) allDays.push(dayKey(d / 1000));
	const W = 960, H = 150, L = 34, B = 24, bw = (W - L - 8) / allDays.length; svg.setAttribute('viewBox', `0 0 ${W} ${H}`);
	const top = Math.max(2, ...allDays.map(k => Object.values(per[k] || {}).reduce((a, b) => a + b, 0)));
	for (let v = 0; v <= top; v += Math.max(1, Math.ceil(top / 4))) { const y = H - B - v / top * (H - B - 10); svg.append(svgEl('line', { x1: L, x2: W, y1: y, y2: y, stroke: 'var(--line)' })); const t = svgEl('text', { x: L - 6, y: y + 4, 'text-anchor': 'end' }); t.textContent = v; svg.append(t); }
	allDays.forEach((k, i) => { let y = H - B; const x = L + i * bw + bw * .15, w = bw * .7;
		Object.entries(per[k] || {}).forEach(([t, v]) => { const h = v / top * (H - B - 10); y -= h; const r = svgEl('rect', { x, y, width: w, height: h, fill: sysCol(t), rx: 2 }); r.addEventListener('mousemove', e => showTip(e, `${dayLabel(k)} · <b>${esc(sysName(t))}</b> ${v} unlock${v > 1 ? 's' : ''}`)); r.addEventListener('mouseleave', hideTip); svg.append(r); });
		if (i % Math.ceil(allDays.length / 10) === 0) { const t = svgEl('text', { x: x + w / 2, y: H - 6, 'text-anchor': 'middle' }); t.textContent = dayLabel(k); svg.append(t); } });
	q('[data-ranote]').textContent = undated ? `${undated} achievement${undated > 1 ? 's were' : ' was'} earned before unlock times were kept, so ${undated > 1 ? 'they have' : 'it has'} no day here.` : '';
	return { earned, pts, pend, sets };
}

/* ---------- Performance ---------- */

let perfFilter = null;
async function loadPerf() {
	const list = await getJSON('/api/rg/perf');
	PERF = list.map(r => {
		const m = r.name.match(/^(\d{4})-(\d{2})-(\d{2})_(\d{2})-(\d{2})-(\d{2}) (\S+) (.*)$/);
		const when = r.summary && r.summary.start ? r.summary.start : m ? new Date(+m[1], m[2] - 1, +m[3], +m[4], +m[5], +m[6]).getTime() / 1000 : 0;
		/* A replay of a recording (diatom names it so, and its summary says of which) */
		const replay = / \(replay\)$/.test(r.name) || !!(r.summary && r.summary.replay);
		const tag = m ? m[7] : '', stem = (m ? m[8] : r.name).replace(/ \(replay\)$/, '');
		return { name: r.name, tag, stem, when, sum: r.summary, frames: r.frames, system: r.system, replay };
	});
}
function verdict(s) {
	if (!s || !(s.full >= 0)) return ['none', s && s.empty ? 'No frames' : 'Reading…'];
	return s.full > 0.98 ? ['good', 'Full speed'] : s.full > 0.9 ? ['warn', 'Brief slowdowns'] : ['bad', 'Struggling'];
}
const recTitle = r => ((P && P.games[r.tag + '\t' + r.stem]) || {}).title || r.stem.replace(/\s*\([^)]*\)/g, '');
const fileURL = (r, n) => `/api/rg/perf/file?n=${enc(r.name + n)}`;

function parseCSV(text) {
	const lines = text.trim().split('\n'), head = lines.shift().split(',');
	return lines.map(l => { const v = l.split(','), o = {}; head.forEach((h, i) => o[h] = +v[i]); return o; });
}
async function readSystem(r) {
	const res = await fetch(fileURL(r, '.system.csv'), { credentials: 'same-origin' });
	if (!res.ok) throw new Error('The recording could not be read.');
	return parseCSV(await res.text());
}

/* A recording's figures as diatom's summary gives them, worked out from its
 * system.csv for one that has none (recorded before summaries, or cut short
 * by a power-off) */
function summarize(rows) {
	const play = rows.filter(x => x.fps > 0 && x.target_fps > 0);
	if (!play.length) return { empty: true };
	const mean = f => play.reduce((a, x) => a + f(x), 0) / play.length;
	const off = rows.filter(x => x.bat_mw > 0 && !(x.charging > 0));
	return {
		secs: rows[rows.length - 1].t_ms / 1000,
		target: mean(x => x.target_fps), fps: mean(x => x.fps),
		full: play.filter(x => x.fps >= x.target_fps * .97).length / play.length,
		late: play.reduce((a, x) => a + Math.max(0, x.late), 0),
		core_ms: mean(x => Math.max(0, x.core_ms)),
		cpu_c_max: Math.max(...rows.map(x => x.cpu_c)),
		cpu_top_mhz: Math.max(...rows.map(x => x.cpu_max_mhz)),
		mw: off.length ? off.reduce((a, x) => a + x.bat_mw, 0) / off.length : 0,
		bat_end: rows[rows.length - 1].bat_pct,
		charging: rows.some(x => x.charging > 0) ? 1 : 0,
	};
}

function renderPerf() {
	const el = perfEl;
	const tags = [...new Set(PERF.map(r => r.tag))];
	if (P) distinctCols(PERF.map(r => ({ tag: r.tag, secs: 1 })));
	el.innerHTML = `<div class="rg-row"><h2>Performance</h2><div class="rg-chips"><select class="rg-chip" data-sys aria-label="System"><option value="">All systems</option>${tags.map(t => `<option value="${esc(t)}">${esc(P ? sysName(t) : t)}</option>`).join('')}</select>
		<input class="rg-chip" data-q placeholder="Game" aria-label="Game" style="width:10em"></div></div><div class="rg-recs" data-list></div><div data-detail></div>`;
	const fs = el.querySelector('[data-sys]'), fq = el.querySelector('[data-q]');
	if (perfFilter) { fs.value = perfFilter.tag; fq.value = mainName(recTitle(perfFilter)); perfFilter = null; }
	const draw = () => {
		const list = PERF.filter(r => (!fs.value || r.tag === fs.value) && (!fq.value || recTitle(r).toLowerCase().includes(fq.value.toLowerCase())));
		const box = el.querySelector('[data-list]'); box.innerHTML = '';
		if (!PERF.length) box.innerHTML = '<div class="rg-empty">No recordings yet. Turn on Record in a game\'s Info page (MENU, then Info) and play: each game you play is recorded until you turn it off.</div>';
		let lastDay = '';
		list.forEach(r => {
			const k = dayKey(r.when); if (k !== lastDay) { const d = document.createElement('div'); d.className = 'rg-day'; d.textContent = new Date(r.when * 1000).toLocaleDateString(undefined, { weekday: 'long', month: 'long', day: 'numeric' }); box.append(d); lastDay = k; }
			const v = verdict(r.sum), s = r.sum || {};
			const row = document.createElement('div'); row.className = 'rg-rec'; row.setAttribute('aria-selected', r.name === sel); row.tabIndex = 0;
			row.innerHTML = `<div class="n"><b>${nameHTML(recTitle(r))}</b><span><span class="rg-dot" style="background:${P ? sysCol(r.tag) : 'var(--dim)'}"></span>${esc(P ? sysName(r.tag) : r.tag)} · ${clock(r.when)}${s.secs ? ' · ' + fmtHM(s.secs) : ''}</span></div>
				<div>${r.replay ? '<span class="rg-pill none">Replay</span> ' : ''}<span class="rg-pill ${v[0]}">${v[1]}</span></div><div class="f hide">${s.fps ? s.fps.toFixed(1) + ' fps' : ''}</div><div class="f hide">${s.cpu_c_max > 0 ? s.cpu_c_max + ' °C' : ''}</div><div class="f hide">${s.mw ? (s.mw / 1000).toFixed(1) + ' W' : ''}</div>`;
			row.onclick = () => { sel = r.name; draw(); detail(r); }; row.onkeydown = e => { if (e.key === 'Enter') row.onclick(); };
			box.append(row);
		});
		if (sel && !list.some(r => r.name === sel)) el.querySelector('[data-detail]').innerHTML = '';
	};
	fs.onchange = draw; fq.oninput = draw;
	draw();
	const r = PERF.find(x => x.name === sel) || PERF.find(x => (!fs.value || x.tag === fs.value));
	if (r) { sel = r.name; draw(); detail(r); }
	/* The figures of recordings with no summary, newest first, one at a time */
	(async () => {
		const mine = PERF;
		for (const x of PERF.filter(x => !x.sum).slice(0, 40)) {
			try { x.sum = summarize(await readSystem(x)); } catch (e) { x.sum = { empty: true }; }
			if (PERF !== mine || view !== 'perf') return;
			draw();
		}
	})();
}

async function detail(r) {
	const det = perfEl.querySelector('[data-detail]');
	const head = `<div class="rg-row"><h2>${nameHTML(recTitle(r))}${r.replay ? ' <span class="rg-pill none">Replay</span>' : ''}</h2><div class="rg-chips"><a class="rg-btn" href="${fileURL(r, '.frames.csv')}" download>frames.csv</a><a class="rg-btn" href="${fileURL(r, '.system.csv')}" download>system.csv</a></div></div>`;
	det.innerHTML = head + '<div class="rg-empty">Reading the recording…</div>';
	let rows;
	try { rows = await readSystem(r); } catch (e) { det.querySelector('.rg-empty').textContent = e.message; return; }
	if (sel !== r.name) return;
	const play = rows.filter(x => x.fps > 0);
	if (!play.length) { det.querySelector('.rg-empty').textContent = 'This recording holds no frames.'; return; }
	const s = Object.assign(summarize(rows), r.sum && !r.sum.empty ? r.sum : {});
	const { target, full, late, fps, secs } = s, cmax = s.cpu_c_max, core = s.core_ms, mw = s.mw, charged = !!s.charging;
	const v = verdict(s);
	/* notes */
	const notes = [], frame = 1000 / target;
	const slow = []; let run = null;
	play.forEach(x => { const bad = x.fps < x.target_fps * .97; if (bad && !run) run = [x.t_ms, x.t_ms]; else if (bad) run[1] = x.t_ms; else if (run) { slow.push(run); run = null; } }); if (run) slow.push(run);
	const at = ms => `${Math.floor(ms / 60000)}:${String(Math.floor(ms / 1000) % 60).padStart(2, '0')}`;
	notes.push([v[0], full > .99 ? `Held ${target.toFixed(2)} fps for ${(full * 100).toFixed(1)}% of the recording.` : `Below full speed for about ${fmtHM((1 - full) * secs)} of ${fmtHM(secs)}${slow.length ? ', from ' + slow.slice(0, 3).map(x => at(x[0])).join(', ') + (slow.length > 3 ? ' and more' : '') : ''}; ${late} missed refreshes.`]);
	if (r.replay) {
		const of = s.replay_of ? PERF.find(x => x.name === s.replay_of) : null, n = s.replay_compared;
		const from = of ? ` of the recording of ${new Date(of.when * 1000).toLocaleDateString(undefined, { month: 'long', day: 'numeric' })} at ${clock(of.when)}` : '';
		notes.push(s.desync_frame >= 0 ? ['bad', `A replay${from}: its picture first differed from the recording's at frame ${s.desync_frame}, so from there it is another game.`]
			: n > 0 ? ['good', `A replay${from}: all ${n} pictures compared were the recording's.`]
			: ['', `A replay${from}.`]);
	}
	if (core > 0) notes.push([core > frame * .8 ? 'warn' : 'good', `The core used ${core.toFixed(1)} ms of each ${frame.toFixed(1)} ms frame on average: ${core > frame * .8 ? 'little room left, so heavy scenes slow it down' : Math.round((1 - core / frame) * 100) + '% to spare'}.`]);
	const top = s.cpu_top_mhz, capped = rows.filter(x => x.cpu_max_mhz > 0 && x.cpu_max_mhz < top).length / 2;
	if (capped) notes.push(['warn', `The CPU reached ${cmax} °C and cooling held its clock down for about ${fmtHM(capped)}.`]);
	else notes.push(['', `CPU at most ${cmax} °C.`]);
	/* 12.8 Wh: the ARC-S's 3,472 mAh as measured full, at 3.7 V */
	const bat = s.bat_end;
	if (mw > 0 && !charged) notes.push(['', `Battery: ${(mw / 1000).toFixed(1)} W on average, about ${fmtHM(12.8 / (mw / 1000) * 3600 * bat / 100)} of play left at this rate from ${bat}%.`]);
	else if (mw > 0) notes.push(['', `On the charger for part of the recording; off it, the game drew ${(mw / 1000).toFixed(1)} W.`]);
	else if (charged) notes.push(['', 'On the charger throughout, so the game\'s own draw is unknown.']);
	det.innerHTML = head + `
		<div class="rg-stats">${[[fps.toFixed(1), 'fps average'], [(full * 100).toFixed(1) + '%', 'time at full speed'], [late, 'missed refreshes'], [cmax + ' °C', 'CPU hottest']].map(([a, b]) => `<div class="rg-stat"><div class="v">${a}</div><div class="k">${b}</div></div>`).join('')}</div>
		<div class="rg-charts">
			<div class="rg-panel wide"><h3>Frames per second</h3><svg class="rg-chart" data-c="fps"></svg></div>
			<div class="rg-panel"><h3>Frame time, average and worst (ms)</h3><svg class="rg-chart" data-c="ft"></svg></div>
			<div class="rg-panel"><h3>Time in the core per frame (ms)</h3><svg class="rg-chart" data-c="core"></svg></div>
			<div class="rg-panel"><h3>CPU use (%) and temperature (°C)</h3><svg class="rg-chart" data-c="cpu"></svg></div>
			<div class="rg-panel"><h3>Battery draw (W)</h3><svg class="rg-chart" data-c="w"></svg></div>
		</div>
		<div class="rg-row"><h2>Notes</h2></div><ul class="rg-notes">${notes.map(([c, t]) => `<li class="${c}">${esc(t)}</li>`).join('')}</ul>`;
	const R = rows.map(x => ({ t: x.t_ms / 1000, fps: x.fps, frame: x.frame_ms, worst: x.frame_max_ms, core: x.core_ms, cpu: x.cpu_pct, temp: x.cpu_c, w: x.charging > 0 ? -1 : x.bat_mw / 1000 }));
	const c = k => det.querySelector(`[data-c="${k}"]`);
	line(c('fps'), R, [['fps', '#3dd6ff']], target * 1.1, target, secs);
	line(c('ft'), R, [['worst', '#ff6b5e'], ['frame', '#3dd6ff']], frame * 2.4, frame, secs);
	line(c('core'), R, [['core', '#7ce07c']], frame * 1.2, frame, secs);
	line(c('cpu'), R, [['cpu', '#5aa8ff'], ['temp', '#ffd24a']], 100, null, secs);
	line(c('w'), R, [['w', '#ff9f4a']], Math.max(4, ...R.map(x => x.w)), null, secs);
}

/* An axis' top and step: round numbers, about four of them */
function niceAxis(hi) {
	const raw = hi / 4, mag = Math.pow(10, Math.floor(Math.log10(raw))), step = [1, 2, 2.5, 5, 10].map(k => k * mag).find(k => k >= raw);
	return [Math.ceil(hi / step) * step, step];
}

/* A line chart from zero, drawn at the panel's own width so its labels stay
 * at their size in a half-width panel */
function line(svg, P2, keys, want, ref, secs) {
	const W = Math.round(svg.getBoundingClientRect().width) || 640, H = 170, L = 34, B = 22;
	const [hi, step] = niceAxis(Math.max(want, ref || 0));
	svg.setAttribute('viewBox', `0 0 ${W} ${H}`);
	secs = Math.max(1, secs);
	const X = t => L + (t / secs) * (W - L - 10), Y = v => H - B - (Math.min(hi, Math.max(0, v)) / hi) * (H - B - 8);
	for (let v = 0; v <= hi + 1e-9; v += step) { const y = Y(v); svg.append(svgEl('line', { x1: L, x2: W - 10, y1: y, y2: y, stroke: 'var(--line)' })); const t = svgEl('text', { x: L - 6, y: y + 4, 'text-anchor': 'end' }); t.textContent = +v.toFixed(1); svg.append(t); }
	const per = W < 500 ? 4 : 8, tstep = [30, 60, 120, 300, 600, 1200, 1800, 3600].find(k => secs / k <= per) || 7200;
	for (let m = 0; m <= secs; m += tstep) { const t = svgEl('text', { x: X(m), y: H - 5, 'text-anchor': m ? 'middle' : 'start' }); t.textContent = `${Math.floor(m / 60)}:${String(m % 60).padStart(2, '0')}`; svg.append(t); }
	if (ref) svg.append(svgEl('line', { x1: L, x2: W - 10, y1: Y(ref), y2: Y(ref), stroke: 'var(--text)', 'stroke-dasharray': '4 4', opacity: .5 }));
	/* An unknown reading (below zero) breaks the line rather than bridging it */
	keys.forEach(([k, col]) => { const st = Math.max(1, Math.floor(P2.length / W)); let d = '', gap = true; for (let i = 0; i < P2.length; i += st) { const v = P2[i][k]; if (!(v >= 0)) { gap = true; continue; } d += (gap ? 'M' : 'L') + X(P2[i].t).toFixed(1) + ' ' + Y(v).toFixed(1); gap = false; } if (d) svg.append(svgEl('path', { d, fill: 'none', stroke: col, 'stroke-width': 1.6, 'stroke-linejoin': 'round' })); });
	const hit = svgEl('rect', { x: L, y: 0, width: W - L, height: H - B, fill: 'transparent' });
	hit.addEventListener('mousemove', e => { const b = svg.getBoundingClientRect(), t = ((e.clientX - b.left) / b.width * W - L) / (W - L - 10) * secs; let p = P2[0]; for (const x of P2) if (x.t <= t) p = x; else break; showTip(e, `${Math.floor(p.t / 60)}:${String(Math.floor(p.t % 60)).padStart(2, '0')} · ` + keys.map(([k]) => `${k} <b>${p[k] >= 0 ? p[k].toFixed(1) : '–'}</b>`).join(' · ')); });
	hit.addEventListener('mouseleave', hideTip); svg.append(hit);
}

/* ---------- the tabs ---------- */

async function show(v) {
	view = v;
	app.classList.toggle('rg-on', v !== 'files');
	playEl.hidden = v !== 'play';
	perfEl.hidden = v !== 'perf';
	nav.querySelectorAll('button').forEach(b => { if (b.dataset.v === v) b.setAttribute('aria-current', 'page'); else b.removeAttribute('aria-current'); });
	try { localStorage.setItem('rg-view', v); } catch (e) { /* a private window */ }
	const target = v === 'play' ? playEl : v === 'perf' ? perfEl : null;
	if (!target) return;
	target.innerHTML = '<div class="rg-empty" style="margin-top:22px">Loading…</div>';
	try {
		if (!P) await loadPlay();
		if (!PERF) await loadPerf();
		if (view === 'play' && v === 'play') renderPlay();
		if (view === 'perf' && v === 'perf') renderPerf();
	} catch (e) {
		target.innerHTML = `<div class="rg-empty" style="margin-top:22px">${esc(e.message || 'The device did not answer.')}</div>`;
	}
}

let nav;
function init() {
	app = $('#app');
	const header = app && app.querySelector('header');
	if (!header) return;
	nav = document.createElement('nav');
	nav.className = 'rg-tabs';
	nav.setAttribute('aria-label', 'Pages');
	[['files', 'Files'], ['play', 'Play Activity'], ['perf', 'Performance']].forEach(([v, l]) => {
		const b = document.createElement('button'); b.type = 'button'; b.dataset.v = v; b.textContent = l;
		b.onclick = () => { P = v === 'files' ? P : null; PERF = v === 'files' ? PERF : null; show(v); };
		nav.append(b);
	});
	header.after(nav);
	playEl = document.createElement('section'); playEl.className = 'rg-view'; playEl.hidden = true;
	perfEl = document.createElement('section'); perfEl.className = 'rg-view'; perfEl.hidden = true;
	app.append(playEl, perfEl);
	tip = document.createElement('div'); tip.className = 'rg-tip'; tip.hidden = true; document.body.append(tip);
	let v = 'files';
	try { v = localStorage.getItem('rg-view') || 'files'; } catch (e) { /* a private window */ }
	/* The data needs the session: shown each time the PIN opens the app,
	 * the first time and after a session ends */
	view = v;
	if (!app.hidden) show(view);
	new MutationObserver(() => { if (!app.hidden) { P = PERF = null; show(view); } }).observe(app, { attributes: true, attributeFilter: ['hidden'] });
}

if (document.readyState === 'loading') document.addEventListener('DOMContentLoaded', init); else init();
})();
