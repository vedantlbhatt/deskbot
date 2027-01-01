// Puts the website together: app.js + style.css + font -> ../page.html (one file, nothing loaded from elsewhere). Run: npm install && npm run build
const fs = require('fs'), path = require('path'), es = require('esbuild'); process.chdir(__dirname);
const font = fs.readFileSync('node_modules/@fontsource-variable/unbounded/files/unbounded-latin-wght-normal.woff2').toString('base64');
const face = `@font-face{font-family:Unbounded;font-weight:200 900;font-display:swap;src:url(data:font/woff2;base64,${font}) format("woff2")}`;
const js = es.buildSync({ entryPoints: ['app.js'], bundle: true, minify: true, write: false, format: 'iife', target: 'safari15', legalComments: 'none' }).outputFiles[0].text.replace(/<\/script/gi, '<\\/script');
const css = es.buildSync({ entryPoints: ['style.css'], bundle: true, minify: true, write: false, target: 'safari15' }).outputFiles[0].text;
const layers = n => `<span class="print" aria-hidden="true">${Array.from({ length: n }, (_, i) => `<i style="--i:${i + 1}"></i>`).join('')}</span>`;      // the robot's depth: thin slices, one behind the other, like a 3D print
const fill = (f, o) => Object.entries(o).reduce((s, [k, v]) => s.split(k).join(v), fs.readFileSync(f, 'utf8'));
fs.writeFileSync('../page.html', fill('index.html', { '/*CSS*/': face + css, '/*JS*/': js, '<!--16-->': layers(16), '<!--10-->': layers(10) }));
fs.writeFileSync('../pair.html', fill('pair.html', { '/*CSS*/': face + css, '<!--16-->': layers(16), '<!--10-->': layers(10) }));
for (const f of ['page', 'pair']) console.log(f, Math.round(fs.statSync(`../${f}.html`).size / 1024) + ' KB');
