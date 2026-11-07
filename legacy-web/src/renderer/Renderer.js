/**
 * Three.js renderer setup and management.
 * Handles scene, camera, WebGL renderer, and resize logic.
 * Maintains original 16:10 (320:200) aspect ratio.
 */
import * as THREE from 'three';
import {
  ASPECT_RATIO, CAMERA_FOV, CAMERA_DISTANCE, CAMERA_HEIGHT,
  CAMERA_LOOK_AHEAD, TILE_SIZE, FOG_NEAR, FOG_FAR,
  ORIGINAL_WIDTH, ORIGINAL_HEIGHT, DASHBOARD_HEIGHT,
} from '../data/Constants.js';

export class Renderer {
  constructor(container) {
    this.container = container;

    // Three.js core objects
    this.scene = new THREE.Scene();
    this.camera = new THREE.PerspectiveCamera(CAMERA_FOV, ASPECT_RATIO, 0.1, 200);

    // WebGL renderer
    this.webgl = new THREE.WebGLRenderer({
      antialias: false, // pixel-art style, no AA
      alpha: false,
    });
    this.webgl.setPixelRatio(1); // crisp pixels
    this.webgl.outputColorSpace = THREE.LinearSRGBColorSpace;
    this.webgl.setClearColor(0x000000);

    // Canvas styling
    this.webgl.domElement.style.position = 'absolute';
    this.webgl.domElement.style.imageRendering = 'pixelated';
    container.appendChild(this.webgl.domElement);

    // HUD overlay canvas (2D) for dashboard
    this.hudCanvas = document.createElement('canvas');
    this.hudCanvas.width = ORIGINAL_WIDTH;
    this.hudCanvas.height = ORIGINAL_HEIGHT;
    this.hudCanvas.style.position = 'absolute';
    this.hudCanvas.style.pointerEvents = 'none';
    this.hudCanvas.style.imageRendering = 'pixelated';
    this.hudCtx = this.hudCanvas.getContext('2d');
    container.appendChild(this.hudCanvas);

    // Fog for depth perception (matching original's vanishing point)
    this.scene.fog = new THREE.Fog(0x000000, FOG_NEAR, FOG_FAR);

    // Ambient light (no shading, flat colors like original)
    const ambient = new THREE.AmbientLight(0xffffff, 1.0);
    this.scene.add(ambient);

    // Viewport tracking
    this.gameWidth = 0;
    this.gameHeight = 0;
    this.offsetX = 0;
    this.offsetY = 0;

    // Handle resize
    this._onResize = this._onResize.bind(this);
    window.addEventListener('resize', this._onResize);
    this._onResize();
  }

  _onResize() {
    const windowW = this.container.clientWidth || window.innerWidth;
    const windowH = this.container.clientHeight || window.innerHeight;

    // Fit 16:10 in the window, maintaining aspect ratio
    if (windowW / windowH > ASPECT_RATIO) {
      this.gameHeight = windowH;
      this.gameWidth = Math.floor(this.gameHeight * ASPECT_RATIO);
    } else {
      this.gameWidth = windowW;
      this.gameHeight = Math.floor(this.gameWidth / ASPECT_RATIO);
    }

    this.offsetX = Math.floor((windowW - this.gameWidth) / 2);
    this.offsetY = Math.floor((windowH - this.gameHeight) / 2);

    // Update WebGL renderer
    this.webgl.setSize(this.gameWidth, this.gameHeight);
    this.webgl.domElement.style.left = this.offsetX + 'px';
    this.webgl.domElement.style.top = this.offsetY + 'px';

    // Update HUD canvas
    this.hudCanvas.style.width = this.gameWidth + 'px';
    this.hudCanvas.style.height = this.gameHeight + 'px';
    this.hudCanvas.style.left = this.offsetX + 'px';
    this.hudCanvas.style.top = this.offsetY + 'px';

    // Camera aspect
    this.camera.aspect = ASPECT_RATIO;
    this.camera.updateProjectionMatrix();
  }

  /**
   * Set the world background texture (sky/landscape image).
   */
  setBackground(texture) {
    if (texture) {
      this.scene.background = texture;
    } else {
      this.scene.background = new THREE.Color(0x000020);
    }
  }

  /**
   * Set fog color to match the background atmosphere.
   */
  setFogColor(color) {
    if (this.scene.fog) {
      this.scene.fog.color.set(color);
    }
  }

  /**
   * Update camera to follow the ship.
   * Camera is positioned behind and above, looking forward at the road.
   * The ship itself is drawn as a 2D sprite (like the original game),
   * so the camera doesn't need to see the ship directly.
   */
  updateCamera(shipX, shipY, shipZ) {
    this.camera.position.set(
      shipX * 0.4,
      shipY + CAMERA_HEIGHT,
      shipZ + CAMERA_DISTANCE * TILE_SIZE
    );
    this.camera.lookAt(
      shipX * 0.2,
      shipY,
      shipZ - CAMERA_LOOK_AHEAD * TILE_SIZE
    );
  }

  /**
   * Render the 3D scene.
   */
  render() {
    this.webgl.render(this.scene, this.camera);
  }

  /**
   * Clear the HUD canvas for redrawing.
   */
  clearHUD() {
    this.hudCtx.clearRect(0, 0, ORIGINAL_WIDTH, ORIGINAL_HEIGHT);
  }

  /**
   * Add an object to the scene.
   */
  add(object) {
    this.scene.add(object);
  }

  /**
   * Remove an object from the scene.
   */
  remove(object) {
    this.scene.remove(object);
  }

  /**
   * Clear all objects from the scene (except lights).
   */
  clearScene() {
    const toRemove = [];
    this.scene.traverse((child) => {
      if (child.isMesh || child.isGroup) {
        toRemove.push(child);
      }
    });
    toRemove.forEach((obj) => {
      this.scene.remove(obj);
      if (obj.geometry) obj.geometry.dispose();
      if (obj.material) {
        if (Array.isArray(obj.material)) {
          obj.material.forEach(m => m.dispose());
        } else {
          obj.material.dispose();
        }
      }
    });
  }

  destroy() {
    window.removeEventListener('resize', this._onResize);
    this.webgl.dispose();
    this.container.removeChild(this.webgl.domElement);
    this.container.removeChild(this.hudCanvas);
  }
}
