/**
 * Help State.
 * Shows the 3 original help pages extracted from HELPMENU.LZS.
 * Navigate with Left/Right arrows, Escape to return.
 */
export class HelpState {
  constructor(game) {
    this.game = game;
    this.pageIndex = 0;
  }

  enter() {
    this.pageIndex = 0;
    this.game.renderer.clearScene();
    this.game.renderer.setBackground(null);
  }

  update(dt) {
    const input = this.game.input;

    if (input.isPressed('ArrowRight') || input.isPressed('ArrowDown')) {
      this.pageIndex = Math.min(2, this.pageIndex + 1);
    }
    if (input.isPressed('ArrowLeft') || input.isPressed('ArrowUp')) {
      this.pageIndex = Math.max(0, this.pageIndex - 1);
    }
    if (input.escape) {
      this.game.setState('menu');
    }
  }

  renderHUD() {
    this.game.hud.drawHelpPage(this.pageIndex);
  }

  exit() {}
}
