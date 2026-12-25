// The search of tools/order.py: an order of functions in which as many calls as possible are short.
//   order IN OUT SEED SECONDS     IN: how many functions and calls, the sizes, then per call: caller, place of the call in it, function called
// Simulated annealing: moves or turns round a few functions, often next to one they call, and keeps what is better, at first also a bit worse.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <vector>
using std::vector;
constexpr int Reach = 2030;   // 2 KB, less a few bytes: the sizes were measured with some of the calls still long
struct Call { int from, at, to; };
int main(int, char **a) {
  FILE *f = fopen(a[1], "r");
  int n, m;
  if (!f || fscanf(f, "%d %d", &n, &m) != 2) return 1;
  vector<int> size(n), place(n), order(n);
  vector<Call> calls(m);
  vector<vector<int>> near(n);
  for (int &s : size) if (fscanf(f, "%d", &s) != 1) return 1;
  for (Call &c : calls) {
    if (fscanf(f, "%d %d %d", &c.from, &c.at, &c.to) != 3) return 1;
    near[c.from].push_back(c.to); near[c.to].push_back(c.from);
  }
  fclose(f);
  std::mt19937 random(atoi(a[3]));
  const double seconds = atof(a[4]);
  auto score = [&](const vector<int> &o) {
    int p = 0, s = 0;
    for (int i : o) { place[i] = p; p += size[i]; }
    for (const Call &c : calls) s += abs(place[c.to] - place[c.from] - c.at) < Reach;
    return s;
  };
  for (int i = 0; i < n; i++) order[i] = i;
  int now = score(order), most = now;
  const int before = now;
  vector<int> best = order;
  const auto start = std::chrono::steady_clock::now();
  double t = 0;
  for (long step = 0; ; step++) {
    if (!(step & 255) && (t = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count() / seconds) >= 1) break;
    vector<int> o = order;
    const int i = random() % n, k = std::min<int>(random() % 3 ? 1 + random() % 3 : 1 << random() % 5, n - i);
    if (random() % 8 == 0) std::reverse(o.begin() + i, o.begin() + i + k);
    else {
      const vector<int> part(o.begin() + i, o.begin() + i + k);
      o.erase(o.begin() + i, o.begin() + i + k);
      int to = random() % (o.size() + 1);
      const vector<int> &others = near[part[random() % k]];
      if (others.size() && random() % 10 < 7) {
        const auto z = std::find(o.begin(), o.end(), others[random() % others.size()]);
        if (z != o.end()) to = std::clamp<int>(z - o.begin() + int(random() % 9) - 4, 0, o.size());
      }
      o.insert(o.begin() + to, part.begin(), part.end());
    }
    const int s = score(o);
    if (s >= now || exp((s - now) / (2.5 * pow(0.06, t))) * 4294967296.0 > random()) {
      order = o; now = s;
      if (s > most) { most = s; best = o; }
    }
  }
  f = fopen(a[2], "w");
  for (int i : best) fprintf(f, "%d\n", i);
  fclose(f);
  printf("%d %d\n", before, most);
}
