/**
 * HUD (Heads-Up Display) renderer.
 * Draws all 2D overlays onto the Canvas2D surface in 320×200 space.
 *
 * Uses original extracted game images for:
 *   - Dashboard background (320×71, placed at Y=129)
 *   - 34 speedometer needle sprites at per-state screen positions
 *   - 10 fuel gauge sprites at per-state screen positions
 *   - 10 oxygen gauge sprites at per-state screen positions
 *   - Main menu: intro background + title banner + selection frame overlay + runtime text
 *   - Go Menu: background (all text pre-baked) + cursor sprite
 *   - 3 help pages (320×200 each)
 *   - Settings background (320×200)
 *   - Ship/car sprite frames (2D sprite, like original)
 */
import {
  ORIGINAL_WIDTH, ORIGINAL_HEIGHT, DASHBOARD_Y,
  SPEEDOMETER_POSITIONS, GAUGE_POSITIONS,
  NEEDLE_POS, FUEL_POS, OXY_POS,
  CAR_TOTAL_FRAMES, CAR_CENTER_FRAME, CAR_SCREEN_X, CAR_SCREEN_Y,
} from '../data/Constants.js';

export class HUD {
  constructor(hudCtx) {
    this.ctx = hudCtx;
    this.images = {};
    this.imagesLoaded = false;
  }

  /**
   * Load all HUD and menu images.
   */
  async loadImages() {
    const imagesToLoad = {
      // Dashboard background
      dashboard: 'assets/dashboard/dashboard_img0.png',

      // Main menu components (composited at runtime, like original game)
      menu_bg: 'assets/intro/intro_img0.png',           // 320x200 space background
      menu_title: 'assets/intro/intro_img2.png',         // 320x54 title banner
      menu_frame: 'assets/menus/mainmenu_overlay_rgba.png', // 68x57 RGBA selection frame

      // Go menu (level select) - background has ALL text pre-baked
      gomenu_bg: 'assets/menus/gomenu_img0.png',
      gomenu_cursor: 'assets/menus/gomenu_img1.png',     // 6x5 cursor

      // Help pages
      help_page0: 'assets/menus/helpmenu_img0.png',
      help_page1: 'assets/menus/helpmenu_img1.png',
      help_page2: 'assets/menus/helpmenu_img2.png',

      // Settings
      settings_bg: 'assets/menus/setmenu_img0.png',
    };

    // 34 speed needle sprites
    for (let i = 0; i < SPEEDOMETER_POSITIONS; i++) {
      const idx = String(i).padStart(2, '0');
      imagesToLoad[`needle_${idx}`] = `assets/dashboard/speed_needle_${idx}.png`;
    }

    // 10 fuel gauge sprites
    for (let i = 0; i < GAUGE_POSITIONS; i++) {
      const idx = String(i).padStart(2, '0');
      imagesToLoad[`fuel_${idx}`] = `assets/dashboard/fuel_gauge_${idx}.png`;
    }

    // 10 oxygen gauge sprites
    for (let i = 0; i < GAUGE_POSITIONS; i++) {
      const idx = String(i).padStart(2, '0');
      imagesToLoad[`oxy_${idx}`] = `assets/dashboard/oxy_gauge_${idx}.png`;
    }

    // Car sprite frames (81 total)
    for (let i = 0; i < CAR_TOTAL_FRAMES; i++) {
      const idx = String(i).padStart(2, '0');
      imagesToLoad[`car_${idx}`] = `assets/cars/car_frame_${idx}.png`;
    }

    const promises = Object.entries(imagesToLoad).map(([name, url]) =>
      this._loadImage(url).then(img => { this.images[name] = img; })
    );
    await Promise.allSettled(promises);
    this.imagesLoaded = true;
    console.log(`HUD: loaded ${Object.keys(this.images).filter(k => this.images[k]).length} images`);
  }

  _loadImage(url) {
    return new Promise((resolve) => {
      const img = new Image();
      img.onload = () => resolve(img);
      img.onerror = () => resolve(null);
      img.src = url;
    });
  }

  // --- GAMEPLAY HUD ---

