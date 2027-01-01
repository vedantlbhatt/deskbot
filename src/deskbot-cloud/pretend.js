// node pretend.js : the real website on http://localhost:8798 with a pretend robot behind it, for trying out the page. Code: 123456. The second photo fails once.
const { spawn } = require('child_process'), fs = require('fs'), P = 8798, B = 'http://127.0.0.1:' + P, sec = 'a'.repeat(64), R = __dirname + '/../robot-source-code/deskbot/';
spawn('node', [__dirname + '/server.js'], { env: { ...process.env, KEY: 'k'.repeat(40), PORT: P, LOCAL: '1' }, stdio: 'inherit' });
const list = (f, re) => [...fs.readFileSync(R + 'src/vocat/face/' + f, 'utf8').matchAll(re)].map(m => m[1]), acts = list('Acts.cpp', /^ *ACT\((\w+)/gm), faces = list('Expressions.cpp', /^ *\{ "([A-Za-z]+)"/gm);
const tag = /TAG "(\w+)"/.exec(fs.readFileSync(R + 'gallery.h', 'utf8'))[1], S = { w: 600, h: 450, mode: 0, mood: 'happy', pan: 0, nod: 0, idle: 0, album: 33 }; let sent = 0;
function act(p, q, b) {
  if (p === '/api/shows') return [200, { acts, faces, cols: 10, tag, pics: acts.length + faces.length }];
  if (p === '/api/move') { S.pan = +q.pan; S.nod = +q.nod; } if (p === '/api/mood') { S.mood = q.m; S.mode = 0; } if (p === '/api/mode') S.mode = 4; if (p === '/api/text') S.mode = 2; if (p === '/api/config') S.idle = +q.idle;
  if (p === '/api/image') { if (b.length < 540000) return [400, { error: 'wrong size' }]; S.mode = 1; }
  if (p === '/api/album') { const n = +(/name="n"\r\n\r\n(\d+)/.exec(b.toString('latin1')) || [])[1]; if (++sent === 2) return [503, { error: 'busy' }]; if (!(n <= S.album + 1)) return [400, { error: 'order' }]; S.album = Math.max(S.album, n); }
  return [200, S];
}
(async () => { for (; ;) try {
  const h = { Authorization: 'Bearer ' + sec, 'X-Code': '123456' }, r = await fetch(B + '/r/poll', { method: 'POST', headers: h }); if (r.status !== 200) continue;
  if (process.env.SLOW) await new Promise(r => setTimeout(r, +process.env.SLOW));
  const p = r.headers.get('x-path'), b = Buffer.from(await r.arrayBuffer()), q = (r.headers.get('content-type') || '').includes('urlencoded') ? Object.fromEntries(new URLSearchParams(b.toString())) : {}, [st, out] = act(p, q, b);
  if (p !== '/api/state') console.log(p, JSON.stringify(q), b.length, st);
  await fetch(B + '/r/reply', { method: 'POST', headers: { ...h, 'X-Id': r.headers.get('x-id'), 'X-Status': String(st), 'Content-Type': 'application/json' }, body: JSON.stringify(out) });
} catch (e) { await new Promise(r => setTimeout(r, 300)); } })();
