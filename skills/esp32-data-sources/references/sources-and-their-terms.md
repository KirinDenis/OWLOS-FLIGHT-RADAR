# Sources and what they allow

Before a source goes into a firmware that strangers flash: may it, how often, what must be said. Free to read is not
free to pass on. Read on the services' own pages where there are any, on the date given; they change, so read again
before you build. None of this is legal advice.

## Asked by the boards or the site today

adsb.lol, adsb.fi, Flightradar24 with the person's own key, Open-Meteo, Nominatim, OpenStreetMap's tiles, Open Waters
AIS, NTP. Each has a file in `apis/` with its limits. The site also reads Terrain Tiles; the stars are a table.

- "(c) OpenStreetMap" is enough as the credit on a map, by the foundation's own guidelines; it must stand on the
  picture, not behind a button. [docs, 2026-12-25]

## Looked at, not used (2026-12-25) [docs]

Free to use as far as could be read:

- OurAirports: airports and runways, public domain.
- NASA Blue Marble: public domain.
- CelesTrak: orbits of the ISS and satellites; each set once per two hours, they block who asks more.
- wheretheiss.at: where the ISS is.
- NOAA SWPC: the aurora's forecast.
- aviationweather.gov: METAR and TAF, public data of the USA.
- SondeHub: weather balloons, CC BY-SA 2.0, credit.
- airplanes.live: not commercial, 1 request a second. It answered 403 to a stranger's board: `apis/airplanes-live.md`.

Only with the person's own key: FlightAware, openAIP (CC BY-NC).

With care:

- adsbdb's routes: a live question yes, a stored or shipped copy no, its authors do not allow it.
- hexdb: personal use, asks you to cache.
- planespotters.net photos: a thumbnail with the photographer's name **and a link back**. A board's screen has no link.
- RainViewer: personal use, credit; its free service was cut down from 2026-01-01.
- ip-api.com: free only for non-commercial use, 45 a minute, no HTTPS.

Not to be shipped:

- Airlines' logos: other people's trademarks and files, whatever repository they lie in. Draw the callsign, or a colour.
- A chip's firmware copied out of a maker's image, unless its licence says so.

## Rules that kept us out of trouble

1. Every request names the project in its User-Agent, never the person.
2. No server of our own between the board and the source: each board is one polite client. A shared key would make all
   of them one.
3. A paid service only with the person's own key, kept on the board, never sent back.
4. The credit stands where the data does.
5. A source that closes is a normal day: say it on the screen and go on with what is left.
6. Data shipped in the firmware keeps its licence: name it in the file's header and in the credits.
