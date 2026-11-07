/**
 * Play State — Core gameplay.
 * Manages the active gameplay loop: ship movement, collision,
 * resource management, road rendering, and HUD updates.
 */
import { Physics } from '../engine/Physics.js';
import { RoadBuilder } from '../renderer/RoadBuilder.js';
import { LevelData } from '../data/LevelData.js';
import { TILE_SIZE, CAR_MAIN_FRAMES_START, CAR_MAIN_FRAMES_COUNT, ROAD_WIDTH } from '../data/Constants.js';

export class PlayState {
  constructor(game) {
    this.game = game;
    this.physics = null;
    this.roadBuilder = null;
    this.level = null;
    this.levelIndex = 0;
    this.paused = false;
    this.deathTimer = 0;
    this.winTimer = 0;
    this.ready = false; // true only after level is fully loaded
  }

  /**
   * Enter the play state with a specific level index.
   * Loads level data, builds 3D geometry, initializes physics.
   */
  async enter(levelIndex) {
    this.ready = false;
    this.levelIndex = levelIndex;
    this.paused = false;
    this.deathTimer = 0;
    this.winTimer = 0;

    // Load level data
    const json = await this.game.assets.loadLevel(levelIndex);
    if (!json) {
      console.error(`Failed to load level ${levelIndex}`);
      this.game.setState('menu');
      return;
    }
    this.level = new LevelData(json);

    // Clear previous scene
    this.game.renderer.clearScene();

    // Build road geometry
    this.roadBuilder = new RoadBuilder();
    const roadGroup = this.roadBuilder.build(this.level);
    this.game.renderer.add(roadGroup);

    // Set world background texture
    const worldIndex = this.level.getWorldIndex(levelIndex);
    const bgIndex = worldIndex >= 0 ? worldIndex : 0;
    const bgTexture = this.game.assets.getTexture(`world${bgIndex}`);
    this.game.renderer.setBackground(bgTexture);

    // Initialize physics for this level
    this.physics = new Physics();
    this.physics.initForLevel(this.level);

    // Set initial camera
    this.game.renderer.updateCamera(
      this.physics.x, this.physics.y, this.physics.z
    );

    // Resume audio context
    this.game.audio.resume();

    // Level is ready to play
    this.ready = true;

    console.log(
      `Level ${levelIndex}: ${this.level.name} | ` +
      `Gravity: ${this.level.gravityDisplay} | ` +
      `Fuel: ${this.level.fuel} | O2: ${this.level.oxygen} | ` +
      `Rows: ${this.level.rows}`
    );
  }

  /**
   * Update gameplay for one tick.
   */
  update(dt) {
    // Don't update if level isn't loaded yet
    if (!this.ready || !this.level || !this.physics) return;

    const input = this.game.input;

    // Pause toggle
    if (input.pause) {
      this.paused = !this.paused;
    }
    if (this.paused) return;

    // Escape → back to level select (or menu for demo)
    if (input.escape) {
      this._cleanup();
      if (this.levelIndex === 0) {
        this.game.setState('menu');
      } else {
        this.game.setState('levelSelect');
      }
      return;
    }

    // Death state — wait for Enter to retry
    if (!this.physics.alive) {
      this.deathTimer += dt;
      if (this.deathTimer > 1.0 && input.enter) {
        this._cleanup();
        this.enter(this.levelIndex).catch(e => console.error('Retry failed:', e));
      }
      return;
    }

    // Win state — wait for Enter to continue
    if (this.physics.finished) {
      this.winTimer += dt;
      if (this.winTimer > 1.0 && input.enter) {
        this._cleanup();
        const nextLevel = this.levelIndex + 1;
        if (this.levelIndex === 0) {
          // Demo level → back to menu
          this.game.setState('menu');
        } else if (nextLevel <= 30) {
          this.game.setState('play', nextLevel);
        } else {
          // Beat the game!
          this.game.setState('menu');
        }
      }
      return;
    }

    // --- Active gameplay ---

    // Run physics
    const result = this.physics.update(dt, {
      left: input.left,
      right: input.right,
      accelerate: input.accelerate,
      decelerate: input.decelerate,
      jump: input.jump,
    }, this.level);

    // Handle events
    if (result === 'win') {
      this.game.completedLevels.add(this.levelIndex);
      this.game.audio.playSFX('land');
    } else if (result && result !== null) {
      this.game.audio.playSFX('crash');
    }

    // Update camera to follow ship
    this.game.renderer.updateCamera(
      this.physics.x, this.physics.y, this.physics.z
    );

    // Jump SFX
    if (input.jump && this.physics.vy > 0) {
      this.game.audio.playSFX('jump');
    }
  }

  /**
   * Render gameplay HUD.
   */
  renderHUD() {
    if (!this.ready || !this.physics || !this.level) return;

    const p = this.physics;
    const hud = this.game.hud;

    // Draw the ship as a 2D sprite (like original game)
    // Map lateral position to car frame index
    const lateralFrac = (p.x / (TILE_SIZE * (ROAD_WIDTH - 1) / 2) + 1) / 2; // 0=left, 1=right
    const frameOffset = Math.round(lateralFrac * (CAR_MAIN_FRAMES_COUNT - 1));
    const carFrame = CAR_MAIN_FRAMES_START + Math.max(0, Math.min(CAR_MAIN_FRAMES_COUNT - 1, frameOffset));
    hud.drawShip(carFrame);

    // Draw the dashboard with gauge indices
    hud.drawDashboard(
      p.getSpeedIndex(),
      p.getFuelIndex(),
      p.getOxygenIndex()
    );

    // Overlay for special states
    if (!p.alive) {
      const causes = {
        wall: 'CRASHED INTO WALL',
        fell: 'FELL OFF THE ROAD',
        burning: 'BURNED UP',
        fuel: 'OUT OF FUEL',
        oxygen: 'OUT OF OXYGEN',
      };
      hud.drawOverlay(
        causes[p.deathCause] || 'GAME OVER',
        'Press ENTER to retry'
      );
    } else if (p.finished) {
      hud.drawOverlay('ROAD COMPLETE!', 'Press ENTER to continue');
    } else if (this.paused) {
      hud.drawOverlay('PAUSED', 'Press P to resume');
    }
  }

  /**
   * Clean up 3D objects when leaving.
   */
  _cleanup() {
    if (this.roadBuilder) {
      this.roadBuilder.dispose();
      this.roadBuilder = null;
    }
    this.game.renderer.clearScene();
    this.game.audio.stopMusic();
    this.ready = false;
  }

  exit() {
    this._cleanup();
  }
}
