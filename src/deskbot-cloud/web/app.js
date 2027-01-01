import Swiper from 'swiper';
import { EffectCoverflow, FreeMode, Keyboard } from 'swiper/modules';
import { getStroke } from 'perfect-freehand';
const $ = s => document.querySelector(s), all = s => [...document.querySelectorAll(s)], sleep = ms => new Promise(r => setTimeout(r, ms));
const head = $('#head'), eyes = $('#eyes'), ink = $('#ink'), say = $('#say'), note = $('#note');
const W = 600, H = 450, MAX = 60, TURN = 40, UP = 6, DOWN = 12;     // the head sticks when it is tipped up much further than this
const STAYS = { Happy: 'happy', Normal: 'neutral', Sleepy: 'sleepy', Surprised: 'surprised', Love: 'love', Wink: 'wink', Sad: 'sad' };   // these faces stay on; the others play once
let S = {}, tab = 'faces', names = [], cols = 10, tag = '', busy = false, flash = 0, online = false;

// ---- talking to the robot
async function ask(path, form) {
  try {
    const r = await fetch(path, form ? { method: 'POST', body: form instanceof FormData ? form : new URLSearchParams(form) } : undefined), j = await r.json().catch(() => ({}));
    if (r.ok) { online = true; if (j.w) S = j; } else if (r.status === 503) online = false;
    if (r.status === 401) location.reload();
    draw(); return { ok: r.ok, status: r.status, j, why: r.ok ? '' : j.error || 'That did not work' };
  } catch (e) { online = false; draw('No internet on this phone?'); return { ok: false, status: 599, j: {}, why: 'No internet on this phone?' }; }
}
async function tell(path, form, done) { const r = await ask(path, form); tip(r.ok ? done : r.why); return r.ok; }
function tip(t) { if (!t) return; $('#status').textContent = t; flash = Date.now() + 3500; }
const over = t => { note.textContent = t || ''; note.hidden = !t; };
async function keepTrying(path, make, what) {                        // big things: wait out a short drop of the robot's WiFi
  for (const end = Date.now() + 90000; ;) {
    const r = await ask(path, make()); if (r.ok || r.status < 500 || Date.now() > end) return r;
    over(what + '\nThe robot is offline. Trying again, keep this open.'); await sleep(4000);
  }
}

// ---- what the page shows
function face(el, name) {
  const i = names.indexOf(name); if (i < 0) return;
  const rows = Math.ceil(names.length / cols); el.style.background = `#050507 url(/gallery.webp?v=${tag}) ${i % cols / (cols - 1) * 100}% ${Math.floor(i / cols) / (rows - 1) * 100}% / ${cols * 100}% ${rows * 100}%`;
}
const moodFace = () => Object.keys(STAYS).find(k => STAYS[k] === S.mood) || 'Happy';
function draw(t) {
  if (Date.now() > flash) $('#status').textContent = t || (!online ? 'Offline. Is it plugged in?' : S.mode === 4 ? 'Showing your photos' : S.mode === 2 ? 'Showing your words' : S.mode === 1 ? 'Showing your picture' : S.mode === 3 ? 'Counting down' : 'Drag my head');
  if (!played) face(eyes, online ? moodFace() : 'Asleep');
  $('#idle').setAttribute('aria-pressed', !!S.idle);
  const n = S.album || 0; $('#count').textContent = n ? `${n} photo${n === 1 ? '' : 's'} on the robot` : 'No photos yet'; $('#ashow').disabled = !n; $('#ashow').textContent = S.mode === 4 ? 'Next photo' : 'Show album';
  if (!holding && !busy && !sending && Date.now() - steered > 4000) aim(S.pan || 0, (S.nod || 0) * tilt());   // an old answer must not pull the head back
}
let played = 0;
function show(name) {
  face(eyes, name); eyes.classList.remove('pop'); void eyes.offsetWidth; eyes.classList.add('pop'); all('.card').forEach(c => c.classList.toggle('on', c.dataset.n === name));
  clearTimeout(played); played = setTimeout(() => { played = 0; draw(); }, 6000);
  STAYS[name] ? tell('/api/mood', { m: STAYS[name] }, name + ', until you change it') : tell('/api/show', { n: name }, name.replace(/([a-z])([A-Z])/g, '$1 $2'));
}
function open(t) {
  tab = t; all('[data-p]').forEach(e => e.hidden = e.dataset.p !== t); all('[data-t]').forEach(b => { b.classList.toggle('on', b.dataset.t === t); b.setAttribute('aria-pressed', b.dataset.t === t); });
  head.classList.toggle('editing', t === 'write' || t === 'draw'); say.hidden = t !== 'write'; ink.hidden = t !== 'draw'; eyes.hidden = !say.hidden || !ink.hidden;
  if (!frame) frame = requestAnimationFrame(glide); if (!busy) over(''); if (t === 'write') say.focus({ preventScroll: true });
}
all('[data-t]').forEach(b => b.onclick = () => open(b.dataset.t));

