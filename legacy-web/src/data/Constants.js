/**
 * SkyRoads Remake - Game Constants
 * Matching original DOS game (1993) as closely as possible.
 */

// Original resolution
export const ORIGINAL_WIDTH = 320;
export const ORIGINAL_HEIGHT = 200;
export const ASPECT_RATIO = ORIGINAL_WIDTH / ORIGINAL_HEIGHT; // 1.6 (16:10)

// Dashboard occupies bottom 71px of the 200px screen
export const DASHBOARD_HEIGHT = 71;
export const VIEWPORT_HEIGHT = ORIGINAL_HEIGHT - DASHBOARD_HEIGHT; // 129px for 3D

// Timing - original runs at ~70 Hz DOS timer
export const TICK_RATE = 70;
export const TICK_DURATION = 1 / TICK_RATE;

// Road geometry
export const ROAD_WIDTH = 7; // tiles wide (columns 0-6)
export const TILE_SIZE = 2.0; // world units per tile (width and depth)
export const BLOCK_HEIGHT = 0.15; // visual thickness of a floor slab
export const HEIGHT_UNIT = 0.8; // world units per height level (0-5)
export const WALL_HEIGHT = 3.5; // full-height wall extends this far above surface
export const HALF_WALL_HEIGHT = 1.5; // half-height top block
export const TUNNEL_HEIGHT = 2.5; // tunnel ceiling above surface

// Ship dimensions (in world units)
export const SHIP_WIDTH = 1.4; // slightly less than 1 tile
export const SHIP_DEPTH = 1.6;
export const SHIP_HEIGHT = 0.4;

// Ship physics
export const SPEED_MAX = 10.0; // max forward speed (tiles/sec)
export const SPEED_MIN = 0;
export const ACCEL_RATE = 4.0; // acceleration (tiles/s²) when pressing up
export const DECEL_RATE = 6.0; // deceleration when pressing down
export const FRICTION = 0.8; // natural deceleration when no key pressed
export const LATERAL_SPEED = 10.0; // strafing speed (tiles/sec)

// Jump physics
export const JUMP_VELOCITY = 8.0; // initial upward velocity (world units/sec)
export const GRAVITY_SCALE = 0.035; // convert gravity_display to downward accel
// At gravity_display 500 (normal): accel = 17.5 u/s²
//   peak height = 64 / 35 ≈ 1.83 units ≈ 2.3 height levels
//   time to peak = 8 / 17.5 ≈ 0.46s, total jump ≈ 0.91s
// At gravity_display 100 (moon): accel = 3.5, peak ≈ 9.14 units
// At gravity_display 1700 (heavy): accel = 59.5, peak ≈ 0.54 units

// Gravity conversion: raw value in JSON → display value
export function gravityToDisplay(raw) {
  return (raw - 3) * 100;
}

// Resource drain
export const FUEL_DRAIN_PER_TILE = 1.0; // fuel units consumed per tile row traversed
export const OXYGEN_DRAIN_PER_SECOND = 1.0; // oxygen units consumed per second
export const SUPPLY_FUEL_RESTORE = 0.25; // fraction of max fuel restored per supply tile hit
export const SUPPLY_OXYGEN_RESTORE = 0.25; // fraction of max oxygen restored

// Tile special effects on speed
export const STICKY_SPEED_FACTOR = 0.4; // speed multiplied by this on sticky tiles
export const BOOST_SPEED_ADD = 3.0; // speed added per second on boost tiles
export const SLIPPERY_FRICTION = 0.0; // no friction on slippery tiles

// Camera
export const CAMERA_DISTANCE = 6.0; // units behind ship
export const CAMERA_HEIGHT = 2.5; // units above road surface
export const CAMERA_LOOK_AHEAD = 8.0; // units ahead of ship to look at
export const CAMERA_FOV = 60; // degrees

