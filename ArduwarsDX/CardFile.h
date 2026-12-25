#pragma once
// Finds AWDATA.BIN on the card: FAT16 or FAT32, in the root folder. The library's fat:: does the same with more checks and folders, 340 bytes more.
// It only reads. What it can not read gives false, then the game shows the card error and tries again.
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
  if (!sd::init() || !sd::read(0, b)) return 0;
  uint32_t base = 0;
  auto isVolume = [&] { return b[11] == 0 && b[12] == 2 && b[13]; };   // 512 bytes a block. A partition table has something else there, exFAT too
  if (!isVolume()) {   // the first partition
    base = le32(b + 454);
    if (!sd::read(base, b) || !isVolume()) return 0;
  }
  volume.spc = b[13];
  uint32_t left = (b[17] | b[18] << 8) >> 4, c = 0, size = half(b + 22);   // FAT16: the root folder has its own blocks
  volume.wide = !left;
  if (!left) { size = *(uint32_t *)(b + 36); c = *(uint32_t *)(b + 44); }
  volume.fat = base + half(b + 14);
  uint32_t lba = volume.fat + b[16] * size;
  volume.data = lba + left;
  const uint8_t *d = b + 512;
  for (int guard = 4096; ; d += 32) {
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
    if (!memcmp(d, "AWDATA  BIN", 11) && !(d[11] & 0x1A)) break;   // a file, not hidden, no folder
  }
  c = half(d + 26);
  if (volume.wide) c |= half(d + 20) << 16;
  left = (*(uint32_t *)(d + 28) + 511) >> 9;
  volume.sector = 0;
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
static bool cardRead(uint32_t n, int count, uint8_t *b) {
  for (int i = 0; i < count; i++) {
    if (n < cardRuns[i].blocks) return sd::read(cardRuns[i].lba + n, b);
    n -= cardRuns[i].blocks;
  }
  return false;
}
