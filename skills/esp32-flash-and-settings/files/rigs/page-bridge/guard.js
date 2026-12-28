// a test copy asks nobody outside this PC: the weather, the map's tiles, the search and the counters are refused here.
// a plain script, the first one of every page of the copy, its frames too
(() => {
  const real = window.fetch.bind(window);
  window.fetch = (input, init) => {
    const url = new URL(typeof input === 'string' || input instanceof URL ? String(input) : input.url, location.href);
    if (url.hostname !== 'localhost' && url.hostname !== '127.0.0.1') {
      window.refused = (window.refused || 0) + 1;
      return Promise.reject(new TypeError('test copy: no outside calls'));
    }
    return real(input, init);
  };
  navigator.sendBeacon = () => false;
})();
