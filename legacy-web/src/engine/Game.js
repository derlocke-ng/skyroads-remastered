/**
 * Game - Main game controller and state machine.
 * Manages the game loop with fixed timestep (~70 Hz like original DOS),
 * state transitions, and coordinates all subsystems.
 */
import { Input } from './Input.js';
import { Renderer } from '../renderer/Renderer.js';
import { HUD } from '../renderer/HUD.js';
import { AssetLoader } from '../data/AssetLoader.js';
import { AudioManager } from '../audio/AudioManager.js';
import { MenuState } from '../states/MenuState.js';
import { LevelSelectState } from '../states/LevelSelectState.js';
import { PlayState } from '../states/PlayState.js';
import { HelpState } from '../states/HelpState.js';
import { SettingsState } from '../states/SettingsState.js';
import { TICK_DURATION } from '../data/Constants.js';

export class Game {
  constructor(container) {
    // Core systems
    this.input = new Input();
    this.renderer = new Renderer(container);
    this.assets = new AssetLoader();
    this.audio = new AudioManager();
    this.hud = new HUD(this.renderer.hudCtx);

    // Game states
    this.states = {
      menu: new MenuState(this),
      levelSelect: new LevelSelectState(this),
      play: new PlayState(this),
      help: new HelpState(this),
      settings: new SettingsState(this),
    };
    this.currentState = null;
    this.currentStateName = null;
    this.stateTransitioning = false; // prevent update during async transitions

    // Player progress
    this.completedLevels = new Set();

    // Game loop timing
    this.lastTime = 0;
    this.accumulator = 0;
    this.running = false;

    this._loop = this._loop.bind(this);
  }

  /**
   * Initialize and start the game.
   */
  async start() {
    const loadingEl = document.getElementById('loading');

    try {
      // Init audio on first interaction
      this._setupAudioOnInteraction();

      // Load HUD/menu images (these are drawn with Canvas2D)
      if (loadingEl) loadingEl.textContent = 'Loading menu assets...';
      await this.hud.loadImages();

      // Load 3D textures (world backgrounds, etc.)
      if (loadingEl) loadingEl.textContent = 'Loading world backgrounds...';
      await this.assets.loadAll((step, progress) => {
        if (loadingEl) {
          loadingEl.textContent = `Loading: ${step}... ${Math.round(progress * 100)}%`;
        }
      });

      // Load sound effects
      try {
        this.audio.init();
        await this.audio.loadAllSFX();
      } catch (e) {
        console.warn('SFX loading failed (non-critical):', e);
      }

      // Hide loading message
      if (loadingEl) loadingEl.style.display = 'none';

      // Start at main menu
      await this.setState('menu');

      // Start game loop
      this.running = true;
      this.lastTime = performance.now();
      requestAnimationFrame(this._loop);

    } catch (err) {
      console.error('Failed to start game:', err);
      if (loadingEl) {
        loadingEl.textContent = `Error: ${err.message}`;
        loadingEl.style.color = '#ff4444';
      }
    }
  }

  _setupAudioOnInteraction() {
    const initAudio = () => {
      this.audio.init();
      this.audio.resume();
      window.removeEventListener('click', initAudio);
      window.removeEventListener('keydown', initAudio);
    };
    window.addEventListener('click', initAudio, { once: true });
    window.addEventListener('keydown', initAudio, { once: true });
  }

  /**
   * Switch to a new game state.
   * Prevents updates during async transitions.
   */
  async setState(stateName, ...args) {
    this.stateTransitioning = true;

    // Exit current state
    if (this.currentState && this.currentState.exit) {
      this.currentState.exit();
    }

    this.currentStateName = stateName;
    this.currentState = this.states[stateName];

    if (!this.currentState) {
      console.error(`Unknown state: ${stateName}`);
      this.stateTransitioning = false;
      return;
    }

    // Enter new state (may be async, e.g., loading level data)
    if (this.currentState.enter) {
      await this.currentState.enter(...args);
    }

    this.stateTransitioning = false;
  }

  /**
   * Main game loop with fixed timestep physics (~70 Hz).
   */
  _loop(timestamp) {
    if (!this.running) return;

    const frameTime = Math.min(timestamp - this.lastTime, 100);
    this.lastTime = timestamp;
    this.accumulator += frameTime;

    // Fixed timestep updates — skip if transitioning states
    if (!this.stateTransitioning) {
      while (this.accumulator >= TICK_DURATION * 1000) {
        if (this.currentState && this.currentState.update) {
          this.currentState.update(TICK_DURATION);
        }
        this.input.update();
        this.accumulator -= TICK_DURATION * 1000;
      }
    } else {
      // Drain accumulator during transitions to avoid catchup burst
      this.accumulator = 0;
    }

    // Render 3D scene
    this.renderer.render();

    // Render 2D HUD overlay
    this.renderer.clearHUD();
    if (this.currentState && this.currentState.renderHUD) {
      this.currentState.renderHUD();
    }

    requestAnimationFrame(this._loop);
  }

  stop() {
    this.running = false;
  }

  destroy() {
    this.stop();
    this.input.destroy();
    this.renderer.destroy();
    this.audio.stopMusic();
  }
}
