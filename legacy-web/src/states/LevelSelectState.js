/**
 * Level Select State (Go Menu).
 * Allows the player to pick a world (1-10) and road (R1-R3).
 * Uses the original Go Menu background image.
 * 10 worlds × 3 roads = 30 playable levels.
 */
import { WORLDS, ROADS_PER_WORLD } from '../data/Constants.js';

export class LevelSelectState {
  constructor(game) {
    this.game = game;
    this.selectedWorld = 0;
    this.selectedRoad = 0;
  }

  enter() {
    // Clear 3D scene — this is a 2D menu
    this.game.renderer.clearScene();
    this.game.renderer.setBackground(null);
  }

  update(dt) {
    const input = this.game.input;

    if (input.isPressed('ArrowUp')) {
      this.selectedWorld = (this.selectedWorld - 1 + WORLDS) % WORLDS;
    }
    if (input.isPressed('ArrowDown')) {
      this.selectedWorld = (this.selectedWorld + 1) % WORLDS;
    }
    if (input.isPressed('ArrowLeft')) {
      this.selectedRoad = (this.selectedRoad - 1 + ROADS_PER_WORLD) % ROADS_PER_WORLD;
    }
    if (input.isPressed('ArrowRight')) {
      this.selectedRoad = (this.selectedRoad + 1) % ROADS_PER_WORLD;
    }

    if (input.enter) {
      // Level index: world * 3 + road + 1 (index 0 is demo)
      const levelIndex = this.selectedWorld * ROADS_PER_WORLD + this.selectedRoad + 1;
      this.game.setState('play', levelIndex);
    }

    if (input.escape) {
      this.game.setState('menu');
    }
  }

  renderHUD() {
    this.game.hud.drawLevelSelect(
      this.selectedWorld,
      this.selectedRoad
    );
  }

  exit() {}
}
