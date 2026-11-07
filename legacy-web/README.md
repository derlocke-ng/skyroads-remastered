# SkyRoads Remastered — legacy Three.js prototype

> **Frozen (2026-11).** This browser prototype approximated the game with
> guessed physics constants and a mathematical road projection, and read the
> tile words with a wrong bit layout (bits 8–11 as a "height level"; see
> `../native/re/NOTES.md`). It could not be made faithful or deterministic.
> Development moved to the native C + SDL3 engine in `../native/`. Kept as a
> visual reference only. The asset pipeline it used lives in `../tools/`
> (`skyroads_extractor.py`) and writes PNG/JSON into `public/assets/`.

A 1:1-intended remake of SkyRoads (1993) in JavaScript/Three.js, rendering the
original 320×200 layout (138 px world backdrop, 3D road, 71 px dashboard) from
the extracted assets.

## Quick start

```bash
# from the repository root, once: extract PNG/JSON assets for the prototype
python3 tools/skyroads_extractor.py skyroads-dos legacy-web/public/assets
cd legacy-web && npm install && npm run dev     # http://localhost:3000
```

## Structure

```
legacy-web/
├── index.html
├── src/
│   ├── main.js                # bootstrap, state machine
│   ├── data/                  # Constants, AssetLoader (PNG/JSON from public/assets), LevelData
│   ├── engine/                # Game loop, Input, Physics (guessed constants)
│   ├── renderer/              # Three.js Renderer, RoadBuilder, ShipModel, HUD
│   ├── audio/AudioManager.js  # SFX from extracted WAVs
│   └── states/                # Menu, LevelSelect, Play, Help, Settings
└── public/assets/             # extractor output (git-ignored)
```

## License

Fan project for educational purposes. SkyRoads is © 1993 BlueMoon Interactive.
