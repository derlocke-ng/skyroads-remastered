/**
 * Level data parser and accessor.
 * Parses the extracted JSON level format from the original SkyRoads.
 *
 * Level JSON structure:
 *   name: string
 *   gravity: number (raw, convert with gravityToDisplay)
 *   fuel: number
 *   oxygen: number
 *   palette: [R,G,B][] (72 entries, 0-255 RGB)
 *   tiles: Tile[][] (rows × 7 columns)
 *
 * Tile structure:
 *   raw: number
 *   floor: boolean
 *   bottom_color: number (0-15, 0 = no floor)
 *   top_color: number (0-15, 0 = default)
 *   height: number (0-5, elevation level)
 *   tunnel: boolean
 *   half_height: boolean (half-height top block/wall)
 *   full_height: boolean (full-height top block/wall)
 *   special: null | 'sticky' | 'slippery' | 'supplies' | 'boost' | 'burning'
 */
import { gravityToDisplay, HEIGHT_UNIT, ROAD_WIDTH } from './Constants.js';

export class LevelData {
  constructor(json) {
    this.name = json.name;
    this.gravityRaw = json.gravity;
    this.gravityDisplay = gravityToDisplay(json.gravity);
    this.fuel = json.fuel;
    this.oxygen = json.oxygen;
    this.palette = json.palette; // [R,G,B][] × 72
    this.tiles = json.tiles; // Tile[row][col]
    this.rows = json.tiles.length;
    this.cols = ROAD_WIDTH;
  }

  /**
   * Get a tile at (row, col). Returns null if out of bounds.
   */
  getTile(row, col) {
    if (row < 0 || row >= this.rows || col < 0 || col >= this.cols) {
      return null;
    }
    return this.tiles[row][col];
  }

  /**
   * Get the surface Y position for a tile (top of the floor block).
   * Returns null if no floor (gap).
   */
  getSurfaceY(row, col) {
    const tile = this.getTile(row, col);
    if (!tile || !tile.floor) return null;
    return tile.height * HEIGHT_UNIT;
  }

  /**
   * Get palette color for a bottom block face.
   * face: 'top' | 'front' | 'right' | 'left'
   * colorIndex: the tile's bottom_color (1-15)
   * Returns [R, G, B] or null.
   */
  getBottomFaceColor(colorIndex, face) {
    if (colorIndex <= 0 || colorIndex > 15) return null;
    const offsets = { top: 0, front: 15, right: 30, left: 45 };
    const idx = colorIndex + (offsets[face] || 0);
    return this.palette[idx] || [0, 0, 0];
  }

  /**
   * Get palette color for a top block (wall/obstacle) face.
   * face: 'top' | 'front' | 'right' | 'left' | 'inside'
   */
  getTopBlockColor(face) {
    const map = { top: 61, front: 62, right: 63, left: 64, inside: 65 };
    return this.palette[map[face]] || [0, 0, 0];
  }

  /**
   * Get palette color for tunnel pipe face.
   * index: 0-5 (front, inside, top, top/side, side, edge)
   */
  getPipeColor(index) {
    return this.palette[66 + index] || [0, 0, 0];
  }

  /**
   * Check if the level is complete (ship passed the last row).
   */
  isPastEnd(row) {
    return row >= this.rows;
  }

  /**
   * Get the world index for this level (0-9). Demo level returns -1.
   */
  getWorldIndex(levelIndex) {
    if (levelIndex === 0) return -1; // demo
    return Math.floor((levelIndex - 1) / 3);
  }
}
