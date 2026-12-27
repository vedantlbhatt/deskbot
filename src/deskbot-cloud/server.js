// Deskbot in the cloud: passes a phone's taps on to the robot, wherever both are.
// The robot keeps asking "anything for me?" (POST /r/poll, answered after up to 25 s); the phone sees the robot's own page. No database:
// a robot is known by the fingerprint of its secret, a phone by a cookie signed with KEY. A phone gets its cookie by typing the
// 6-digit code that the robot shows on its screen. When the robot changes its secret, every old cookie stops working.
'use strict';
const http = require('http'), fs = require('fs'), path = require('path'), crypto = require('crypto');
const KEY = process.env.KEY, PORT = process.env.PORT || 8080, LOCAL = process.env.LOCAL === '1';
if (!KEY || KEY.length < 32) { console.error('KEY is missing'); process.exit(1); }
const read = f => fs.readFileSync(path.join(__dirname, f));
const PAGE = read('page.html'), GALLERY = read('gallery.webp'), ICON = read('icon.png');
const HOLD = 25000, MAX_BODY = 1200000, CODE_MS = 5 * 60000;
const PATHS = /^\/api\/(state|shows|image|mode|mood|show|text|move|gesture|arms|glow|drive|config|countdown)$/;   // not: pair, partner, tap
const robots = new Map();              // id -> {id, seen, wait, queue, busy, code, codeAt, paired}
let nextId = 1;

const sha = s => crypto.createHash('sha256').update(s).digest('hex');
const sign = id => crypto.createHmac('sha256', KEY).update('phone ' + id).digest('hex');
const same = (a, b) => a.length === b.length && crypto.timingSafeEqual(Buffer.from(a), Buffer.from(b));
const online = r => !!r && (!!r.wait || !!r.busy || Date.now() - r.seen < 20000);
function send(res, code, type, body, extra) {
  if (res.writableEnded || res.destroyed) return;
  body = Buffer.isBuffer(body) ? body : Buffer.from(body || '');
  res.writeHead(code, { 'Content-Type': type, 'Content-Length': body.length, 'Cache-Control': 'no-store', 'X-Frame-Options': 'DENY', 'X-Content-Type-Options': 'nosniff', 'Referrer-Policy': 'no-referrer', 'X-Robots-Tag': 'noindex', ...extra });
  res.end(body);
}
const json = (res, code, o) => send(res, code, 'application/json', JSON.stringify(o));
function body(req, max) {
  return new Promise((ok, no) => {
    const a = []; let n = 0;
    req.on('data', d => { n += d.length; if (n > max) { no(new Error('too big')); req.destroy(); } else a.push(d); });
    req.on('end', () => ok(Buffer.concat(a))); req.on('error', no); req.on('aborted', () => no(new Error('aborted')));
  });
}

// ---- wrong codes: at most 5 per address and 60 altogether in 10 minutes
const misses = new Map(); let missAll = 0;
setInterval(() => { misses.clear(); missAll = 0; }, 10 * 60000).unref();
const addr = req => String(req.headers['x-real-ip'] || req.socket.remoteAddress || '');

