#pragma once
// Music and sound effects: 4 voices mixed on the one sound pin.
// The pin (TIM2 channel 2) switches 93,750 times a second, how long it stays on is the sound. TIM1 lets DMA channel 5 hand it a new
// value 16,000 times a second. The 1 ms interrupt makes 16 values ahead. Silence is 0, so the pin rests low (the buzzer needs that),
// and all voices together stay at 255 of 512: half on at most.
// This takes the place of the CHGame library audio, which plays one note at a time: do not call audio:: anywhere.
//
// The songs lie on the card in pieces of 32 bytes (tools/songs.py makes them from Assets/Music/tunes.txt), 2 pieces are in RAM.
// 0-127: wait n + 1 sixteenths. 128 | voice << 5 | instrument, then a note number (instrument 0: off, no note). It goes round for ever.
enum : uint8_t { ThemeMenu, ThemeGame, ThemeScene1, ThemeBattle1, ThemeScene2, ThemeBattle2, ThemeScene3, ThemeBattle3, ThemeScene4, ThemeBattle4, ThemeWin, ThemeLose };
enum : uint8_t { Plain, Vibrato, Kick, Noise };
#include "instruments.h"
struct AWVoice { uint16_t phase, step; uint8_t volume, instrument, note, age; };
static struct {
  AWVoice voices[4];
  uint16_t wait, tempo;   // in quarter ms, tempo: one sixteenth
  uint16_t noise;
  uint16_t first;         // the song: its first piece
  uint8_t pieces, next;   // how many, the one to load next
  uint8_t loaded;         // bytes put into the ring, only the game counts it
  uint8_t read;           // bytes read from it, only the interrupt counts it
  uint8_t theme, tick;    // theme + 1
  uint8_t effect, effectLeft;   // the place in effects + 1, ms left of this note
  uint16_t effectPhase;
  bool on;
  uint8_t ring[64];
} music;

static inline void inOrder() { asm volatile("" : : : "memory"); }   // the interrupt sees what stands above first

static __attribute__((noinline)) uint16_t noteStep(int note) {   // what the 16-bit phase gains per value
  static const uint16_t top[12] = { 17146, 18166, 19246, 20390, 21602, 22887, 24248, 25690, 27217, 28836, 30550, 32367 };
  return top[note % 12] >> (9 - note / 12);
}
static void readScore() {
  while (music.wait < 4) {
    if (uint8_t(music.loaded - music.read) < 2) return;   // the card is late: hold the notes
    uint8_t b = music.ring[music.read++ & 63];
    if (b < 128) { music.wait += (b + 1) * music.tempo; continue; }
    AWVoice &v = music.voices[b >> 5 & 3];
    v.instrument = b & 31;
    v.volume = instruments[v.instrument].volume;
    v.age = 0;
    if (v.instrument) { v.note = music.ring[music.read++ & 63]; v.step = noteStep(v.note); }
  }
  music.wait -= 4;
}
static void shapeVoices() {   // every 8 ms: volume, chords, vibrato, the kick falls
  for (AWVoice &v : music.voices) {
    const AWInstrument &s = instruments[v.instrument];
    if (v.volume > s.sustain) v.volume = v.volume > s.sustain + s.decay ? v.volume - s.decay : s.sustain;
    uint8_t a = v.age;
    v.age = a < 255 ? a + 1 : 248;
    if (s.chord) { uint8_t k = (a >> 1) % 3; v.step = noteStep(v.note + (k == 0 ? 0 : k == 1 ? s.chord >> 4 : s.chord & 15)); }
    if (s.kind == Vibrato && a > 24) { uint16_t base = noteStep(v.note); uint8_t t = a & 15; v.step = base + (int16_t)(base >> 9) * (int8_t)((t < 8 ? t : 15 - t) - 4); }
    if (s.kind == Kick) v.step -= v.step >> 2;
  }
}

// The effects of the FX game: a note number (0 ends it) and its length in 15 ms. They take the place of voice 1 meanwhile.
enum : uint8_t { SoundConfirm, SoundBack, SoundHit, SoundDestroyed, SoundThump, SoundCaptured };
static const uint8_t effects[] = {
  76, 1, 81, 1, 0,                   // 0 confirm
  69, 1, 64, 1, 0,                   // 5 back
  72, 1, 67, 1, 62, 1, 59, 1, 0,     // 10 hit
  69, 4, 65, 4, 62, 4, 59, 8, 0,     // 19 destroyed
  59, 2, 0,                          // 28 thump
  74, 2, 78, 2, 81, 4, 0,            // 31 captured
};
#define effects tables.effects
static void playSound(uint8_t s) {
  static const uint8_t at[] = { 0, 5, 10, 19, 28, 31 };
  music.effect = 0;
  inOrder();
  music.effectLeft = 0;
  inOrder();
  music.effect = at[s] + 1;
}

