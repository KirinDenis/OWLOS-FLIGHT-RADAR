/* the desk's picture this browser last sent each big board (flow.js deskShown), kept here by the board's MAC as the
 * board keeps it in its flash: after a reload its twin shows it under the desk again, as the board does after a
 * restart. the board does not send its picture back: one sent from another browser is not here, and the twin shows
 * the desk's own map then. IndexedDB, as a picture is some 200 KB: more than localStorage is for */
const DB = 'owlos.desk';
const STORE = 'kept';

function open() {
  return new Promise((ok, no) => {
    const r = indexedDB.open(DB, 1);
    r.onupgradeneeded = () => {
      r.result.createObjectStore(STORE);
    };
    r.onsuccess = () => ok(r.result);
    r.onerror = () => no(r.error);
  });
}

/* one request in a transaction of its own: what it answered, once the transaction is done */
async function run(mode, ask) {
  const db = await open();
  try {
    return await new Promise((ok, no) => {
      const t = db.transaction(STORE, mode);
      const r = ask(t.objectStore(STORE));
      t.oncomplete = () => ok(r.result);
      t.onerror = () => no(t.error);
      t.onabort = () => no(t.error);
    });
  } finally {
    db.close();
  }
}

/* p: { frame, w, h, day, m, perKm, grid, lat, lon }, as flow.js deskShown makes it */
export const keepDesk = (mac, p) => run('readwrite', (s) => s.put(p, mac));
export const keptDesk = (mac) => run('readonly', (s) => s.get(mac));
export const forgetDesk = (mac) => run('readwrite', (s) => s.delete(mac));