  /**
   * Draw the dashboard background + gauges.
   * speedIndex: 0-33, fuelIndex: 0-9, oxyIndex: 0-9
   */
  drawDashboard(speedIndex, fuelIndex, oxyIndex) {
    const ctx = this.ctx;

    // Dashboard background at Y=129
    const dashImg = this.images.dashboard;
    if (dashImg) {
      ctx.drawImage(dashImg, 0, DASHBOARD_Y);
    } else {
      ctx.fillStyle = '#1a1a2e';
      ctx.fillRect(0, DASHBOARD_Y, ORIGINAL_WIDTH, ORIGINAL_HEIGHT - DASHBOARD_Y);
    }

    // Speed needle - drawn at its per-state VGA screen position
    const ni = Math.max(0, Math.min(33, speedIndex));
    const needleKey = `needle_${String(ni).padStart(2, '0')}`;
    const needleImg = this.images[needleKey];
    if (needleImg) {
      const [nx, ny] = NEEDLE_POS[ni];
      ctx.drawImage(needleImg, nx, ny);
    }

    // Fuel gauge - drawn at its per-state VGA screen position
    const fi = Math.max(0, Math.min(9, fuelIndex));
    const fuelKey = `fuel_${String(fi).padStart(2, '0')}`;
    const fuelImg = this.images[fuelKey];
    if (fuelImg) {
      const [fx, fy] = FUEL_POS[fi];
      ctx.drawImage(fuelImg, fx, fy);
    }

    // Oxygen gauge - drawn at its per-state VGA screen position
    const oi = Math.max(0, Math.min(9, oxyIndex));
    const oxyKey = `oxy_${String(oi).padStart(2, '0')}`;
    const oxyImg = this.images[oxyKey];
    if (oxyImg) {
      const [ox, oy] = OXY_POS[oi];
      ctx.drawImage(oxyImg, ox, oy);
    }
  }

  /**
   * Draw the ship/car sprite at its screen position.
   * Uses 2D sprites like the original game.
   * frameIndex: which car frame to display (default: center forward)
   */
  drawShip(frameIndex) {
    const ctx = this.ctx;
    const idx = frameIndex ?? CAR_CENTER_FRAME;
    const key = `car_${String(idx).padStart(2, '0')}`;
    const carImg = this.images[key];
    if (carImg) {
      // Draw centered at the car screen position
      const dx = CAR_SCREEN_X - Math.floor(carImg.width / 2);
      const dy = CAR_SCREEN_Y - Math.floor(carImg.height / 2);
      ctx.drawImage(carImg, dx, dy);
    }
  }

  /**
   * Draw an overlay message (death, win, pause).
   */
  drawOverlay(text, subtext) {
    const ctx = this.ctx;

    ctx.fillStyle = 'rgba(0, 0, 0, 0.6)';
    ctx.fillRect(0, 0, ORIGINAL_WIDTH, DASHBOARD_Y);

    ctx.font = 'bold 16px monospace';
    ctx.fillStyle = '#ffffff';
    ctx.textAlign = 'center';
    ctx.textBaseline = 'middle';
    ctx.fillText(text, ORIGINAL_WIDTH / 2, 50);

    if (subtext) {
      ctx.font = '8px monospace';
      ctx.fillStyle = '#aaaaaa';
      ctx.fillText(subtext, ORIGINAL_WIDTH / 2, 75);
    }
  }

  // --- MAIN MENU ---

  /**
   * Main menu rendering - matches original SkyRoads:
   * 1. Draw space background (INTRO image 0, 320x200)
   * 2. Draw title banner (INTRO image 2, 320x54) at Y=0
   * 3. Draw selection frame (MAINMENU overlay, 68x57 RGBA) at position for selected item
   * 4. Draw menu text labels at runtime (original game renders text, not stored in images)
   *
   * Frame X=127, Y positions: START=77, DEMO=97, SETUP=117, HELP=137, EXIT=157
   * Frame spacing: 20px per item
   */

  // Frame position constants (from VGA screen analysis)
  static FRAME_X = 127;
  static FRAME_START_Y = 77;
  static FRAME_SPACING = 20;
  static MENU_LABELS = ['START', 'DEMO', 'SETUP', 'HELP', 'EXIT'];

  drawMainMenu(selectedIndex) {
    const ctx = this.ctx;
    ctx.clearRect(0, 0, ORIGINAL_WIDTH, ORIGINAL_HEIGHT);

    // 1. Background - space scene with planet
    const bgImg = this.images.menu_bg;
    if (bgImg) {
      ctx.drawImage(bgImg, 0, 0);
    } else {
      ctx.fillStyle = '#0a0a20';
      ctx.fillRect(0, 0, ORIGINAL_WIDTH, ORIGINAL_HEIGHT);
    }

    // 2. Title banner - "SKYROADS" text overlay at top
    const titleImg = this.images.menu_title;
    if (titleImg) {
      ctx.drawImage(titleImg, 0, 0);
    }

    // 3. Selection frame - 68x57 RGBA overlay at the selected item's position
    const frameImg = this.images.menu_frame;
    if (frameImg) {
      const frameY = HUD.FRAME_START_Y + selectedIndex * HUD.FRAME_SPACING;
      ctx.drawImage(frameImg, HUD.FRAME_X, frameY);
    }

    // 4. Menu text labels - rendered at runtime by the game engine
    this._drawMenuText(selectedIndex);
  }

