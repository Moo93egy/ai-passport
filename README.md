# Beyond Earth for the FoloToy AI Passport

A civilization game that zooms from a whole world down to one person. Lead a
nation, steer its cities, answer events, follow the people you care about, and race
three rival nations to build a far colony that can live on its own.

- **Four eras**, each with its own words, towns, title picture, raiders and a
  four-chapter story: the Space Age, the Age of Dragons, the Age of Sail and After the Fall.
- **One zoom path**: world map, then an animated town with named residents, then one person.
- **Wars with real risk**: armies march across the map and beaten cities burn; every
  attack costs supplies and wears your people down, storms can break any offensive, and
  conquered cities may rise again.
- **Choices that come back**: refugees you took in, a prodigy you schooled, a tribute you
  paid or a strike you broke can return years later with a new decision.
- **Tales**: besides each era's main story, every world tells two of three era tales,
  three chapters each, set in one of your cities and ending one of four ways.
- **Great works**: eight wonders, each standing only once in the world, that you race the
  rivals to build. Choose a science goal, pass laws, order buildings, recruit, and sign
  trade pacts and alliances, all from simple lists.
- **Two ways to win**: grow the far colony to self-sufficiency, or conquer every rival.
  Each has its own ending scene and score bonus, and you can play on; your five best runs are kept.
- Seasons, 30 achievements, short sounds and a help page on every screen.

This branch is a fork of [FoloToy/ai-passport](https://github.com/FoloToy/ai-passport):
the BSP is unchanged and the baseline demo in `main/` is replaced by the game.

## Keys

| Key | Action |
| --- | --- |
| UP / DOWN | Move; on the map pick Your realm, a city or a colony |
| OK | Open or choose |
| Hold OK | Back (on the map: sleep) |
| Hold UP | Game speed: paused, slow, normal, fast |
| Hold DOWN | Help for this screen |

## Build and flash

```sh
. ~/esp-idf/export.sh          # ESP-IDF 5.5.3
sh tests/beyond-earth/run_host_tests.sh
./tools/validate.sh            # writes build/FoloToy-AI-Passport-full.bin
```

Flash the merged image at `0x0`. A full flash erases saved worlds and best runs.

## Status

Builds and passes FoloToy's validation gate and the game's host tests. Version 0.6.0
has run on a real Passport (owner's report, 2026-12-23). Version 0.7.0 (great works, tales,
laws and pacts pages, conquest victory) has run only in FoloToy's web simulator so far.
Saves from 0.5 and 0.6 load in 0.7.

## Licence

MIT, as upstream.