// ---- drag anywhere around the robot: its head follows the finger, and the real one follows that
let holding = null, px = 0, py = 0, sx = 0, sy = 0, frame = 0, steered = 0, sending = false, next = null, told = [0, 0];
const shine = $('.shine'), neck = $('#neck'), stage = $('.stage'), lim = (v, a, b) => Math.max(a, Math.min(b, v)), editing = () => head.classList.contains('editing');
function aim(p, n) { px = p; py = n; if (!frame) frame = requestAnimationFrame(glide); }
function glide() {                                                   // once per picture, and only the four things that move
  const k = holding ? .5 : .2, x = editing() ? 0 : px, y = editing() ? 0 : py; sx += (x - sx) * k; sy += (y - sy) * k; const near = Math.abs(x - sx) + Math.abs(y - sy) < .05; if (near) { sx = x; sy = y; }
  head.style.transform = `rotateY(${sx.toFixed(2)}deg) rotateX(${(sy * 1.6).toFixed(2)}deg)`; neck.style.transform = `translateZ(-14px) rotateY(${sx.toFixed(2)}deg)`;
  eyes.style.transform = `translate(${(sx * .35).toFixed(2)}px,${(sy * -.7).toFixed(2)}px)`; shine.style.transform = `translate(${(sx * -1.6).toFixed(2)}%)`;
  frame = near ? 0 : requestAnimationFrame(glide);
}
const tilt = () => S && S.nodInv ? 1 : -1;                            // this robot's nod motor is mounted the other way round: plus tips it down, unless its own Reverse nod setting is on
async function follow(last) {                                        // the newest position only, a few times a second: many tiny steps make the motors stutter
  steered = Date.now(); if (!last && Math.abs(px - told[0]) < 3 && Math.abs(py - told[1]) < 2) return; next = [px, py]; if (sending) return; sending = true;
  while (next) { const [p, n] = told = next; next = null; await ask('/api/move', { pan: p.toFixed(1), nod: (n * tilt()).toFixed(1) }); await sleep(120); }
  sending = false; steered = Date.now();
}
stage.onpointerdown = e => { if (editing() || holding || !e.isPrimary || e.target.closest('button')) return; holding = { id: e.pointerId, x: e.clientX, y: e.clientY, p: px, n: py, up: 0 }; try { stage.setPointerCapture(e.pointerId); } catch (x) {} };
stage.onpointermove = e => {
  const h = holding; if (!h || e.pointerId !== h.id) return; const dy = e.clientY - h.y; if (!h.up && Math.abs(dy) > 18) h.up = Math.sign(dy) * 18;   // a sideways drag does not nod by accident
  aim(lim(h.p + (e.clientX - h.x) * 80 / stage.clientWidth, -TURN, TURN), h.up ? lim(h.n - (dy - h.up) / 7, -DOWN, UP) : h.n); follow();
};
stage.onpointerup = stage.onpointercancel = stage.onlostpointercapture = e => { if (!holding || e.pointerId !== holding.id) return; holding = null; follow(true); };
const center = () => { if (editing()) return; holding = null; aim(0, 0); follow(true); tip('Facing forward'); };
head.ondblclick = $('#center').onclick = center;
head.onkeydown = e => { const d = { ArrowLeft: [-5, 0], ArrowRight: [5, 0], ArrowUp: [0, 2], ArrowDown: [0, -2] }[e.key]; if (!d || e.target !== head || editing()) return; e.preventDefault(); aim(lim(px + d[0], -TURN, TURN), lim(py + d[1], -DOWN, UP)); follow(true); };