// ---- the robot's side
function hand(r) {                     // gives the next job to a waiting robot
  if (!r.wait) return;
  if (r.paired) { r.paired = false; const w = r.wait; r.wait = null; clearTimeout(w.t); r.seen = Date.now(); send(w.res, 204, 'text/plain', '', { 'X-Paired': '1' }); return; }
  if (r.busy) return;
  const j = r.queue.shift(); if (!j) return;
  const w = r.wait; r.wait = null; clearTimeout(w.t); r.busy = j; r.seen = Date.now();
  send(w.res, 200, j.type || 'text/plain', j.body, { 'X-Id': String(j.id), 'X-Method': j.method, 'X-Path': j.path });
}
function robotOf(req) {
  const m = /^Bearer ([0-9a-f]{64})$/.exec(req.headers.authorization || ''); if (!m) return null;
  const id = sha('robot ' + m[1]); let r = robots.get(id);
  if (!r) {
    if (robots.size >= 200) { for (const [k, v] of robots) if (!online(v)) robots.delete(k); if (robots.size >= 200) return null; }
    r = { id, seen: 0, wait: null, queue: [], busy: null, code: '', codeAt: 0, paired: false }; robots.set(id, r);
  }
  return r;
}
async function poll(req, res) {
  const r = robotOf(req); if (!r) return json(res, 401, { error: 'no' });
  await body(req, 1000);
  const code = String(req.headers['x-code'] || '');
  if (/^\d{6}$/.test(code)) {
    if (code !== r.code && ![...robots.values()].some(o => o !== r && o.code === code)) { r.code = code; r.codeAt = Date.now(); }
  } else r.code = '';
  if (r.wait) { clearTimeout(r.wait.t); send(r.wait.res, 204, 'text/plain', ''); }
  if (r.busy) { const j = r.busy; r.busy = null; j.done(504, { error: 'The robot did not answer' }); }   // it asks again without having answered
  r.seen = Date.now();
  const w = { res, t: setTimeout(() => { if (r.wait === w) { r.wait = null; r.seen = Date.now(); send(res, 204, 'text/plain', ''); } }, HOLD) };
  r.wait = w; res.on('close', () => { if (r.wait === w) { clearTimeout(w.t); r.wait = null; } });
  hand(r);
}
async function reply(req, res) {
  const r = robotOf(req); if (!r) return json(res, 401, { error: 'no' });
  const b = await body(req, 100000), j = r.busy; r.seen = Date.now();
  if (j && String(j.id) === req.headers['x-id']) { r.busy = null; j.done(+req.headers['x-status'] || 502, b, req.headers['content-type']); }
  send(res, 204, 'text/plain', '');
}

