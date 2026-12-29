// the film's own little server: the site's files as they lie on the disk, the clock put first into every page, and
// the film's own things under /__film/. nothing in the site's folder is changed
const fs = require('fs');
const http = require('http');
const path = require('path');

const TYPES = {
  '.html': 'text/html', '.js': 'text/javascript', '.mjs': 'text/javascript', '.css': 'text/css', '.json': 'application/json',
  '.wasm': 'application/wasm', '.svg': 'image/svg+xml', '.png': 'image/png', '.jpg': 'image/jpeg', '.webp': 'image/webp',
  '.wav': 'audio/wav', '.mp3': 'audio/mpeg', '.woff2': 'font/woff2',
};

module.exports = function serve(folder, film) {
  const site = path.resolve(folder, film.site);
  const mine = (name) => fs.readFileSync(path.join(__dirname, name), 'utf8');
  const optional = (name) => (fs.existsSync(path.join(folder, name)) ? fs.readFileSync(path.join(folder, name), 'utf8') : '');

  const config = () => `window.FILM = ${JSON.stringify({ page: film.size, address: film.address, name: film.name, device: film.device })};\n`;
  const own = {
    '/__film/stage.html': () => mine('stage.html').replace('<div id="end"></div>', () => `<div id="end">${optional('end.html')}</div>`),
    '/__film/clock.js': () => mine('clock.js'),
    '/__film/layout.js': () => mine('layout.js'),
    '/__film/config.js': config,
  };

  // the clock first, then the film's own scripts (a pretend device, a setting kept in localStorage), then the page
  const withClock = (html, isPage) => {
    let first = '<script src="/__film/clock.js"></script>';
    if (isPage) {
      first += `<script>Object.defineProperty(window, 'devicePixelRatio', { get: () => ${film.sharp}, configurable: true });</script>`;
      for (const name of film.before) {
        first += `<script src="/__film/own/${name}"></script>`;
      }
    }
    return /<head[^>]*>/i.test(html) ? html.replace(/<head[^>]*>/i, (head) => head + first) : first + html;
  };

  const server = http.createServer((ask, answer) => {
    const url = decodeURIComponent(new URL(ask.url, 'http://film').pathname);
    const give = (body, type) => {
      answer.writeHead(200, { 'content-type': type ?? 'application/octet-stream', 'cache-control': 'no-store' });
      answer.end(body);
    };
    const none = () => {
      answer.writeHead(404);
      answer.end();
    };
    if (own[url]) {
      give(own[url](), TYPES[path.extname(url)]);
      return;
    }
    let file = path.join(site, url.endsWith('/') ? `${url}index.html` : url);
    if (url.startsWith('/__film/own/')) {
      file = path.join(folder, url.slice('/__film/own/'.length));
    } else if (film.replace[url]) {
      file = path.join(folder, film.replace[url]);     // a file of the site with the film's own in its place
    }
    if (!file.startsWith(site) && !file.startsWith(path.resolve(folder))) {
      none();
      return;
    }
    fs.readFile(file, (error, body) => {
      if (error) {
        none();
      } else if (path.extname(file) === '.html') {
        give(withClock(body.toString('utf8'), url === film.page), 'text/html');
      } else {
        give(body, TYPES[path.extname(file)]);
      }
    });
  });
  return new Promise((ready) => {
    server.listen(0, '127.0.0.1', () => ready({ port: server.address().port, close: () => { server.close(); server.closeAllConnections(); } }));
  });
};
