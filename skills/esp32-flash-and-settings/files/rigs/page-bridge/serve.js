// node serve.js FOLDER PORT MINUTES: a site's folder as it is, guard.js and cable.js put first into every page as it goes out.
// The folder is not changed. It ends by itself.
const http = require('http'), fs = require('fs'), path = require('path');
const root = path.resolve(process.argv[2]), port = Number(process.argv[3]);
const TYPE = { html: 'text/html; charset=utf-8', js: 'text/javascript', css: 'text/css', json: 'application/json', wasm: 'application/wasm',
  png: 'image/png', jpg: 'image/jpeg', gif: 'image/gif', svg: 'image/svg+xml', md: 'text/plain; charset=utf-8', txt: 'text/plain; charset=utf-8' };
const OURS = { '/__guard.js': 'guard.js', '/__cable.js': 'cable.js' };
http.createServer((q, r) => {
  const u = decodeURIComponent(new URL(q.url, 'http://x').pathname);
  let f = OURS[u] ? path.join(__dirname, OURS[u]) : path.join(root, u);
  if (!OURS[u] && f !== root && !f.startsWith(root + path.sep)) { r.writeHead(403).end(); return; }
  if (fs.existsSync(f) && fs.statSync(f).isDirectory()) {
    if (!u.endsWith('/')) { r.writeHead(301, { Location: u + '/' }).end(); return; }
    f = path.join(f, 'index.html');
  }
  if (!fs.existsSync(f)) { r.writeHead(404).end(); return; }
  let body = fs.readFileSync(f);
  if (f.endsWith('.html')) {
    body = body.toString('utf8').replace(/<head>/i, (m) => `${m}<script src="/__guard.js"></script><script src="/__cable.js"></script>`);
  }
  r.writeHead(200, { 'Content-Type': TYPE[path.extname(f).slice(1)] ?? 'application/octet-stream', 'Cache-Control': 'no-store' }).end(body);
}).listen(port, 'localhost', () => console.log(`http://localhost:${port}/`));
setTimeout(() => process.exit(0), Number(process.argv[4] ?? 60) * 60000);
