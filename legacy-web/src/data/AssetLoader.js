/**
 * Asset loader - centralized loading for textures, JSON, and audio.
 * Uses Three.js TextureLoader for images and fetch for JSON/audio.
 */
import * as THREE from 'three';
import { LEVEL_FILES, TOTAL_LEVELS, WORLDS } from './Constants.js';

export class AssetLoader {
  constructor() {
    this.textureLoader = new THREE.TextureLoader();
    this.textures = {};
    this.levels = {};
    this.loaded = false;
  }

  /**
   * Load a single texture, configure for pixel art (nearest filtering).
   */
  loadTexture(name, url) {
    return new Promise((resolve, reject) => {
      this.textureLoader.load(
        url,
        (texture) => {
          texture.magFilter = THREE.NearestFilter;
          texture.minFilter = THREE.NearestFilter;
          texture.colorSpace = THREE.LinearSRGBColorSpace;
          this.textures[name] = texture;
          resolve(texture);
        },
        undefined,
        (err) => {
          console.warn(`Failed to load texture "${name}" from ${url}`);
          resolve(null); // Don't reject - gracefully handle missing assets
        }
      );
    });
  }

  /**
   * Load a JSON file (level data, etc.)
   */
  async loadJSON(url) {
    try {
      const response = await fetch(url);
      if (!response.ok) throw new Error(`HTTP ${response.status}`);
      return await response.json();
    } catch (e) {
      console.warn(`Failed to load JSON from ${url}:`, e);
      return null;
    }
  }

  /**
   * Load all world background textures (10 worlds).
   */
  async loadWorldBackgrounds() {
    const promises = [];
    for (let i = 0; i < WORLDS; i++) {
      promises.push(this.loadTexture(`world${i}`, `assets/worlds/world${i}_img0.png`));
    }
    await Promise.all(promises);
  }

  /**
   * Load dashboard and gauge textures.
   */
  async loadDashboard() {
    const promises = [
      this.loadTexture('dashboard', 'assets/dashboard/dashboard_img0.png'),
    ];
    // Load 34 speed needle sprites
    for (let i = 0; i < 34; i++) {
      const idx = String(i).padStart(2, '0');
      promises.push(
        this.loadTexture(`speed_needle_${idx}`, `assets/dashboard/speed_needle_${idx}.png`)
      );
    }
    await Promise.all(promises);
  }

  /**
   * Load menu screen textures.
   */
  async loadMenus() {
    await Promise.all([
      this.loadTexture('menu_bg', 'assets/intro/intro_img0.png'),
      this.loadTexture('menu_title', 'assets/intro/intro_img2.png'),
      this.loadTexture('menu_frame', 'assets/menus/mainmenu_img0.png'),
      this.loadTexture('gomenu_bg', 'assets/menus/gomenu_img0.png'),
      this.loadTexture('logo', 'assets/logo/logo.png'),
    ]);
  }

  /**
   * Load a single level's tile data.
   */
  async loadLevel(index) {
    if (this.levels[index]) return this.levels[index];
    const filename = LEVEL_FILES[index];
    if (!filename) return null;
    const data = await this.loadJSON(`assets/levels/${filename}`);
    if (data) {
      this.levels[index] = data;
    }
    return data;
  }

  /**
   * Load all essential assets for gameplay.
   */
  async loadAll(progressCallback) {
    const steps = [
      { name: 'World backgrounds', fn: () => this.loadWorldBackgrounds() },
      { name: 'Dashboard', fn: () => this.loadDashboard() },
      { name: 'Menus', fn: () => this.loadMenus() },
    ];

    for (let i = 0; i < steps.length; i++) {
      if (progressCallback) {
        progressCallback(steps[i].name, i / steps.length);
      }
      await steps[i].fn();
    }

    if (progressCallback) progressCallback('Ready', 1);
    this.loaded = true;
  }

  getTexture(name) {
    return this.textures[name] || null;
  }
}