// ---- faces
async function deck() {
  const r = await ask('/api/shows'); if (!r.ok) return false;
  names = r.j.acts.concat(r.j.faces); cols = r.j.cols; tag = r.j.tag; const first = Object.keys(STAYS).filter(n => r.j.faces.includes(n)), order = first.concat(r.j.faces.filter(n => !first.includes(n)), r.j.acts.slice(13), r.j.acts.slice(0, 13));
  $('#deck .swiper-wrapper').replaceChildren(...order.map(n => { const s = document.createElement('div'), b = document.createElement('button'), i = document.createElement('i'), t = document.createElement('em'); s.className = 'swiper-slide'; b.className = 'card'; b.dataset.n = n; face(i, n); t.textContent = n.replace(/([a-z])([A-Z])/g, '$1 $2'); b.append(i, t); b.onclick = () => show(n); s.append(b); return s; }));
  const sw = new Swiper('#deck', { modules: [EffectCoverflow, FreeMode, Keyboard], effect: 'coverflow', slidesPerView: 'auto', centeredSlides: true, initialSlide: 3, freeMode: { enabled: true, sticky: true }, keyboard: { enabled: true }, observer: true, observeParents: true, coverflowEffect: { rotate: 24, depth: 70, stretch: 0, modifier: 1, slideShadows: false } });
  $('#lucky').onclick = () => { const k = Math.floor(Math.random() * order.length); sw.slideTo(k, 500); show(order[k]); };
  draw(); return true;
}
$('#idle').onclick = () => tell('/api/config', { idle: S.idle ? 0 : 1 }, S.idle ? 'Keeping still' : 'Looking around');

// ---- write
$('#wclear').onclick = () => { say.value = ''; say.focus(); };
say.onkeydown = e => { if (e.key === 'Enter' && !e.shiftKey && !e.isComposing) { e.preventDefault(); $('#wsend').click(); } };      // the phone's keyboard covers Send
$('#wsend').onclick = async () => { const t = say.value.trim(); if (!t) return tip('Write something first'); say.blur(); await tell('/api/text', { t }, 'Sent. Look at the robot!'); };

