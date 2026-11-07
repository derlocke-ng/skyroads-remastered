/**
 * Settings State.
 * Displays the original settings screen from SETMENU.LZS.
 * Escape returns to main menu.
 */
export class SettingsState {
  constructor(game) {
    this.game = game;
  }

  enter() {
    this.game.renderer.clearScene();
    this.game.renderer.setBackground(null);
  }

  update(dt) {
    if (this.game.input.escape) {
      this.game.setState('menu');
    }
  }

  renderHUD() {
    this.game.hud.drawSettings();
  }

  exit() {}
}
