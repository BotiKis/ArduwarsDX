#pragma once
// Finds AWDATA.BIN (the game's data) and AWSAVE.BIN (the save, 2 blocks) on the card: FAT16 or FAT32, in the root folder. The library's fat:: does
// the same with more checks and folders, 340 bytes more. What it can not read gives false, then the game shows the card error and tries again.
// Only the 2 blocks of AWSAVE.BIN are ever written, never the file system: so the file has to be there already.
#ifndef CHSIM   // the library's card driver under our own name, with a write added. The library's stays out of the program
#pragma GCC push_options
namespace card { using sd::BlockFn; }
#define sd card
#define micros() (now() * 1000)   // its waits need no finer clock
#include <SdSpi.cpp>
#undef micros
namespace card {
static __attribute__((noinline)) bool write(uint32_t lba, const uint8_t *from) {
  claim();
  bool ok = wait(false) == 0xFF && !cmd(24, hc ? lba : lba << 9);
  if (ok) {
    xfer(0xFF);
    xfer(0xFE);   // the data begins
    for (int i = 0; i < 512; i++) xfer(from[i]);
    xfer(0xFF);   // the CRC16, not checked
    xfer(0xFF);
    ok = (xfer(0xFF) & 31) == 5 && wait(false) == 0xFF;   // taken, and written
  }
  release();
  return ok;
}
}
#pragma GCC pop_options
#endif
constexpr uint32_t SaveBlock = 0x80000000;   // cardBlock(SaveBlock + 0 or 1): the save's blocks
static uint32_t saveLba;
struct CardRun { uint32_t lba, blocks; };
constexpr uint8_t MaxRuns = 4;   // so many pieces of the file at most: copy it onto a fresh card in one go
CardRun cardRuns[MaxRuns];
static struct { uint32_t fat, data, sector; int spc; bool wide; } volume;   // first block of the FAT, of cluster 2, the FAT block in the buffer, blocks per cluster, FAT32
static uint32_t le32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | uint32_t(p[3]) << 24; }
static uint32_t half(const uint8_t *p) { return *(const uint16_t *)p; }   // p is even
static uint32_t clusterAt(uint32_t c) { return volume.data + (c - 2) * volume.spc; }
// The cluster after c, below 2 when there is none.
static __attribute__((noinline)) uint32_t nextCluster(uint32_t c, uint8_t *b) {
  const uint32_t at = c << (1 + volume.wide), sector = volume.fat + (at >> 9);
  if (sector != volume.sector && !sd::read(sector, b)) return 0;
  volume.sector = sector;
  const uint8_t *p = b + (at & 511);
  const uint32_t n = volume.wide ? *(const uint32_t *)p & 0xFFFFFFF : half(p), last = volume.wide ? 0xFFFFFF7 : 0xFFF7;   // from there on: bad, or the end
  return n < last ? n : 0;
}
static int cardOpen(uint8_t *b) {   // how many runs, 0: no card, no file, or in too many pieces
  saveLba = 0;
  if (!sd::init() || !sd::read(0, b)) return 0;
  uint32_t base = 0;
  auto isVolume = [&] { return b[11] == 0 && b[12] == 2 && b[13]; };   // 512 bytes a block. A partition table has something else there, exFAT too
  if (!isVolume()) {   // the first partition
    base = le32(b + 454);
    if (!sd::read(base, b) || !isVolume()) return 0;
  }
  volume.spc = b[13];
  uint32_t left = *(const uint32_t *)(b + 16) >> 12 & 0xFFF, c = 0, size = half(b + 22);   // FAT16: the root folder has its own blocks
  volume.wide = !left;
  if (!left) { size = *(uint32_t *)(b + 36); c = *(uint32_t *)(b + 44); }
  volume.fat = base + half(b + 14);
  uint32_t lba = volume.fat + b[16] * size;
  volume.data = lba + left;
  const uint8_t *d = b + 512;
  uint32_t first = 0, bytes = 0, save = 0;
#ifdef CHSIM
  saveLba = 1;
#endif
  for (int guard = 4096; !first || !saveLba; d += 32) {
    if (d == b + 512) {
      if (!left) {
        if (c < 2 || !--guard) return 0;
        lba = clusterAt(c);
        left = volume.spc;
        volume.sector = 0;
        c = nextCluster(c, b);
      }
      if (!sd::read(lba++, b)) return 0;
      left--;
      d = b;
    }
    if (!*d) return 0;   // the end of the folder
    // AW....  BIN, a file, not hidden, no folder. The name as numbers: d lies on a word
    const uint32_t n0 = *(const uint32_t *)d, n1 = *(const uint32_t *)(d + 4), name = n0 >> 16 | n1 << 16;
    if ((n0 & 0xFFFF) != 0x5741 || n1 >> 16 != 0x2020 || (*(const uint32_t *)(d + 8) & 0x1AFFFFFF) != 0x4E4942) continue;
    const uint32_t at = half(d + 26) | (volume.wide ? half(d + 20) << 16 : 0), n = *(uint32_t *)(d + 28);
    if (name == 0x41544144) { first = at; bytes = n; }   // DATA
    if (name == 0x45564153 && at > 1 && n >= 1024) saveLba = clusterAt(save = at);
  }
  c = first;
  left = (bytes + 511) >> 9;
  volume.sector = 0;
  if (save && volume.spc < 2 && nextCluster(save, b) != save + 1) return 0;   // the save's 2 blocks have to lie side by side
  int n = 0;
  while (true) {
    if (c < 2) return 0;
    lba = clusterAt(c);
    const uint32_t k = min(left, uint32_t(volume.spc));
    if (n && cardRuns[n - 1].lba + cardRuns[n - 1].blocks == lba) cardRuns[n - 1].blocks += k;
    else if (n == MaxRuns) return 0;
    else cardRuns[n++] = { lba, k };
    if (!(left -= k)) return n;
    c = nextCluster(c, b);
  }
}
#ifdef CHSIM   // the simulator's card has no save file and can not write
static uint8_t simSave[2][512];
static bool saveWrite(int i, const uint8_t *b) { memcpy(simSave[i], b, 512); return true; }
#else
static bool saveWrite(int i, const uint8_t *b) { return card::write(saveLba + i, b); }
#endif
static bool cardRead(uint32_t n, int count, uint8_t *b) {
#ifdef CHSIM
  if (n >= SaveBlock) { memcpy(b, simSave[n & 1], 512); return true; }
#else
  if (n >= SaveBlock) return sd::read(saveLba + (n & 1), b);
#endif
  for (int i = 0; i < count; i++) {
    if (n < cardRuns[i].blocks) return sd::read(cardRuns[i].lba + n, b);
    n -= cardRuns[i].blocks;
  }
  return false;
}