// ---- draw, with pressure-like ink
const cx = ink.getContext('2d', { willReadFrequently: true }); let strokes = [], color = '#45d6ff';
function paint() {
  cx.fillStyle = '#000'; cx.fillRect(0, 0, W, H);
  for (const s of strokes) { const o = getStroke(s.p, { size: 22, thinning: .55, smoothing: .6, streamline: .45 }); if (!o.length) continue; cx.fillStyle = s.c; cx.beginPath(); o.forEach(([x, y], i) => i ? cx.lineTo(x, y) : cx.moveTo(x, y)); cx.closePath(); cx.fill(); }
}
const at = e => { const r = ink.getBoundingClientRect(); return [(e.clientX - r.left) * W / r.width, (e.clientY - r.top) * H / r.height]; };
let pen = null; ink.onpointerdown = e => { if (busy) return; ink.setPointerCapture(e.pointerId); pen = { c: color, p: [at(e)] }; strokes.push(pen); paint(); };
ink.onpointermove = e => { if (pen) { pen.p.push(at(e)); paint(); } }; ink.onpointerup = ink.onpointercancel = () => { pen = null; };
[['#45d6ff', 'Blue'], ['#ff6fa8', 'Pink'], ['#ffc94d', 'Yellow'], ['#5df2a0', 'Green'], ['#ffffff', 'White']].forEach(([c, n], i) => { const b = document.createElement('button'); b.style.setProperty('--c', c); b.setAttribute('aria-label', n); b.classList.toggle('on', !i); b.onclick = () => { color = c; all('#inks button').forEach(x => x.classList.toggle('on', x === b)); }; $('#inks').append(b); });
$('#dclear').onclick = () => { strokes = []; paint(); }; paint();
function lock(on) { busy = on; all('#dsend,#afiles').forEach(b => b.disabled = on); $('#addl').classList.toggle('off', on); if (!on) over(''); }
$('#dsend').onclick = async () => {
  if (!strokes.length) return tip('Draw something first'); if (busy) return; lock(true);
  const d = cx.getImageData(0, 0, W, H).data, o = new Uint8Array(W * H * 2); for (let i = 0, j = 0; i < d.length; i += 4, j += 2) { const v = (d[i] & 0xF8) << 8 | (d[i + 1] & 0xFC) << 3 | d[i + 2] >> 3; o[j] = v & 255; o[j + 1] = v >> 8; }
  over('Sending… about 10 seconds'); const r = await keepTrying('/api/image', () => { const f = new FormData(); f.append('f', new Blob([o]), 'face.raw'); return f; }, 'Sending'); lock(false); tip(r.ok ? 'Sent. Look at the robot!' : r.why);
};

// ---- photos: cropped here to the robot's screen, kept on the robot
function crop(f) {
  return new Promise((ok, no) => {
    const i = new Image(), u = URL.createObjectURL(f); i.onerror = () => { URL.revokeObjectURL(u); no(); };
    i.onload = () => { const c = document.createElement('canvas'), x = c.getContext('2d'); c.width = W; c.height = H; const s = Math.max(W / i.width, H / i.height), w = i.width * s, h = i.height * s; x.imageSmoothingQuality = 'high'; x.fillStyle = '#000'; x.fillRect(0, 0, W, H); x.drawImage(i, (W - w) / 2, (H - h) * .35, w, h); URL.revokeObjectURL(u); c.toBlob(b => b ? ok([c.toDataURL('image/jpeg', .7), b]) : no(), 'image/jpeg', .88); }; i.src = u;   // tall photos: a little above the middle, where faces are
  });
}
$('#afiles').onchange = async e => {
  const fs = [...e.target.files]; e.target.value = ''; if (!fs.length || busy) return; lock(true); let good = 0, skipped = 0, bad = ''; clearTimeout(played); played = 1;
  over('Getting ready…'); const r0 = await keepTrying('/api/state', () => undefined, 'Getting ready'); if (!r0.ok) bad = r0.why;
  for (let i = 0; i < fs.length && !bad; i++) {
    if (S.album >= MAX) { bad = `The album is full (${MAX} photos)`; break; }
    let pic, b; try { [pic, b] = await crop(fs[i]); } catch (x) { skipped++; continue; }
    eyes.style.background = `url(${pic}) center/cover`; const what = `${i + 1} of ${fs.length}`, n = S.album + 1; over('Sending ' + what);
    const r = await keepTrying('/api/album', () => { const f = new FormData(); f.append('n', n); f.append('f', b, 'photo.jpg'); return f; }, 'Sending ' + what);   // the same number again, so a photo never lands twice
    if (r.ok && r.j.album >= n) good++; else bad = r.why || 'The robot did not keep it';
  }
  played = 0; lock(false); tip([good && `${good} added`, skipped && `${skipped} could not be opened`, bad].filter(Boolean).join('. ')); setTimeout(draw, 3600);
};
$('#ashow').onclick = () => tell('/api/mode', { m: 'album' }, 'Look at the robot!');

(async () => { open('faces'); await ask('/api/state'); let have = false; for (; ;) { if (!document.hidden) { if (!have) have = await deck(); else if (!busy && !holding && !sending) await ask('/api/state'); } await sleep(have ? 6000 : 3000); } })();