// Rendering
export const RENDER_DISTANCE = 60; // tiles ahead to show
export const RENDER_BEHIND = 5; // tiles behind to keep visible
export const FOG_NEAR = 40; // fog start distance
export const FOG_FAR = 120; // fog end distance

// Tile special type identifiers
export const SPECIAL_STICKY = 'sticky';
export const SPECIAL_SLIPPERY = 'slippery';
export const SPECIAL_SUPPLIES = 'supplies';
export const SPECIAL_BOOST = 'boost';
export const SPECIAL_BURNING = 'burning';

// HUD / Gauges
export const SPEEDOMETER_POSITIONS = 34; // 0-33 needle angles
export const GAUGE_POSITIONS = 10; // 0-9 fuel/oxygen bar states

// Per-state screen positions (VGA coords) extracted from original DAT files
// Each entry is [x, y] where the sprite is drawn on the 320x200 screen
export const NEEDLE_POS = [
  [144,188],[140,182],[136,180],[132,177],[129,174],[128,171],[127,168],[127,162],
  [128,157],[130,153],[133,149],[137,146],[141,143],[145,141],[149,140],[154,139],
  [158,139],[163,139],[165,139],[168,140],[171,141],[173,144],[176,146],[178,150],
  [180,153],[182,158],[183,163],[183,169],[182,172],[180,175],[178,178],[176,180],
  [176,183],[176,189],
];
export const FUEL_POS = [
  [146,170],[147,172],[150,175],[154,176],[159,177],
  [163,177],[166,176],[169,174],[171,171],[173,170],
];
export const OXY_POS = [
  [146,163],[147,159],[150,156],[154,155],[159,154],
  [163,154],[166,155],[169,157],[171,159],[173,164],
];

// Car sprite rendering
export const CAR_TOTAL_FRAMES = 81;
export const CAR_MAIN_FRAMES_START = 18; // frames 18-80 are the main game sprites
export const CAR_MAIN_FRAMES_COUNT = 63; // 63 main frames
export const CAR_CENTER_FRAME = 49; // forward-facing center frame
export const CAR_SCREEN_X = 148; // center of road on screen
export const CAR_SCREEN_Y = 100; // just above dashboard

// Dashboard position in 320×200 space
export const DASHBOARD_Y = 129; // top of dashboard in screen coords

// Level database
export const TOTAL_LEVELS = 31; // 1 demo + 10 worlds × 3 roads
export const WORLDS = 10;
export const ROADS_PER_WORLD = 3;

// World names
export const WORLD_NAMES = [
  'Red Heat', 'Electra', 'Desert', 'Oasis', 'Corkscrew',
  'Magnetic', 'Dragonfly', 'Firestorm', 'Mystery', 'Tundra'
];

// Level file names
export const LEVEL_FILES = [
  'level_00_demo_level.json',
  'level_01_red_heat_r1.json', 'level_02_red_heat_r2.json', 'level_03_red_heat_r3.json',
  'level_04_electra_r1.json', 'level_05_electra_r2.json', 'level_06_electra_r3.json',
  'level_07_desert_r1.json', 'level_08_desert_r2.json', 'level_09_desert_r3.json',
  'level_10_oasis_r1.json', 'level_11_oasis_r2.json', 'level_12_oasis_r3.json',
  'level_13_corkscrew_r1.json', 'level_14_corkscrew_r2.json', 'level_15_corkscrew_r3.json',
  'level_16_magnetic_r1.json', 'level_17_magnetic_r2.json', 'level_18_magnetic_r3.json',
  'level_19_dragonfly_r1.json', 'level_20_dragonfly_r2.json', 'level_21_dragonfly_r3.json',
  'level_22_firestorm_r1.json', 'level_23_firestorm_r2.json', 'level_24_firestorm_r3.json',
  'level_25_mystery_r1.json', 'level_26_mystery_r2.json', 'level_27_mystery_r3.json',
  'level_28_tundra_r1.json', 'level_29_tundra_r2.json', 'level_30_tundra_r3.json',
];
