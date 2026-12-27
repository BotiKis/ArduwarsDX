// The pictures of the card file, packed: every block of 512 bytes for itself, one behind the other (unpackBlock in Device.h, dxcard.py runs this).
// Pictures that are there already are not there again: a list says where each block begins, and Run blocks in a row or more are worth a jump of the card.
// pack < blocks > packed: the packed bytes, filled up to a whole block, then for each block where it begins, 4 bytes each, then how many blocks.
// A packed block is a row of steps: a byte n below 128, then n + 1 bytes as they are. Or 1llllllb bbbbbbbb: l + 3 bytes once more from b + 1 bytes back.
// No step goes on in the next block of the card: it begins only where 2 bytes are left.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>
struct Step { uint16_t at, n, back; };   // back 0: bytes as they are
static std::vector<Step> parse(const uint8_t *b) {   // the way that takes the fewest bytes
  static thread_local uint16_t same[513][513], len[512], from[512];
  for (int i = 511; i >= 0; i--) { len[i] = 0; for (int j = i - 1; j >= 0; j--) { same[i][j] = b[i] == b[j] ? 1 + (i < 511 ? same[i + 1][j + 1] : 0) : 0; if (same[i][j] > len[i]) { len[i] = same[i][j]; from[i] = i - j; } } }
  int cost[513], step[512]; cost[512] = 0;
  for (int i = 511; i >= 0; i--) {
    cost[i] = 1 << 20;
    for (int l = 1; l <= 128 && i + l <= 512; l++) if (1 + l + cost[i + l] < cost[i]) { cost[i] = 1 + l + cost[i + l]; step[i] = l; }
    for (int l = 3; l <= len[i] && l <= 66; l++) if (2 + cost[i + l] <= cost[i]) { cost[i] = 2 + cost[i + l]; step[i] = -l; }
  }
  std::vector<Step> out;
  for (int i = 0; i < 512; i += abs(step[i])) out.push_back({ uint16_t(i), uint16_t(abs(step[i])), uint16_t(step[i] < 0 ? from[i] : 0) });
  return out;
}
int main() {
  std::string in, out; char buffer[1 << 16];
  for (size_t n; (n = fread(buffer, 1, sizeof buffer, stdin));) in.append(buffer, n);
  const size_t count = in.size() / 512; const uint8_t *b = (const uint8_t *)in.data();
  std::unordered_map<std::string, int> known; std::vector<int> which(count); std::vector<size_t> kinds;   // many blocks are the same
  for (size_t i = 0; i < count; i++) { auto r = known.emplace(in.substr(i * 512, 512), kinds.size()); if (r.second) kinds.push_back(i); which[i] = r.first->second; }
  std::vector<std::vector<Step>> steps(kinds.size()); std::vector<std::thread> all; const int T = 8;
  for (int t = 0; t < T; t++) all.emplace_back([&, t] { for (size_t i = t; i < kinds.size(); i += T) steps[i] = parse(b + kinds[i] * 512); });
  for (auto &t : all) t.join();
  std::vector<uint32_t> begins; constexpr size_t Run = 3; std::vector<std::vector<size_t>> places(kinds.size());   // where a block with this content was packed
  auto room = [&] { if (out.size() % 512 == 511) out += '\0'; return 512 - out.size() % 512; };
  for (size_t i = 0; i < count; i++) {
    size_t most = 0, like = 0;
    for (size_t j : places[which[i]]) { size_t k = 0; while (i + k < count && j + k < i && which[j + k] == which[i + k]) k++; if (k > most) { most = k; like = j; } }
    if (most >= Run) { for (size_t k = 0; k < most; k++) begins.push_back(begins[like + k]); i += most - 1; continue; }
    if (places[which[i]].size() < 64) places[which[i]].push_back(i);
    const uint8_t *p = b + i * 512; room(); begins.push_back(out.size());
    for (const Step &s : steps[which[i]]) {
      if (s.back) { room(); out += char(128 | (s.n - 3) << 1 | (s.back - 1) >> 8); out += char(s.back - 1); }
      else for (size_t at = s.at, n = s.n; n;) { const size_t k = std::min(n, room() - 1); out += char(k - 1); out.append((const char *)p + at, k); at += k; n -= k; }
    }
  }
  const std::string card = out + std::string(-out.size() & 511, '\0');
  for (size_t i = 0; i < count; i++) {   // the check, as the game reads it
    size_t at = begins[i]; uint8_t to[512];
    for (int n = 0; n < 512;) {
      if (at % 512 == 511) at++;
      const int t = uint8_t(card[at++]);
      if (t < 128) { memcpy(to + n, &card[at], t + 1); at += t + 1; n += t + 1; }
      else { const int back = ((t & 1) << 8 | uint8_t(card[at++])) + 1; for (int k = (t >> 1 & 63) + 3; k; k--, n++) to[n] = to[n - back]; }
    }
    if (memcmp(to, b + i * 512, 512)) { fprintf(stderr, "block %zu is not what it was\n", i); return 1; }
  }
  fwrite(card.data(), 1, card.size(), stdout); fwrite(begins.data(), 4, count, stdout); const uint32_t n = count; fwrite(&n, 4, 1, stdout);
  fprintf(stderr, "packed %zu blocks (%zu of them different): %zu MB to %.1f\n", count, kinds.size(), in.size() >> 20, card.size() / 1048576.0);
}
