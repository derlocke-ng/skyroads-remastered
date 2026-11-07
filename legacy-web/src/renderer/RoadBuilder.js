/**
 * Road geometry builder.
 * Converts level tile data into Three.js 3D geometry with per-face vertex colors.
 *
 * Palette mapping (72 entries per level, 0-indexed):
 *   0: always black
 *   1-15: bottom block TOP face colors (by color index 1-15)
 *   16-30: bottom block FRONT face colors
 *   31-45: bottom block RIGHT face colors
 *   46-60: bottom block LEFT face colors
 *   61: top block top face
 *   62: top block front face
 *   63: top block right face
 *   64: top block left face
 *   65: tunnel inside color
 *   66-71: pipe face colors
 *
 * Three.js BoxGeometry vertex order (4 vertices per face, 24 total):
 *   0-3:   +X face (right)
 *   4-7:   -X face (left)
 *   8-11:  +Y face (top)
 *   12-15: -Y face (bottom)
 *   16-19: +Z face (back, facing away from camera)
 *   20-23: -Z face (front, facing camera)
 */
import * as THREE from 'three';
import {
  TILE_SIZE, HEIGHT_UNIT, BLOCK_HEIGHT, ROAD_WIDTH,
  WALL_HEIGHT, HALF_WALL_HEIGHT, TUNNEL_HEIGHT,
} from '../data/Constants.js';

export class RoadBuilder {
  constructor() {
    this.roadGroup = null;
    this.materials = new Map(); // cache materials by color key
  }

  /**
   * Build the entire road mesh from level data.
   * Returns a THREE.Group containing all block meshes.
   */
  build(levelData) {
    this.dispose();
    this.roadGroup = new THREE.Group();
    this.roadGroup.name = 'road';

    const palette = levelData.palette;

    for (let row = 0; row < levelData.rows; row++) {
      for (let col = 0; col < ROAD_WIDTH; col++) {
        const tile = levelData.tiles[row][col];
        if (!tile.floor) continue; // gap, no geometry

        // World position
        const x = (col - (ROAD_WIDTH - 1) / 2) * TILE_SIZE;
        const z = -row * TILE_SIZE;
        const surfaceY = tile.height * HEIGHT_UNIT;

        // Build floor block
        this._buildFloorBlock(x, z, surfaceY, tile, palette);

        // Build wall (top block) if present
        if (tile.full_height) {
          this._buildWallBlock(x, z, surfaceY, WALL_HEIGHT, palette, tile.tunnel);
        } else if (tile.half_height) {
          this._buildWallBlock(x, z, surfaceY, HALF_WALL_HEIGHT, palette, tile.tunnel);
        }

        // Build tunnel enclosure if flagged
        if (tile.tunnel && !tile.full_height && !tile.half_height) {
          this._buildTunnel(x, z, surfaceY, palette);
        }
      }
    }

    return this.roadGroup;
  }

  /**
   * Build a floor (bottom) block at the given position.
   */
  _buildFloorBlock(x, z, surfaceY, tile, palette) {
    const colorIdx = tile.bottom_color;
    if (colorIdx <= 0) return;

    // Block dimensions
    const blockDepth = surfaceY + BLOCK_HEIGHT; // from below ground to surface
    const height = Math.max(BLOCK_HEIGHT, blockDepth);

    const geometry = new THREE.BoxGeometry(TILE_SIZE, height, TILE_SIZE);

    // Get face colors from palette
    const topColor = this._paletteToColor(palette, colorIdx);         // index 1-15
    const frontColor = this._paletteToColor(palette, colorIdx + 15);  // index 16-30
    const rightColor = this._paletteToColor(palette, colorIdx + 30);  // index 31-45
    const leftColor = this._paletteToColor(palette, colorIdx + 45);   // index 46-60
    const bottomColor = new THREE.Color(0x000000);

    // Apply per-face vertex colors
    this._setFaceColors(geometry, {
      right: rightColor,     // +X
      left: leftColor,       // -X
      top: topColor,         // +Y
      bottom: bottomColor,   // -Y
      back: frontColor,      // +Z (back of block, but we also color it)
      front: frontColor,     // -Z (front, facing camera)
    });

    const material = new THREE.MeshBasicMaterial({ vertexColors: true });
    const mesh = new THREE.Mesh(geometry, material);

    // Position: center of block
    mesh.position.set(x, surfaceY / 2 - BLOCK_HEIGHT / 2 + height / 2, z);
    // Adjust so top of block aligns with surfaceY
    mesh.position.y = surfaceY - height / 2;

    // Store tile info for collision reference
    mesh.userData = { type: 'floor', row: Math.round(z / TILE_SIZE), col: Math.round((x / TILE_SIZE) + 3), tile };

    this.roadGroup.add(mesh);
  }

