/**
 * SkyRoads Remake - Entry Point
 * 1:1 remake of SkyRoads (1993) by BlueMoon Software
 * Built with Three.js + Vite
 */
import { Game } from './engine/Game.js';

// Wait for DOM to be ready
document.addEventListener('DOMContentLoaded', () => {
  const container = document.getElementById('game-container');
  if (!container) {
    console.error('Game container not found');
    return;
  }

  const game = new Game(container);
  game.start().catch((err) => {
    console.error('Failed to start game:', err);
    const loadingEl = document.getElementById('loading');
    if (loadingEl) {
      loadingEl.textContent = 'Failed to start. Check console for errors.';
      loadingEl.style.color = '#ff4444';
    }
  });

  // Expose game instance for debugging
  window.__skyroads = game;
});
