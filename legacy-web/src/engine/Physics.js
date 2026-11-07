/**
 * Ship physics and collision detection.
 * Handles forward movement, lateral strafing, jumping, gravity,
 * fuel/oxygen drain, and tile-based collision.
 */
import {
  TILE_SIZE, HEIGHT_UNIT, ROAD_WIDTH, BLOCK_HEIGHT,
  SPEED_MAX, SPEED_MIN, ACCEL_RATE, DECEL_RATE, FRICTION,
  LATERAL_SPEED, JUMP_VELOCITY, GRAVITY_SCALE,
  FUEL_DRAIN_PER_TILE, OXYGEN_DRAIN_PER_SECOND,
  SUPPLY_FUEL_RESTORE, SUPPLY_OXYGEN_RESTORE,
  STICKY_SPEED_FACTOR, BOOST_SPEED_ADD, SLIPPERY_FRICTION,
  WALL_HEIGHT, HALF_WALL_HEIGHT, SHIP_HEIGHT, SHIP_WIDTH,
} from '../data/Constants.js';

export class Physics {
  constructor() {
    this.reset();
  }

  reset() {
    // Position (world units)
    this.x = 0; // lateral position (0 = center of road)
    this.y = 0; // vertical position (surface height)
    this.z = 0; // forward position along the road

    // Velocity
    this.speed = 0; // forward speed (tiles/sec)
    this.vy = 0; // vertical velocity (upward positive)
    this.vx = 0; // lateral velocity

    // State
    this.onGround = true;
    this.alive = true;
    this.deathCause = null;
    this.finished = false;

    // Resources
    this.fuel = 0;
    this.maxFuel = 0;
    this.oxygen = 0;
    this.maxOxygen = 0;

    // Level properties
    this.gravityAccel = 0;
    this.levelRows = 0;

    // Tracking
    this.lastRow = 0; // last tile row the ship was on
    this.currentTileSpecial = null;
    this.distanceTraveled = 0;
  }

  /**
   * Initialize physics for a specific level.
   */
  initForLevel(levelData) {
    this.reset();

    // Start at the beginning of the road, center column
    this.x = 0; // center
    this.y = 0;
    this.z = -2 * TILE_SIZE; // start a couple rows in (road extends in -Z)

    // Resources from level data
    this.fuel = levelData.fuel;
    this.maxFuel = levelData.fuel;
    this.oxygen = levelData.oxygen;
    this.maxOxygen = levelData.oxygen;

    // Gravity: convert raw → display → physics acceleration
    this.gravityAccel = levelData.gravityDisplay * GRAVITY_SCALE;
    this.levelRows = levelData.rows;

    this.alive = true;
    this.deathCause = null;
    this.finished = false;
    this.onGround = true;
    this.speed = 0;
    this.lastRow = 0;
  }

  /**
   * Update ship physics for one tick.
   * @param {number} dt - Time step in seconds
   * @param {object} input - Input state { left, right, accelerate, decelerate, jump }
   * @param {LevelData} level - Current level data
   * @returns {string|null} - Death cause or 'win' or null
   */
  update(dt, input, level) {
    if (!this.alive) return this.deathCause;
    if (this.finished) return 'win';

    // --- Forward speed ---
    if (input.accelerate) {
      this.speed += ACCEL_RATE * dt;
    } else if (input.decelerate) {
      this.speed -= DECEL_RATE * dt;
    } else {
      // Natural friction (unless on slippery tile)
      const fric = this.currentTileSpecial === 'slippery' ? SLIPPERY_FRICTION : FRICTION;
      if (this.speed > 0) {
        this.speed -= fric * dt;
        if (this.speed < 0) this.speed = 0;
      }
    }

    // Tile effects on speed
    if (this.onGround && this.currentTileSpecial === 'sticky') {
      this.speed *= Math.pow(STICKY_SPEED_FACTOR, dt); // gradual slowdown
    }
    if (this.onGround && this.currentTileSpecial === 'boost') {
      this.speed += BOOST_SPEED_ADD * dt;
    }

    // Clamp speed
    this.speed = Math.max(SPEED_MIN, Math.min(SPEED_MAX, this.speed));

    // --- Lateral movement ---
    if (input.left) {
      this.vx = -LATERAL_SPEED;
    } else if (input.right) {
      this.vx = LATERAL_SPEED;
    } else {
      this.vx = 0;
    }

    // Update lateral position
    this.x += this.vx * TILE_SIZE * dt;

    // Clamp to road bounds (columns 0-6, centered at 0 = column 3)
    const halfRoad = ((ROAD_WIDTH - 1) / 2) * TILE_SIZE;
    this.x = Math.max(-halfRoad, Math.min(halfRoad, this.x));

    // --- Jumping ---
    if (input.jump && this.onGround) {
      this.vy = JUMP_VELOCITY;
      this.onGround = false;
    }

    // --- Vertical movement (gravity) ---
    if (!this.onGround) {
      this.vy -= this.gravityAccel * dt;
      this.y += this.vy * dt;
    }

    // --- Forward movement ---
    const forwardDist = this.speed * TILE_SIZE * dt;
    this.z -= forwardDist; // road extends in -Z direction
    this.distanceTraveled += this.speed * dt; // in tile units

    // --- Determine current tile ---
    const col = this.getCurrentColumn();
    const row = this.getCurrentRow();

    // --- Check level completion ---
    if (row >= level.rows) {
      this.finished = true;
      return 'win';
    }

    // --- Collision detection ---
    const collision = this.checkCollision(col, row, level);
    if (collision) {
      this.alive = false;
      this.deathCause = collision;
      return collision;
    }

    // --- Ground detection & landing ---
    if (row >= 0 && row < level.rows && col >= 0 && col < ROAD_WIDTH) {
      const tile = level.getTile(row, col);
      if (tile && tile.floor) {
        const surfaceY = tile.height * HEIGHT_UNIT;
        this.currentTileSpecial = tile.special;

        if (this.y <= surfaceY && !this.onGround) {
          // Landing
          this.y = surfaceY;
          this.vy = 0;
          this.onGround = true;
        } else if (this.onGround) {
          // Snap to surface when walking between tiles of different heights
          this.y = surfaceY;
        }
      } else if (!tile || !tile.floor) {
        // No floor under ship
        this.currentTileSpecial = null;
        if (this.onGround) {
          // Walked off edge → start falling
          this.onGround = false;
          this.vy = 0;
        }
      }
    }

    // --- Fell too low → death ---
    if (this.y < -5) {
      this.alive = false;
      this.deathCause = 'fell';
      return 'fell';
    }

    // --- Resource drain ---
    // Fuel: drains based on distance traveled
    const rowsThisTick = this.speed * dt;
    this.fuel -= rowsThisTick * FUEL_DRAIN_PER_TILE;

    // Oxygen: drains with time
    this.oxygen -= dt * OXYGEN_DRAIN_PER_SECOND;

    // Supply tile refill
    if (this.onGround && this.currentTileSpecial === 'supplies') {
      // Check if we moved to a new row (only refill once per tile)
      if (row !== this.lastRow) {
        this.fuel = Math.min(this.maxFuel, this.fuel + this.maxFuel * SUPPLY_FUEL_RESTORE);
        this.oxygen = Math.min(this.maxOxygen, this.oxygen + this.maxOxygen * SUPPLY_OXYGEN_RESTORE);
      }
    }

    // Resource depletion → death
    if (this.fuel <= 0) {
      this.fuel = 0;
      this.alive = false;
      this.deathCause = 'fuel';
      return 'fuel';
    }
    if (this.oxygen <= 0) {
      this.oxygen = 0;
      this.alive = false;
      this.deathCause = 'oxygen';
      return 'oxygen';
    }

    this.lastRow = row;
    return null;
  }

