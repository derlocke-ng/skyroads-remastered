/**
 * Ship 3D model.
 * Simple geometric representation of the SkyRoads ship.
 * Uses a tapered wedge shape reminiscent of the original sprite.
 */
import * as THREE from 'three';
import { SHIP_WIDTH, SHIP_DEPTH, SHIP_HEIGHT } from '../data/Constants.js';

export class ShipModel {
  constructor() {
    this.group = new THREE.Group();
    this.group.name = 'ship';
    this._buildGeometry();
  }

  _buildGeometry() {
    const w = SHIP_WIDTH / 2;
    const d = SHIP_DEPTH / 2;
    const h = SHIP_HEIGHT;

    // Main body: tapered box (wider at back, narrower at front)
    const bodyGeom = new THREE.BufferGeometry();

    // 8 vertices for a tapered box
    const frontW = w * 0.3; // narrow front
    const positions = new Float32Array([
      // Front face (4 verts) — narrow
      -frontW, 0, d,     // 0: front-left-bottom
       frontW, 0, d,     // 1: front-right-bottom
       frontW, h * 0.6, d, // 2: front-right-top
      -frontW, h * 0.6, d, // 3: front-left-top

      // Back face (4 verts) — wide
      -w, 0, -d,         // 4: back-left-bottom
       w, 0, -d,         // 5: back-right-bottom
       w, h, -d,         // 6: back-right-top
      -w, h, -d,         // 7: back-left-top
    ]);

    // 12 triangles (6 faces × 2 triangles each)
    const indices = [
      // Front face (-Z in ship local, but ship faces +Z)
      0, 1, 2,  0, 2, 3,
      // Back face
      5, 4, 7,  5, 7, 6,
      // Top face
      3, 2, 6,  3, 6, 7,
      // Bottom face
      4, 5, 1,  4, 1, 0,
      // Right face
      1, 5, 6,  1, 6, 2,
      // Left face
      4, 0, 3,  4, 3, 7,
    ];

    bodyGeom.setAttribute('position', new THREE.BufferAttribute(positions, 3));
    bodyGeom.setIndex(indices);
    bodyGeom.computeVertexNormals();

    // Ship colors — dark gray metallic body
    const bodyMat = new THREE.MeshBasicMaterial({ color: 0x556677 });
    const bodyMesh = new THREE.Mesh(bodyGeom, bodyMat);
    this.group.add(bodyMesh);

    // Cockpit: small bright element on top
    const cockpitGeom = new THREE.BoxGeometry(w * 0.5, h * 0.3, d * 0.6);
    const cockpitMat = new THREE.MeshBasicMaterial({ color: 0x88ccff });
    const cockpitMesh = new THREE.Mesh(cockpitGeom, cockpitMat);
    cockpitMesh.position.set(0, h * 0.8, -d * 0.1);
    this.group.add(cockpitMesh);

    // Engine glow: small bright element at back
    const engineGeom = new THREE.BoxGeometry(w * 0.8, h * 0.5, d * 0.15);
    const engineMat = new THREE.MeshBasicMaterial({ color: 0xff6633 });
    const engineMesh = new THREE.Mesh(engineGeom, engineMat);
    engineMesh.position.set(0, h * 0.3, -d);
    this.group.add(engineMesh);
    this.engineMesh = engineMesh;
  }

  /**
   * Update ship visual position.
   */
  setPosition(x, y, z) {
    this.group.position.set(x, y, z);
  }

  /**
   * Update engine glow based on speed (brighter = faster).
   */
  updateEngineGlow(speedFraction) {
    if (this.engineMesh) {
      const intensity = 0.3 + speedFraction * 0.7;
      this.engineMesh.material.color.setRGB(
        intensity,
        intensity * 0.4,
        intensity * 0.2
      );
    }
  }

  /**
   * Get the Three.js group for adding to the scene.
   */
  getObject() {
    return this.group;
  }

  dispose() {
    this.group.traverse((child) => {
      if (child.geometry) child.geometry.dispose();
      if (child.material) child.material.dispose();
    });
  }
}