// ---- the phone's side
function phoneOf(req) {
  const m = /(?:^|;\s*)phone=([0-9a-f]{64})\.([0-9a-f]{64})(?:;|$)/.exec(req.headers.cookie || '');
  return m && same(m[2], sign(m[1])) ? m[1] : null;
}
const PAIR = `<!doctype html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Deskbot</title><link rel="apple-touch-icon" href="/icon.png"><meta name="apple-mobile-web-app-title" content="Deskbot">
<style>:root{color-scheme:dark}*{box-sizing:border-box}body{margin:0 auto;font:17px system-ui,sans-serif;background:#14110f;color:#f3ede4;padding:24px 16px;max-width:420px}img{width:120px;border-radius:26px;display:block;margin:24px auto}h1{font-size:24px;text-align:center}ol{line-height:1.6;padding-left:22px}
input{width:100%;font:600 34px ui-monospace,monospace;letter-spacing:.25em;text-align:center;border:2px solid #3a312a;border-radius:14px;background:#211c18;color:inherit;padding:14px}button{width:100%;margin-top:12px;font:600 18px system-ui;border:0;border-radius:14px;padding:16px;background:#e07a3f;color:#14110f}#m{min-height:24px;text-align:center;margin-top:12px;color:#ffb48a}</style></head><body>
<img src="/icon.png" alt=""><h1>Connect to your robot</h1><ol><li>Swipe on the robot's screen.</li><li>Tap <b>Phone</b> at the top.</li><li>Type the code it shows here.</li></ol>
<form><input id="c" inputmode="numeric" autocomplete="one-time-code" maxlength="6" placeholder="000000" aria-label="Code"><button>Connect</button></form><div id="m" role="status"></div>
<script>const m=document.querySelector('#m');document.querySelector('form').onsubmit=async e=>{e.preventDefault();m.textContent='Connecting…';try{const r=await fetch('/pair',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({code:document.querySelector('#c').value.trim()})});const j=await r.json();if(r.ok)location.reload();else m.textContent=j.error;}catch(x){m.textContent='No internet?';}};</script></body></html>`;
async function pair(req, res) {
  const a = addr(req); if ((misses.get(a) || 0) >= 5 || missAll >= 60) return json(res, 429, { error: 'Too many wrong codes. Try again in 10 minutes.' });
  let code = ''; try { code = String(JSON.parse(await body(req, 1000)).code || ''); } catch (e) {}
  const r = /^\d{6}$/.test(code) && [...robots.values()].find(o => o.code && same(o.code, code) && Date.now() - o.codeAt < CODE_MS);
  if (!r || r.usedCode === code) { misses.set(a, (misses.get(a) || 0) + 1); missAll++; return json(res, 400, { error: 'That code is not right. Check the robot\'s screen.' }); }
  r.usedCode = code; r.paired = true; hand(r);          // each code works once
  send(res, 200, 'application/json', '{"ok":true}', { 'Set-Cookie': `phone=${r.id}.${sign(r.id)}; Path=/; Max-Age=34560000; HttpOnly; SameSite=Lax${LOCAL ? '' : '; Secure'}` });
}
async function forward(req, res, url) {
  const id = phoneOf(req); if (!id) return json(res, 401, { error: 'Reload this page and connect again' });
  if (!PATHS.test(url.pathname) || (req.method !== 'GET' && req.method !== 'POST')) return json(res, 404, { error: 'Not available from here' });
  if (req.method === 'POST' && req.headers.origin && new URL(req.headers.origin).host !== req.headers.host) return json(res, 403, { error: 'no' });
  const b = req.method === 'POST' ? await body(req, MAX_BODY) : Buffer.alloc(0), r = robots.get(id);
  if (!online(r)) return json(res, 503, { error: 'The robot is offline. Is it plugged in and on WiFi?' });
  if (r.queue.length >= 20) return json(res, 503, { error: 'Too fast, try again' });
  const j = { id: nextId++, method: req.method, path: url.pathname, type: String(req.headers['content-type'] || '').replace(/[^\x20-\x7e]/g, '').slice(0, 200), body: b };
  const t = setTimeout(() => { r.queue = r.queue.filter(q => q !== j); if (r.busy === j) r.busy = null; j.done(504, { error: 'The robot did not answer' }); }, b.length > 20000 ? 90000 : 20000);
  j.done = (code, out, type) => { clearTimeout(t); if (Buffer.isBuffer(out)) send(res, code, type || 'application/json', out); else json(res, code, out); setImmediate(hand, r); };
  r.queue.push(j); hand(r);
}

const server = http.createServer((req, res) => {
  const url = new URL(req.url, 'http://x'), k = req.method + ' ' + url.pathname;
  const go = async () => {
    if (k === 'POST /r/poll') return poll(req, res);
    if (k === 'POST /r/reply') return reply(req, res);
    if (k === 'GET /') return send(res, 200, 'text/html; charset=utf-8', phoneOf(req) ? PAGE : PAIR);
    if (k === 'POST /pair') return pair(req, res);
    if (k === 'GET /healthz') return send(res, 200, 'text/plain', 'ok');
    if (k === 'GET /icon.png') return send(res, 200, 'image/png', ICON, { 'Cache-Control': 'public, max-age=86400' });
    if (k === 'GET /gallery.webp') return send(res, 200, 'image/webp', GALLERY, { 'Cache-Control': 'public, max-age=31536000, immutable' });
    if (url.pathname.startsWith('/api/')) return forward(req, res, url);
    return send(res, 404, 'text/plain', 'Not found');
  };
  go().catch(() => { if (!res.headersSent) json(res, 400, { error: 'Bad request' }); });
});
server.keepAliveTimeout = 65000; server.headersTimeout = 70000; server.requestTimeout = 120000;
server.listen(PORT, () => console.log('deskbot cloud on ' + PORT));
process.on('SIGTERM', () => process.exit(0));