static void mixMs(uint8_t *out) {   // the next ms: 16 values
  if (music.on) { readScore(); if (!(music.tick++ & 7)) shapeVoices(); }
  for (int i = 0; i < 16; i++) out[i] = 0;
  uint8_t *end = out + 16;
  const int all = Levels - quiet[0], loud = all * (Levels - quiet[1]);   // of 25. At 0 the music runs on silently
  for (AWVoice &v : music.voices) {
    uint32_t volume = (v.volume * loud + Levels * Levels - 1) / (Levels * Levels);   // rounded up: a low level leaves no quiet instrument out
    if (!volume || (music.effect && &v == music.voices + 1)) continue;
    uint32_t p = v.phase, step = v.step, width = instruments[v.instrument].width << 8;
    uint8_t *o = out;
    if (instruments[v.instrument].kind == Noise) {
      uint32_t n = music.noise;
      do { p += step; if (p >> 16) { p &= 0xFFFF; n = n >> 1 ^ (n & 1 ? 0xB400 : 0); } if (n & 1) *o += volume; } while (++o != end);
      music.noise = n;
    } else do { p = (p + step) & 0xFFFF; if (p < width) *o += volume; } while (++o != end);
    v.phase = p;
  }
  if (uint8_t e = music.effect) {
    if (!music.effectLeft) music.effectLeft = effects[e] * 15;
    uint16_t step = noteStep(effects[e - 1]), p = music.effectPhase;
    const int beep = 45 * all * (Levels - quiet[e < 10 ? 3 : 2]) / (Levels * Levels);   // the first 10 numbers are the menus' two beeps
    for (uint8_t *o = out; o != end; o++) { p += step; if (p >> 15) *o += beep; }
    music.effectPhase = p;
    if (!--music.effectLeft) music.effect = effects[e + 1] ? e + 2 : 0;
  }
}

static void loadSong() {   // the next piece of the song from the card
  int n = music.first + music.next;
  memcpy(music.ring + (music.loaded & 32), cardBlock(MusicBlock + (n >> 4)) + (n & 15) * 32, 32);
  inOrder();
  music.loaded += 32;
  if (++music.next == music.pieces) music.next = 0;
}
// Once per picture, before it is sent: about one read a second. A picture with many reads leaves it to the next one, while it can.
static void musicWork() {
  uint8_t left = music.loaded - music.read;
  if (music.theme && left <= 32 && (pictureReads < 4 || left < 24)) loadSong();
}
// Does nothing if that theme already plays.
static void playTheme(int theme) {
  if (music.theme == theme + 1) return;
  music.on = false;
  inOrder();
  music.theme = theme + 1;
  cardSeek(musicThemes + theme * 5);   // first piece, pieces, tempo
  music.first = cardByte(); music.first |= cardByte() << 8;
  music.pieces = cardByte();
  music.tempo = cardByte(); music.tempo |= cardByte() << 8;
  memset(music.voices, 0, sizeof music.voices);
  music.loaded = music.read = music.next = 0;
  music.wait = 0;
  music.tick = 0;
  music.noise = 1;
  loadSong();
  loadSong();
  inOrder();
  music.on = true;
}

#ifdef CHSIM
// The simulator: 20 ms of sound per picture, for the play window (command Z). AWSOUND=file keeps the songs without the effects, for tests.
static uint8_t heard[320];
void sim_out(const uint8_t *p, uint32_t n);
static void soundPicture() {
  static FILE *f = getenv("AWSOUND") ? fopen(getenv("AWSOUND"), "wb") : nullptr;
  if (f) music.effect = 0;
  for (uint8_t i = 0; i < 20; i++) mixMs(heard + i * 16);
  if (f) { fwrite(heard, 1, sizeof heard, f); fflush(f); }
}
static void soundBegin() {}
#elif defined(ARDUINO_CHGAME_REV1)
static uint8_t pinRing[32];   // 2 ms: DMA reads one half while the interrupt fills the other
extern "C" void osSystickHandler() { mixMs(pinRing + (DMA1_Channel5->CNTR > 16 ? 16 : 0)); }   // CNTR: values to go. More than 16: the first half plays
static void soundBegin() {
  RCC->APB2PCENR |= RCC_APB2Periph_AFIO | RCC_APB2Periph_GPIOA | RCC_APB2Periph_TIM1;
  RCC->APB1PCENR |= RCC_APB1Periph_TIM2;
  RCC->AHBPCENR |= RCC_AHBPeriph_DMA1;
  GPIOA->BCR = 1u << 1;                       // PA1 rests low
  AFIO->PCFR1 = AFIO->PCFR1 & ~(7u << 18);    // TIM2 channel 2 on PA1
  TIM2->PSC = 0;
  TIM2->ATRLR = 511;
  TIM2->CH2CVR = 0;
  TIM2->CHCTLR1 = 0x6800;                     // PWM 1, preloaded
  TIM2->BDTR = 0x8000;
  TIM2->CCER = 0x10;                          // channel 2 alone
  TIM2->SWEVGR = 1;
  TIM2->CTLR1 = 0x81;
  GPIOA->CFGLR = (GPIOA->CFGLR & ~(15u << 4)) | (11u << 4);
  DMA1_Channel5->PADDR = (uint32_t)&TIM2->CH2CVR;
  DMA1_Channel5->MADDR = (uint32_t)pinRing;
  DMA1_Channel5->CNTR = 32;
  DMA1_Channel5->CFGR = 0x01B1;               // bytes to half words, memory to the pin, round and round
  // The first period is as long as it takes for the halves to change in the middle between two interrupts: a late one then still finds its half.
  TIM1->PSC = 0;
  TIM1->CTLR1 = 0x80;
  TIM1->ATRLR = (72000 - (uint32_t)SysTick->CNT) % 48000 + 100;
  TIM1->SWEVGR = 1;
  TIM1->ATRLR = 2999;                         // from the second period on: 16,000 a second
  TIM1->DMAINTENR = 0x0100;                   // each update asks for the next value
  TIM1->CTLR1 = 0x81;
}
#else
static void soundBegin() {}   // ponytail: Rev0 stays silent, its sound pin is on TIM1. The port is built for Rev1.
#endif
