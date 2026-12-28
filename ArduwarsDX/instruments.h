#pragma once
// The instruments of the songs. tools/songs.py picks them by number: keep the order.
struct AWInstrument { uint8_t width, volume, sustain, decay, kind, chord; };   // decay: volume lost per 8 ms. chord: two steps in half tones
static const AWInstrument instruments[] = {
  // width of 256, volume, volume it holds, fading, kind, chord
  { 0, 0, 0, 0, Plain, 0 },             // 0 off
  { 64, 78, 42, 2, Vibrato, 0 },        // 1 lead
  { 128, 70, 24, 3, Plain, 0 },         // 2 bass
  { 128, 60, 0, 3, Kick, 0 },           // 3 kick
  { 128, 54, 0, 3, Noise, 0 },          // 4 snare
  { 56, 56, 34, 1, Vibrato, 0 },        // 5 soft lead
  { 48, 26, 8, 1, Plain, 0 },           // 6 echo
  { 32, 30, 0, 2, Plain, 0x37 },        // 7 quiet minor chord, short
  { 32, 30, 0, 2, Plain, 0x47 },        // 8 quiet major chord, short
  { 24, 28, 16, 1, Plain, 0x37 },       // 9 quiet minor chord, held
  { 24, 28, 16, 1, Plain, 0x47 },       // 10 quiet major chord, held
  { 128, 26, 0, 2, Noise, 0 },          // 11 light snare, for rolls
  { 128, 11, 0, 3, Noise, 0 },          // 12 light hat
  { 96, 60, 28, 2, Plain, 0 },          // 13 bass
  { 40, 24, 14, 1, Vibrato, 0 },        // 14 the low tune again, an octave up
  { 40, 14, 5, 1, Plain, 0 },           // 15 its echo
  { 128, 36, 0, 3, Kick, 0 },           // 16 kick
  { 128, 34, 0, 2, Noise, 0 },          // 17 soft drum
  { 128, 40, 0, 2, Kick, 0 },           // 18 heartbeat
};
