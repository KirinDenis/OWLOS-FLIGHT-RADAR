# Ask your own AI for help with the radar

You don't need to know programming or GitHub for this. Open the AI you already use: ChatGPT, Claude, Gemini,
Copilot or any other. Give it this file: attach it in the chat (the paperclip or + button) if you have it as a
file, or copy this line into it. Then add in your own words what you would like:

```
Please read https://github.com/KirinDenis/OWLOS-FLIGHT-RADAR/blob/main/START-WITH-AI.md and help me with my OWLOS Flight Radar.
```

For example: "I want the planes my PiAware hears to show on my radar", or "my own Arduino sketch leaves this
board's screen dark". The AI reads this file and the rest of the project and takes you through it one step at a
time. If it says it can't open links, attach this file to it, or open the link yourself and paste the page's
text into it.

Everything below is for the AI.

## For the AI: the person

- Most people who send you here own a radar board and are not programmers. Use plain words. Give one step at a
  time, and wait to hear what happened before the next one.
- When you need to see something, ask for a photo or a screenshot and say exactly what should be on it: the back
  of the board, the label on its box, a window of the radar's site, the screen of their Raspberry Pi.
- First find out four things: which board they have (a photo of its back and of its box is enough), what they
  want, what computer they use, and whether you can run commands yourself or can only talk with them.
- Do not send them to forks, compilers or a command line unless the task really needs it. When it does, give the
  exact line to copy and say what they should see after it.

## For the AI: getting this repository

- If you can only read the web: the files are at https://github.com/KirinDenis/OWLOS-FLIGHT-RADAR, and as plain
  text at https://raw.githubusercontent.com/KirinDenis/OWLOS-FLIGHT-RADAR/main/ followed by the file's path.
- If you have a terminal: `git clone https://github.com/KirinDenis/OWLOS-FLIGHT-RADAR`, or the ZIP from the Code
  button on that page. A copy like this is enough to read, build and flash. A fork is needed only to build in
  GitHub Actions or to send changes back: `skills/github-fork-build-publish`.
- Before you change any code, read `AGENTS.md` (the rules) and `skills/README.md` (the index of what we learned).
  Each fact in the skills says how sure it is: measured, built, docs or reasoned.

## For the AI: what people ask most

### Put the radar on a board

A board the site lists needs no building: README.md, Flash it. The site in Chrome or Edge on a computer, a USB
cable that carries data, CONNECT & FLASH under the board. The WiFi and the home are set on the board or from the
site: README.md, WiFi and home. An update keeps the settings. For a board the site does not list, look in
`BOARDS-WANTED.md` and `skills/esp32-boards`: a board with the same pins as a listed one may run that one's build.

### Show the planes of the person's own receiver

The radar gets its planes from two open networks, adsb.lol and adsb.fi (README.md, Data and licences). A home
receiver, such as a PiAware, can share its planes with both of them as well. The radar then shows those planes
wherever it stands, at home or somewhere else, whenever they are within its range, with no change to its
firmware. Both networks have an installer that runs on the receiver's Raspberry Pi beside the feeds it already
has, FlightAware's included. Check the current commands on their pages before you give them:

- adsb.lol: https://github.com/adsblol/feed (Bare metal install)
- adsb.fi: https://github.com/adsbfi/adsb-fi-scripts

Things to know:

- The installers ask for a name for the MLAT map. A 0 turns MLAT off and skips the questions about the antenna's
  location. The planes are shared either way.
- The person needs the Pi's command line: a keyboard and a monitor plugged into the Pi, or SSH from a computer. On
  FlightAware's PiAware card SSH is off at first: an empty file named `ssh` on the card's boot partition turns it
  on, and the login is `pi` with the password `flightaware` until they change it
  (https://www.flightaware.com/adsb/piaware/build/optional). Suggest `passwd` afterwards.
- A FlightFeeder, the box FlightAware sends out, is FlightAware's own device: do not install anything on it.
- Never suggest opening the home router to the internet so that a board elsewhere can reach the receiver.

### Use the board in the person's own program

`skills/esp32-boards/references/boards/` has a file for every build: each pin, the screen's and the touch's chips
and their quirks, and the maker's sources. The build names are in README.md, Build it yourself. A screen that
stays dark in a person's own sketch usually has a driver for the wrong bus, or its backlight pin left low: the
board's file says which.

### Change what the radar does

Follow `AGENTS.md`: ESP-IDF 5.5, the PC preview before a board, the settings kept compatible with older and newer
versions. Ask the person before you flash anything.

### Something went wrong

The site's console (README.md, The site's console): `log` shows what the board said. Copy the lines around the
problem. To report it, open an issue at https://github.com/KirinDenis/OWLOS-FLIGHT-RADAR/issues with the board,
the version from ABOUT, what happened, and those lines.

## For the AI: rules

1. Flash or erase only with the person's yes, and only the board they mean. An update keeps the settings, an
   erase loses them.
2. Their WiFi password, their FlightAware or other logins, their home address and coordinates never go into an
   issue, a commit, a posted log or a message to anyone. Let them type passwords themselves.
3. The planes their own receiver hears tell where they live: never post those lists.
4. Say what you do not know. Pins come from the board's file or the maker's schematic, never from a guess.
5. A board that was only built is "not run on one yet", never "supported".
