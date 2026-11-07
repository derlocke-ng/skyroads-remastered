/**
 * Main Menu State.
 * Displays the original SkyRoads title screen (space scene with planet).
 * Menu items: START, DEMO, SETUP, HELP, EXIT
 * Uses pre-composited extracted menu state images from the original game.
 *
 * Demo mode: plays back the demo recording (DEMO.REC) when idle,
 * or when DEMO is selected from the menu.
 */
export class MenuState {
  constructor(game) {
    this.game = game;
    this.selectedIndex = 0;
    this.itemCount = 5; // START, DEMO, SETUP, HELP, EXIT
  }

  enter() {
    this.selectedIndex = 0;
    // Clear 3D scene — menu is purely 2D
    this.game.renderer.clearScene();
    this.game.renderer.setBackground(null);
  }

  update(dt) {
    const input = this.game.input;

    if (input.isPressed('ArrowUp')) {
      this.selectedIndex = (this.selectedIndex - 1 + this.itemCount) % this.itemCount;
    }
    if (input.isPressed('ArrowDown')) {
      this.selectedIndex = (this.selectedIndex + 1) % this.itemCount;
    }

    if (input.enter) {
      this._handleSelection();
    }
  }

  _handleSelection() {
    switch (this.selectedIndex) {
      case 0: // START
        this.game.setState('levelSelect');
        break;
      case 1: // DEMO
        // Demo plays level 0 (the demo level) — same as auto-demo
        this.game.setState('play', 0);
        break;
      case 2: // SETUP
        this.game.setState('settings');
        break;
      case 3: // HELP
        this.game.setState('help');
        break;
      case 4: // EXIT
        // In browser context, nothing to exit to
        break;
    }
  }

  renderHUD() {
    this.game.hud.drawMainMenu(this.selectedIndex);
  }

  exit() {}
}
