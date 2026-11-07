/**
 * Keyboard input handler.
 * Tracks key states for the current and previous frame.
 * Original SkyRoads controls: arrows + spacebar.
 */
export class Input {
  constructor() {
    this.keys = {};
    this.prevKeys = {};

    this._onKeyDown = this._onKeyDown.bind(this);
    this._onKeyUp = this._onKeyUp.bind(this);

    window.addEventListener('keydown', this._onKeyDown);
    window.addEventListener('keyup', this._onKeyUp);
  }

  _onKeyDown(e) {
    // Prevent default for game keys to avoid scrolling etc.
    if (['ArrowUp', 'ArrowDown', 'ArrowLeft', 'ArrowRight', 'Space',
         'Enter', 'Escape', 'KeyP'].includes(e.code)) {
      e.preventDefault();
    }
    this.keys[e.code] = true;
  }

  _onKeyUp(e) {
    this.keys[e.code] = false;
  }

  /** Call at the end of each tick to snapshot previous state */
  update() {
    this.prevKeys = { ...this.keys };
  }

  /** Key is currently held down */
  isDown(code) {
    return !!this.keys[code];
  }

  /** Key was just pressed this frame (not held from previous) */
  isPressed(code) {
    return !!this.keys[code] && !this.prevKeys[code];
  }

  /** Key was just released this frame */
  isReleased(code) {
    return !this.keys[code] && !!this.prevKeys[code];
  }

  // Convenience getters matching original SkyRoads controls
  get left() { return this.isDown('ArrowLeft'); }
  get right() { return this.isDown('ArrowRight'); }
  get accelerate() { return this.isDown('ArrowUp'); }
  get decelerate() { return this.isDown('ArrowDown'); }
  get jump() { return this.isPressed('Space'); }
  get enter() { return this.isPressed('Enter'); }
  get escape() { return this.isPressed('Escape'); }
  get pause() { return this.isPressed('KeyP'); }

  destroy() {
    window.removeEventListener('keydown', this._onKeyDown);
    window.removeEventListener('keyup', this._onKeyUp);
  }
}