  /**
   * Draw the five menu text labels (START, DEMO, SETUP, HELP, EXIT).
   * Text is horizontally centered within the frame area (68px wide at X=127).
   * Text Y is centered within each 20px slot.
   */
  _drawMenuText(selectedIndex) {
    const ctx = this.ctx;
    const centerX = HUD.FRAME_X + 34; // center of 68px frame

    ctx.textAlign = 'center';
    ctx.textBaseline = 'middle';

    for (let i = 0; i < HUD.MENU_LABELS.length; i++) {
      const textY = HUD.FRAME_START_Y + i * HUD.FRAME_SPACING + 10; // center of 20px slot

      if (i === selectedIndex) {
        ctx.font = 'bold 9px monospace';
        ctx.fillStyle = '#ffcc00'; // gold - matches frame color
      } else {
        ctx.font = '8px monospace';
        ctx.fillStyle = '#8899bb'; // muted blue-gray
      }
      ctx.fillText(HUD.MENU_LABELS[i], centerX, textY);
    }
  }

  // --- LEVEL SELECT (GO MENU) ---

  /**
   * Go Menu rendering - matches original SkyRoads:
   * The background image (gomenu_img0) has ALL text, world names, road labels,
   * and decorative borders pre-baked. No runtime text rendering needed.
   * Only the cursor sprite (6x5) is drawn at the selected position.
   *
   * Layout: 2 columns of 5 worlds, each with 3 road slots in green bordered boxes.
   * Left column: worlds 0-4 (X=8-108), Right column: worlds 5-9 (X=168-268)
   * Box Y positions: 12, 51, 90, 129, 168 (39px spacing)
   * Each box has 3 road sections: Y offsets +2, +11, +20 from box top
   * Cursor placed just left of the box border.
   */

  // Go Menu cursor position constants (from pixel analysis of gomenu_img0)
  static GOMENU_BOX_START_Y = 12;
  static GOMENU_BOX_SPACING = 39;
  static GOMENU_ROAD_OFFSETS = [2, 11, 20];
  static GOMENU_LEFT_CURSOR_X = 2;
  static GOMENU_RIGHT_CURSOR_X = 162;

  drawLevelSelect(selectedWorld, selectedRoad) {
    const ctx = this.ctx;
    ctx.clearRect(0, 0, ORIGINAL_WIDTH, ORIGINAL_HEIGHT);

    // Background - has ALL world names, road labels, borders pre-baked
    const bgImg = this.images.gomenu_bg;
    if (bgImg) {
      ctx.drawImage(bgImg, 0, 0);
    } else {
      ctx.fillStyle = '#0a0a20';
      ctx.fillRect(0, 0, ORIGINAL_WIDTH, ORIGINAL_HEIGHT);
    }

    // Cursor - 6x5 sprite placed at the selected world/road position
    const cursorImg = this.images.gomenu_cursor;
    if (cursorImg) {
      const row = selectedWorld % 5;
      const isRightCol = selectedWorld >= 5;

      const cursorX = isRightCol ? HUD.GOMENU_RIGHT_CURSOR_X : HUD.GOMENU_LEFT_CURSOR_X;
      const boxTopY = HUD.GOMENU_BOX_START_Y + row * HUD.GOMENU_BOX_SPACING;
      const cursorY = boxTopY + HUD.GOMENU_ROAD_OFFSETS[selectedRoad];

      ctx.drawImage(cursorImg, cursorX, cursorY);
    }
  }

  // --- HELP PAGES ---

  drawHelpPage(pageIndex) {
    const ctx = this.ctx;
    ctx.clearRect(0, 0, ORIGINAL_WIDTH, ORIGINAL_HEIGHT);

    const pageImg = this.images[`help_page${pageIndex}`];
    if (pageImg) {
      ctx.drawImage(pageImg, 0, 0);
    }
  }

  // --- SETTINGS ---

  drawSettings() {
    const ctx = this.ctx;
    ctx.clearRect(0, 0, ORIGINAL_WIDTH, ORIGINAL_HEIGHT);

    const bgImg = this.images.settings_bg;
    if (bgImg) {
      ctx.drawImage(bgImg, 0, 0);
    }
  }
}
