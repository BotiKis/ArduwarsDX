// A window to play the CHGame simulator by hand. play.sh builds and starts it: simwindow SIM_EXE
// It drives the simulator like CHGame's scripts do, over its text protocol: K sets the buttons, N 1 runs one picture, S sends
// the screen (128x128, 2 pixels per byte, then 16 colors RGB565).
// simwindow SIM_EXE --test OUT.bmp plays a few keys by itself and saves the window's last picture.
#include <SDL.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <initializer_list>

constexpr int Side = 128, Scale = 5, PicturesPerSecond = 50;
static FILE *toSim, *fromSim;

// Reads lines until one starts with `start`. False when the simulator is gone.
static bool expect(const char *start) {
  char line[200];
  while (fgets(line, sizeof line, fromSim)) if (!strncmp(line, start, strlen(start))) return true;
  return false;
}
static bool command(const char *text, const char *answer = "OK") {
  fprintf(toSim, "%s\n", text);
  fflush(toSim);
  return expect(answer);
}
static int buttonOf(SDL_Keycode k) {
  switch (k) {
    case SDLK_z: case SDLK_a: case SDLK_BACKSPACE: return 1;   // A: back, held: faster
    case SDLK_x: case SDLK_b: case SDLK_RETURN: return 2;      // B: confirm
    case SDLK_UP: return 4;
    case SDLK_DOWN: return 8;
    case SDLK_LEFT: return 16;
    case SDLK_RIGHT: return 32;
  }
  return 0;
}
static void key(Uint32 type, SDL_Keycode k) {
  SDL_Event e = {};
  e.type = type;
  e.key.keysym.sym = k;
  SDL_PushEvent(&e);
}

int main(int argc, char **argv) {
  if (argc < 2) { fprintf(stderr, "simwindow SIM_EXE\n"); return 2; }
  const char *test = argc > 3 && !strcmp(argv[2], "--test") ? argv[3] : nullptr;
  signal(SIGPIPE, SIG_IGN);
  int in[2], out[2];
  if (pipe(in) || pipe(out)) return 1;
  if (!fork()) {
    dup2(in[0], 0);
    dup2(out[1], 1);
    for (int f : { in[0], in[1], out[0], out[1] }) close(f);
    execl(argv[1], argv[1], (char *)nullptr);
    _exit(127);
  }
  close(in[0]);
  close(out[1]);
  toSim = fdopen(in[1], "w");
  fromSim = fdopen(out[0], "r");
  if (!command("L1")) { fprintf(stderr, "the simulator does not answer: %s\n", argv[1]); return 1; }

  if (SDL_Init(SDL_INIT_VIDEO)) { fprintf(stderr, "no window: %s\n", SDL_GetError()); return 1; }
  SDL_Window *window = SDL_CreateWindow("Arduwars DX    arrows: move    X: confirm    Z: back, hold for fast", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                        Side * Scale, Side * Scale, SDL_WINDOW_RESIZABLE);
  SDL_Renderer *renderer = SDL_CreateRenderer(window, -1, 0);
  SDL_Texture *screen = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, Side, Side);
  if (!window || !renderer || !screen) { fprintf(stderr, "no window: %s\n", SDL_GetError()); return 1; }
  SDL_RenderSetLogicalSize(renderer, Side, Side);
  SDL_RaiseWindow(window);

  int held = 0;
  bool quit = false, alive = true;
  Uint64 next = SDL_GetPerformanceCounter();
  const Uint64 step = SDL_GetPerformanceFrequency() / PicturesPerSecond;
  for (int picture = 0; !quit; picture++) {
    if (test) {   // start the match, close PLAYER 1, pan to the workshop, open the shop
      if (picture == 20 || picture == 60 || picture == 180) key(SDL_KEYDOWN, SDLK_x);
      if (picture == 23 || picture == 63 || picture == 183) key(SDL_KEYUP, SDLK_x);
      if (picture == 120) { key(SDL_KEYDOWN, SDLK_LEFT); }
      if (picture == 120 + 36) key(SDL_KEYUP, SDLK_LEFT);
      if (picture == 120) key(SDL_KEYDOWN, SDLK_UP);
      if (picture == 120 + 12) key(SDL_KEYUP, SDLK_UP);
      if (picture == 220) quit = true;
    }
    int pressed = 0;   // a key pressed and let go within one picture still counts
    for (SDL_Event e; SDL_PollEvent(&e);) {
      if (e.type == SDL_QUIT) quit = true;
      if (e.type == SDL_KEYDOWN) { int b = buttonOf(e.key.keysym.sym); held |= b; if (!e.key.repeat) pressed |= b; }
      if (e.type == SDL_KEYUP) held &= ~buttonOf(e.key.keysym.sym);
      if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_LOST) held = 0;
    }
    char keys[8];
    snprintf(keys, sizeof keys, "K %x", held | pressed);
    uint8_t dots[Side * Side / 2];
    uint16_t colors[16], pixels[Side * Side];
    alive = command(keys) && command("N 1") && command("S", "FB ") && fread(dots, sizeof dots, 1, fromSim) && fread(colors, sizeof colors, 1, fromSim);
    if (!alive) { fprintf(stderr, "the simulator stopped\n"); break; }
    for (int i = 0; i < Side * Side; i++) pixels[i] = colors[dots[i / 2] >> (i & 1) * 4 & 15];
    SDL_UpdateTexture(screen, nullptr, pixels, Side * 2);
    SDL_RenderClear(renderer);
    SDL_RenderCopy(renderer, screen, nullptr, nullptr);
    if (test && quit) {
      int w, h;
      SDL_GetRendererOutputSize(renderer, &w, &h);
      SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
      SDL_RenderReadPixels(renderer, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
      SDL_SaveBMP(s, test);
    }
    SDL_RenderPresent(renderer);
    next += step;
    Uint64 now = SDL_GetPerformanceCounter();
    if (now < next) SDL_Delay(Uint32((next - now) * 1000 / SDL_GetPerformanceFrequency()));
    else if (now - next > step * 10) next = now;   // it stood still for a while: do not catch up
  }
  SDL_Quit();
  fclose(toSim);   // the simulator ends when its input closes
  return !alive;
}
