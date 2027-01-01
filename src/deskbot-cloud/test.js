// node test.js : a pretend robot and pretend phones against the real server
const { spawn } = require('child_process'), crypto = require('crypto'), assert = require('assert');
const P = 8799, B = 'http://127.0.0.1:' + P, sec = crypto.randomBytes(32).toString('hex'), sleep = ms => new Promise(r => setTimeout(r, ms));
const s = spawn('node', [__dirname + '/server.js'], { env: { ...process.env, KEY: 'k'.repeat(40), PORT: P, LOCAL: '1' }, stdio: 'inherit' });
let code = '123456', secret = sec, run = true, paired = 0, seen = [];
async function robot() { while (run) { try {
  const h = { Authorization: 'Bearer ' + secret, 'X-Code': code }, r = await fetch(B + '/r/poll', { method: 'POST', headers: h });
  if (r.headers.get('x-paired')) paired++;
  if (r.status === 200) { const b = Buffer.from(await r.arrayBuffer()); seen.push([r.headers.get('x-method'), r.headers.get('x-path'), b.length, r.headers.get('content-type')]);
    await fetch(B + '/r/reply', { method: 'POST', headers: { ...h, 'X-Id': r.headers.get('x-id'), 'X-Status': '200', 'Content-Type': 'application/json' }, body: JSON.stringify({ echo: b.length }) }); }
} catch (e) { await sleep(50); } } }
const pair = (c, ip = '1.1.1.1') => fetch(B + '/pair', { method: 'POST', headers: { 'x-real-ip': ip }, body: JSON.stringify({ code: c }) });
(async () => {
  await sleep(500); robot(); await sleep(300);
  assert((await (await fetch(B + '/')).text()).includes('Connect to your robot'));
  assert.equal((await fetch(B + '/api/state')).status, 401); assert.equal((await fetch(B + '/r/poll', { method: 'POST' })).status, 401);
  assert.equal((await pair('000000')).status, 400);
  const ok = await pair('123456'); assert.equal(ok.status, 200); const cookie = ok.headers.get('set-cookie').split(';')[0], h = { cookie };
  await sleep(200); assert.equal(paired, 1); assert.equal((await pair('123456')).status, 400);                  // once only
  assert((await (await fetch(B + '/', { headers: h })).text()).includes('id="deck"'));
  assert.equal((await (await fetch(B + '/api/state', { headers: h })).json()).echo, 0);
  assert.equal((await (await fetch(B + '/api/image', { method: 'POST', headers: h, body: Buffer.alloc(540200, 7) })).json()).echo, 540200);
  assert.equal((await (await fetch(B + '/api/album', { method: 'POST', headers: h, body: Buffer.alloc(200000, 7) })).json()).echo, 200000); assert.equal((await fetch(B + '/api/album', { method: 'POST', body: 'x' })).status, 401);
  const many = await Promise.all([...Array(15)].map((_, i) => fetch(B + '/api/show', { method: 'POST', headers: h, body: new URLSearchParams({ n: 'x' + i }) }))); assert(many.every(r => r.status === 200));
  assert.equal((await fetch(B + '/api/pair', { method: 'POST', headers: h })).status, 404); assert.equal((await fetch(B + '/api/../r/x', { headers: h })).status, 404);
  assert.equal((await fetch(B + '/api/show', { method: 'POST', headers: { ...h, origin: 'https://evil.example' } })).status, 403);
  assert.equal((await fetch(B + '/api/state', { headers: { cookie: cookie.slice(0, -1) + (cookie.endsWith('0') ? '1' : '0') } })).status, 401);
  assert.equal((await fetch(B + '/api/image', { method: 'POST', headers: h, body: Buffer.alloc(2e6) }).catch(() => ({ status: 400 }))).status, 400);
  for (let i = 0; i < 5; i++) await pair('00000' + i, '2.2.2.2'); assert.equal((await pair('999999', '2.2.2.2')).status, 429); assert.notEqual((await pair('999999', '3.3.3.3')).status, 429);
  run = false; secret = crypto.randomBytes(32).toString('hex'); await sleep(200);
  console.log('all good,', seen.length, 'jobs passed on'); s.kill(); process.exit(0);
})().catch(e => { console.error('FAIL', e); s.kill(); process.exit(1); });