  /**
   * Check for collisions with walls, burning tiles, etc.
   */
  checkCollision(col, row, level) {
    // Off the sides of the road
    if (col < 0 || col >= ROAD_WIDTH) {
      return 'fell';
    }

    const tile = level.getTile(row, col);
    if (!tile) return null;

    // Burning tile — death on contact when on ground
    if (tile.floor && tile.special === 'burning' && this.onGround) {
      const surfaceY = tile.height * HEIGHT_UNIT;
      if (Math.abs(this.y - surfaceY) < 0.1) {
        return 'burning';
      }
    }

    // Full-height wall collision
    if (tile.full_height && tile.floor) {
      const wallBottom = tile.height * HEIGHT_UNIT;
      const wallTop = wallBottom + WALL_HEIGHT;
      const shipTop = this.y + SHIP_HEIGHT;
      if (this.y < wallTop && shipTop > wallBottom) {
        return 'wall';
      }
    }

    // Half-height wall collision
    if (tile.half_height && tile.floor) {
      const wallBottom = tile.height * HEIGHT_UNIT;
      const wallTop = wallBottom + HALF_WALL_HEIGHT;
      const shipTop = this.y + SHIP_HEIGHT;
      if (this.y < wallTop && shipTop > wallBottom) {
        return 'wall';
      }
    }

    // Also check the tile one ahead for forward wall collision
    const nextTile = level.getTile(row + 1, col);
    if (nextTile && (nextTile.full_height || nextTile.half_height) && nextTile.floor) {
      const hw = nextTile.full_height ? WALL_HEIGHT : HALF_WALL_HEIGHT;
      const wallBottom = nextTile.height * HEIGHT_UNIT;
      const wallTop = wallBottom + hw;
      const shipTop = this.y + SHIP_HEIGHT;
      // Only collision if we're close to the row boundary
      const rowProgress = (-this.z / TILE_SIZE) - row;
      if (rowProgress > 0.7 && this.y < wallTop && shipTop > wallBottom) {
        return 'wall';
      }
    }

    return null;
  }

  /** Get current tile column (0-6) from world X position */
  getCurrentColumn() {
    return Math.round(this.x / TILE_SIZE + (ROAD_WIDTH - 1) / 2);
  }

  /** Get current tile row from world Z position */
  getCurrentRow() {
    return Math.floor(-this.z / TILE_SIZE);
  }

  /** Get speed as a 0-33 index for the speedometer */
  getSpeedIndex() {
    return Math.min(33, Math.floor((this.speed / SPEED_MAX) * 33));
  }

  /** Get fuel as a 0-9 index for the gauge */
  getFuelIndex() {
    if (this.maxFuel <= 0) return 0;
    return Math.min(9, Math.floor((this.fuel / this.maxFuel) * 10));
  }

  /** Get oxygen as a 0-9 index for the gauge */
  getOxygenIndex() {
    if (this.maxOxygen <= 0) return 0;
    return Math.min(9, Math.floor((this.oxygen / this.maxOxygen) * 10));
  }

  /** Get fuel as fraction (0-1) */
  getFuelFraction() {
    return this.maxFuel > 0 ? Math.max(0, this.fuel / this.maxFuel) : 0;
  }

  /** Get oxygen as fraction (0-1) */
  getOxygenFraction() {
    return this.maxOxygen > 0 ? Math.max(0, this.oxygen / this.maxOxygen) : 0;
  }
}