  /**
   * Build a wall (top block) above the floor surface.
   */
  _buildWallBlock(x, z, surfaceY, wallH, palette, isTunnel) {
    const geometry = new THREE.BoxGeometry(TILE_SIZE, wallH, TILE_SIZE);

    const topColor = this._paletteToColor(palette, 61);
    const frontColor = this._paletteToColor(palette, 62);
    const rightColor = this._paletteToColor(palette, 63);
    const leftColor = this._paletteToColor(palette, 64);
    const insideColor = isTunnel ? this._paletteToColor(palette, 65) : new THREE.Color(0x000000);

    this._setFaceColors(geometry, {
      right: rightColor,
      left: leftColor,
      top: topColor,
      bottom: insideColor,
      back: frontColor,
      front: frontColor,
    });

    const material = new THREE.MeshBasicMaterial({ vertexColors: true });
    const mesh = new THREE.Mesh(geometry, material);
    mesh.position.set(x, surfaceY + wallH / 2, z);
    mesh.userData = { type: 'wall' };

    this.roadGroup.add(mesh);
  }

  /**
   * Build a tunnel enclosure (pipe) over the road.
   */
  _buildTunnel(x, z, surfaceY, palette) {
    // Tunnel ceiling
    const ceilGeom = new THREE.BoxGeometry(TILE_SIZE, BLOCK_HEIGHT, TILE_SIZE);
    const ceilColor = this._paletteToColor(palette, 68); // pipe top
    const pipeInside = this._paletteToColor(palette, 67); // pipe inside

    this._setFaceColors(ceilGeom, {
      right: ceilColor,
      left: ceilColor,
      top: ceilColor,
      bottom: pipeInside,
      back: ceilColor,
      front: ceilColor,
    });

    const ceilMat = new THREE.MeshBasicMaterial({ vertexColors: true });
    const ceilMesh = new THREE.Mesh(ceilGeom, ceilMat);
    ceilMesh.position.set(x, surfaceY + TUNNEL_HEIGHT, z);
    ceilMesh.userData = { type: 'tunnel_ceil' };
    this.roadGroup.add(ceilMesh);

    // Tunnel side walls (left and right pillars)
    const sideH = TUNNEL_HEIGHT;
    const sideGeom = new THREE.BoxGeometry(BLOCK_HEIGHT, sideH, TILE_SIZE);
    const sideColor = this._paletteToColor(palette, 70); // pipe side

    // Left pillar
    this._setFaceColors(sideGeom, {
      right: pipeInside,
      left: sideColor,
      top: ceilColor,
      bottom: new THREE.Color(0),
      back: sideColor,
      front: sideColor,
    });
    const leftMat = new THREE.MeshBasicMaterial({ vertexColors: true });
    const leftPillar = new THREE.Mesh(sideGeom.clone(), leftMat);
    leftPillar.position.set(x - TILE_SIZE / 2 + BLOCK_HEIGHT / 2, surfaceY + sideH / 2, z);
    this.roadGroup.add(leftPillar);

    // Right pillar
    const rightGeom = sideGeom.clone();
    this._setFaceColors(rightGeom, {
      right: sideColor,
      left: pipeInside,
      top: ceilColor,
      bottom: new THREE.Color(0),
      back: sideColor,
      front: sideColor,
    });
    const rightMat = new THREE.MeshBasicMaterial({ vertexColors: true });
    const rightPillar = new THREE.Mesh(rightGeom, rightMat);
    rightPillar.position.set(x + TILE_SIZE / 2 - BLOCK_HEIGHT / 2, surfaceY + sideH / 2, z);
    this.roadGroup.add(rightPillar);
  }

  /**
   * Convert a palette entry [R, G, B] (0-255) to a THREE.Color.
   */
  _paletteToColor(palette, index) {
    const rgb = palette[index];
    if (!rgb) return new THREE.Color(0x000000);
    return new THREE.Color(rgb[0] / 255, rgb[1] / 255, rgb[2] / 255);
  }

  /**
   * Set per-face vertex colors on a BoxGeometry.
   * Faces object: { right, left, top, bottom, back, front } — each a THREE.Color
   *
   * BoxGeometry vertex layout (4 verts per face, 24 total):
   *   Group 0 (verts 0-3):   +X (right)
   *   Group 1 (verts 4-7):   -X (left)
   *   Group 2 (verts 8-11):  +Y (top)
   *   Group 3 (verts 12-15): -Y (bottom)
   *   Group 4 (verts 16-19): +Z (back)
   *   Group 5 (verts 20-23): -Z (front)
   */
  _setFaceColors(geometry, faces) {
    const count = geometry.attributes.position.count; // 24
    const colors = new Float32Array(count * 3);

    const faceOrder = [faces.right, faces.left, faces.top, faces.bottom, faces.back, faces.front];

    for (let faceIdx = 0; faceIdx < 6; faceIdx++) {
      const color = faceOrder[faceIdx];
      const startVert = faceIdx * 4;
      for (let v = 0; v < 4; v++) {
        const i = (startVert + v) * 3;
        colors[i] = color.r;
        colors[i + 1] = color.g;
        colors[i + 2] = color.b;
      }
    }

    geometry.setAttribute('color', new THREE.BufferAttribute(colors, 3));
  }

  /**
   * Dispose of all road geometry.
   */
  dispose() {
    if (this.roadGroup) {
      this.roadGroup.traverse((child) => {
        if (child.geometry) child.geometry.dispose();
        if (child.material) child.material.dispose();
      });
      if (this.roadGroup.parent) {
        this.roadGroup.parent.remove(this.roadGroup);
      }
      this.roadGroup = null;
    }
    this.materials.clear();
  }
}
