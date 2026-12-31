#pragma once
// Music and sound effects: 4 voices mixed on the one sound pin.
// The pin (TIM2 channel 2, on Rev0 TIM1 channel 2) switches 93,750 times a second, how long it stays on is the sound. The other timer lets DMA
// channel 5 hand it a new value 16,000 times a second. The 1 ms interrupt makes 16 values ahead. Silence is 0, so the pin rests low (the buzzer needs that),
// and all voices together stay at 255 of 512: half on at most.
// This takes the place of the CHGame library audio, which plays one note at a time: do not call audio:: anywhere.
//
// The songs lie on the card in pieces of 32 bytes (tools/songs.py makes them from Assets/Music/tunes.txt), 2 pieces are in RAM.
// 0-127: wait n + 1 sixteenths. 128 | voice << 5 | instrument, then a note number (instrument 0: off, no note). It goes round for ever.
enum : uint8_t { ThemeMenu, ThemeGame, ThemeScene1, ThemeBattle1, ThemeScene2, ThemeBattle2, ThemeScene3, ThemeBattle3, ThemeScene4, ThemeBattle4, ThemeWin, ThemeLose };
enum : uint8_t { Plain, Vibrato, Kick, Noise };
#include "instruments.h"
struct AWVoice { uint16_t phase, step; uint8_t volume, instrument, note, age; };
struct AWLayer { const uint8_t *first, *at; uint16_t phase, step, volume; uint8_t left; };   // at: its step, null: silent. volume in quarters
static struct {
  AWVoice voices[4];
  uint16_t wait, tempo;   // in quarter ms, tempo: one sixteenth
  uint16_t noise;
  uint16_t first;         // the song: its first piece
  uint8_t pieces, next;   // how many, the one to load next
  uint8_t loaded;         // bytes put into the ring, only the game counts it
  uint8_t read;           // bytes read from it, only the interrupt counts it
  uint8_t theme, tick;    // theme + 1
  AWLayer layers[2];      // the effect
  uint8_t steps[72];      // its place on the card: where layer 2 starts (0: none), the steps
  uint8_t sound, effectTick;   // the one in steps + 1
  bool loop;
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

// The effects (Assets/Music/effects.txt, on the card): one or two layers of steps, they take the place of voice 1 (chords) and voice 3 (drums) meanwhile.
// 6 bytes a step: wave (0 noise, else the pulse's width), note, volume, fade, slide, length, 4 ms each. 255 ends a layer.
// The order is the one in effects.txt. The first three are the menus' (their own level in the options). The weapons and the ways to move stand together (unitSounds). From SoundPlane on they go round until stopSound.
enum : uint8_t { SoundConfirm, SoundBack, SoundCursor, SoundBuy, SoundTurn, SoundHop, SoundCaptured, SoundSkill, SoundMiss, SoundHit, SoundDestroyed,
  SoundGun, SoundCannon, SoundBig, SoundRocket, SoundDrop, SoundBoom, SoundFoot, SoundDrive, SoundHeli, SoundPlane, SoundShip };
static void stopSound() { music.layers[0].at = music.layers[1].at = nullptr; }   // a loop ends at once
static void playSound(int s) {
#ifdef CHSIM
  static bool log = getenv("AWSOUNDLOG");
  if (log) fprintf(stderr, "sound %d\n", s);
#endif
  const bool loop = s >= SoundPlane;
  if (loop && music.sound == s + 1 && music.layers[0].at) return;   // it goes on
  music.layers[0].at = music.layers[1].at = nullptr;
  inOrder();
  if (music.sound != s + 1) memcpy(music.steps, cardBlock(SoundBlock + s / 7) + s % 7 * sizeof music.steps, sizeof music.steps);
  music.sound = s + 1;
  music.loop = loop;
  music.effectTick = 0;
  music.layers[0].left = music.layers[1].left = 0;
  music.layers[0].phase = music.layers[1].phase = 0;
  music.layers[0].first = music.steps + 1;
  music.layers[1].first = music.steps + music.steps[0];
  inOrder();
  if (music.steps[0]) music.layers[1].at = music.layers[1].first;
  music.layers[0].at = music.layers[0].first;
}
static void stepSound() {   // every 4 ms
  for (AWLayer &l : music.layers) {
    if (!l.at) continue;
    if (l.left) {
      l.volume = max(l.volume - (int8_t)l.at[3], 0);
      l.step += l.step * (int8_t)l.at[4] >> 8;
      if (--l.left) continue;
      l.at += 6;
    }
    if (*l.at == 255) {
      if (!music.loop) { l.at = nullptr; continue; }
      l.at = l.first;
    }
    l.step = noteStep(l.at[1]);
    l.volume = l.at[2] * 4;
    l.left = l.at[5];
  }
}

// One voice into the 16 values. width 0: noise.
static __attribute__((noinline)) void mixVoice(uint8_t *o, uint16_t &phase, uint32_t step, uint32_t volume, uint32_t width) {
  uint8_t *end = o + 16;
  uint32_t p = phase;
  if (!width) {
    uint32_t n = music.noise;
    do { p += step; if (p >> 16) { p &= 0xFFFF; n = n >> 1 ^ (n & 1 ? 0xB400 : 0); } if (n & 1) *o += volume; } while (++o != end);
    music.noise = n;
  } else do { p = (p + step) & 0xFFFF; if (p < width) *o += volume; } while (++o != end);
  phase = p;
}
static void mixMs(uint8_t *out) {   // the next ms: 16 values
  if (music.on) { readScore(); if (!(music.tick++ & 7)) shapeVoices(); }
  if (!(music.effectTick++ & 3)) stepSound();
  for (int i = 0; i < 16; i++) out[i] = 0;
  const int all = Levels - quiet[0], loud = all * (Levels - quiet[1]);   // of 25. At 0 the music runs on silently
  const uint32_t effect = all * (Levels - quiet[music.sound > SoundCursor + 1 ? 2 : 3]) * 16;   // of 400
  for (int i = 0; i < 4; i++) {
    AWVoice &v = music.voices[i];
    const AWInstrument &s = instruments[v.instrument];
    const int volume = uint32_t(v.volume * loud + Levels * Levels - 1) / (Levels * Levels);   // rounded up: a low level leaves no quiet instrument out
    if (volume && !(i & 1 && music.layers[i >> 1].at)) mixVoice(out, v.phase, v.step, volume, s.kind == Noise ? 0 : s.width << 8);
  }
  for (AWLayer &l : music.layers) if (l.at) mixVoice(out, l.phase, l.step, l.volume * effect / (Levels * Levels * 64), *l.at << 8);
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
  cardBytes((uint8_t *)&music.first, 3);   // pieces follows it
  cardBytes((uint8_t *)&music.tempo, 2);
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
  if (f) music.layers[0].at = music.layers[1].at = nullptr;
  for (uint8_t i = 0; i < 20; i++) mixMs(heard + i * 16);
  if (f) { fwrite(heard, 1, sizeof heard, f); fflush(f); }
}
static void soundBegin() {}
#else
#ifdef ARDUINO_CHGAME_REV1
#define toneTimer TIM2
#define paceTimer TIM1
#define paceInterrupt TIM1_UP_IRQHandler
#define paceNumber TIM1_UP_IRQn
#else   // the pin is on the other timer, so the two change places
#define toneTimer TIM1
#define paceTimer TIM2
#define paceInterrupt TIM2_UP_IRQHandler
#define paceNumber TIM2_UP_IRQn
#endif
static uint8_t pinRing[32];   // 2 ms: DMA reads one half while the interrupt fills the other
#define pinAt paceTimer->CH4CVR   // a spare register counts, no working memory. The CHGame Emulator has no DMA for a timer: the count stays at 32. Then the timer interrupts and the value goes to the pin by hand
extern "C" void paceInterrupt(void) __attribute__((interrupt("WCH-Interrupt-fast")));
extern "C" void paceInterrupt(void) { paceTimer->INTFR = 0; const uint32_t n = pinAt; toneTimer->CH2CVR = pinRing[n & 31]; pinAt = n + 1; }
extern "C" void osSystickHandler() { mixMs(pinRing + (((paceTimer->DMAINTENR & 1) ? 32 - (pinAt & 31) : DMA1_Channel5->CNTR) > 16 ? 16 : 0)); }   // CNTR: values to go. More than 16: the first half plays
static void soundBegin() {
  RCC->APB2PCENR |= RCC_APB2Periph_AFIO | RCC_APB2Periph_GPIOA | RCC_APB2Periph_TIM1;
  RCC->APB1PCENR |= RCC_APB1Periph_TIM2;
  RCC->AHBPCENR |= RCC_AHBPeriph_DMA1;
#ifdef ARDUINO_CHGAME_REV1
  GPIOA->BCR = 1u << 1;                       // PA1 rests low
  AFIO->PCFR1 = AFIO->PCFR1 & ~(7u << 18);    // TIM2 channel 2 on PA1
#else
  AFIO->PCFR1 = (AFIO->PCFR1 & ~(7u << 15)) | 1u << 15;   // TIM1 channel 2 on PB10
#endif
  toneTimer->PSC = 0;
  toneTimer->ATRLR = 511;
  toneTimer->CH2CVR = 0;
  toneTimer->CHCTLR1 = 0x6800;                // PWM 1, preloaded
  toneTimer->BDTR = 0x8000;
  toneTimer->CCER = 0x10;                     // channel 2 alone
  toneTimer->SWEVGR = 1;
  toneTimer->CTLR1 = 0x81;
#ifdef ARDUINO_CHGAME_REV1
  GPIOA->CFGLR = (GPIOA->CFGLR & ~(15u << 4)) | (11u << 4);
#else
  GPIOB->CFGHR = 0x44433B48;                  // the pins as in chipBegin, PB10 to the timer. This register can not be read
#endif
  DMA1_Channel5->PADDR = (uint32_t)&toneTimer->CH2CVR;
  DMA1_Channel5->MADDR = (uint32_t)pinRing;
  DMA1_Channel5->CNTR = 32;
  DMA1_Channel5->CFGR = 0x01B1;               // bytes to half words, memory to the pin, round and round
  // The first period is as long as it takes for the halves to change in the middle between two interrupts: a late one then still finds its half.
  paceTimer->PSC = 0;
  paceTimer->CTLR1 = 0x80;
  paceTimer->ATRLR = (72000 - (uint32_t)SysTick->CNT) % 48000 + 100;
  paceTimer->SWEVGR = 1;
  paceTimer->ATRLR = 2999;                    // from the second period on: 16,000 a second
#ifdef ARDUINO_CHGAME_REV1
  paceTimer->DMAINTENR = 0x0100;              // each update asks for the next value
#else
  paceTimer->CTLR2 = 8;                       // the same, asked by channel 1: TIM2's own request goes to DMA channel 2, the card's
  paceTimer->DMAINTENR = 0x0200;
#endif
  paceTimer->CTLR1 = 0x81;
  delay(3);
  if (DMA1_Channel5->CNTR == 32) { paceTimer->DMAINTENR = 1; NVIC_EnableIRQ(paceNumber); }
}
#endif
