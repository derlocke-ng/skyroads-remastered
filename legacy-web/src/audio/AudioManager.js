/**
 * Audio manager using Web Audio API.
 * Handles sound effects and background music.
 * Original SkyRoads has 5 SFX + 9 OPL2 music tracks.
 */
export class AudioManager {
  constructor() {
    this.ctx = null; // AudioContext, created on first user interaction
    this.buffers = {}; // name -> AudioBuffer
    this.musicSource = null;
    this.musicGain = null;
    this.sfxGain = null;
    this.musicVolume = 0.5;
    this.sfxVolume = 0.7;
    this.initialized = false;
  }

  /** Initialize audio context (must be called from user gesture) */
  init() {
    if (this.initialized) return;
    this.ctx = new (window.AudioContext || window.webkitAudioContext)();
    this.musicGain = this.ctx.createGain();
    this.musicGain.gain.value = this.musicVolume;
    this.musicGain.connect(this.ctx.destination);
    this.sfxGain = this.ctx.createGain();
    this.sfxGain.gain.value = this.sfxVolume;
    this.sfxGain.connect(this.ctx.destination);
    this.initialized = true;
  }

  /** Load a WAV file and store it by name */
  async loadSound(name, url) {
    if (!this.ctx) this.init();
    try {
      const response = await fetch(url);
      const arrayBuffer = await response.arrayBuffer();
      const audioBuffer = await this.ctx.decodeAudioData(arrayBuffer);
      this.buffers[name] = audioBuffer;
    } catch (e) {
      console.warn(`Failed to load sound "${name}" from ${url}:`, e);
    }
  }

  /** Load all game sound effects */
  async loadAllSFX() {
    const sfxFiles = {
      engine: 'assets/sounds/engine.wav',
      jump: 'assets/sounds/jump.wav',
      crash: 'assets/sounds/crash.wav',
      land: 'assets/sounds/land.wav',
      fuel_warning: 'assets/sounds/fuel_warning.wav',
    };
    const promises = Object.entries(sfxFiles).map(([name, url]) =>
      this.loadSound(name, url)
    );
    await Promise.allSettled(promises);
  }

  /** Play a one-shot sound effect */
  playSFX(name) {
    if (!this.ctx || !this.buffers[name]) return;
    if (this.ctx.state === 'suspended') this.ctx.resume();
    const source = this.ctx.createBufferSource();
    source.buffer = this.buffers[name];
    source.connect(this.sfxGain);
    source.start(0);
    return source;
  }

  /** Play background music (loops) */
  playMusic(name) {
    this.stopMusic();
    if (!this.ctx || !this.buffers[name]) return;
    if (this.ctx.state === 'suspended') this.ctx.resume();
    this.musicSource = this.ctx.createBufferSource();
    this.musicSource.buffer = this.buffers[name];
    this.musicSource.loop = true;
    this.musicSource.connect(this.musicGain);
    this.musicSource.start(0);
  }

  /** Stop current music */
  stopMusic() {
    if (this.musicSource) {
      try { this.musicSource.stop(); } catch (e) { /* ignore */ }
      this.musicSource = null;
    }
  }

  setMusicVolume(v) {
    this.musicVolume = v;
    if (this.musicGain) this.musicGain.gain.value = v;
  }

  setSFXVolume(v) {
    this.sfxVolume = v;
    if (this.sfxGain) this.sfxGain.gain.value = v;
  }

  /** Resume audio context after user gesture */
  resume() {
    if (this.ctx && this.ctx.state === 'suspended') {
      this.ctx.resume();
    }
  }
}
