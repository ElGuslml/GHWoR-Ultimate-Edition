// A USB keyboard on the PS5, for guitars that play as one: a CRKD Gibson Les Paul on its PC setting with dial 9
// (KEYJAM) sends 1 to 5 for the frets and the arrows for the strum bar. The console gives a title no other guitar.
//
// SDL has no PS5 keyboard, so a thread reads libSceKeyboard and pushes SDL key events for the game's window; the SDK's
// keyboard pad (hid.mnk_mode, src/startup.cpp) plays them. The console's key codes are USB HID usages, as SDL's
// scancodes are. The data layout is OpenOrbis' (include/orbis/_types/keyboard.h). The library is imported as
// libScePad is: sceKernelDlsym finds none of its functions (build 4).
#include "ps5_keyboard.h"

#include <SDL3/SDL.h>

#include <rex/logging/log_category.h>

#include <algorithm>
#include <array>
#include <bitset>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <thread>

extern "C" {
int sceSysmoduleLoadModule(uint16_t id);
int sceUserServiceGetInitialUser(int32_t* user);
int sceKeyboardInit(void);
int sceKeyboardOpen(int32_t user, int32_t type, int32_t index, void* param);
int sceKeyboardReadState(int32_t handle, void* data);
}

namespace {

constexpr uint16_t kKeyboardModule = 0x0106;

struct KeyboardData {
  uint32_t timestamp;
  uint8_t unknown[12];
  int32_t connected;  // always 1 in OpenOrbis' notes
  int32_t count;
  uint32_t locks;
  uint32_t modifiers;  // bit n: usage 0xE0 + n
  uint16_t keys[32];
  uint8_t spare[256];  // room, should the console's structure be longer
};

// KEYJAM's frets on the keys src/startup.cpp gives them (green, red, yellow, blue, orange).
SDL_Scancode Translate(size_t usage) {
  switch (usage) {
    case SDL_SCANCODE_1: return SDL_SCANCODE_D;
    case SDL_SCANCODE_2: return SDL_SCANCODE_F;
    case SDL_SCANCODE_3: return SDL_SCANCODE_J;
    case SDL_SCANCODE_4: return SDL_SCANCODE_K;
    case SDL_SCANCODE_5: return SDL_SCANCODE_L;
    default: return static_cast<SDL_Scancode>(usage);
  }
}

using Keys = std::bitset<256>;

constexpr uint64_t kShortestTap = 50;  // ms, three frames

// The frets, the strum bar and the whammy bar, whose presses are timed.
bool Plays(size_t usage) {
  return (usage >= SDL_SCANCODE_1 && usage <= SDL_SCANCODE_5) || usage == SDL_SCANCODE_UP ||
         usage == SDL_SCANCODE_DOWN || usage == SDL_SCANCODE_SLASH;
}

Keys Held(const KeyboardData& data) {
  Keys held;
  if (data.connected == 0) {
    return held;
  }
  const int count = std::clamp(data.count, 0, 32);
  for (int i = 0; i < count; ++i) {
    if (data.keys[i] > 3 && data.keys[i] < held.size()) {  // 0 to 3: no key, or too many at once
      held.set(data.keys[i]);
    }
  }
  for (int bit = 0; bit < 8; ++bit) {
    if (data.modifiers & (1u << bit)) {
      held.set(0xE0 + bit);
    }
  }
  return held;
}

void Run() {
  using namespace std::chrono_literals;
  const int module = sceSysmoduleLoadModule(kKeyboardModule);
  const int init = sceKeyboardInit();
  std::fprintf(stderr, "[keyboard] module 0x%08x, init 0x%08x\n", unsigned(module), unsigned(init));
  int32_t user = -1;
  sceUserServiceGetInitialUser(&user);
  int handle = -1;
  int last_error = 0;
  Keys before;
  std::array<uint64_t, 256> pressed_at{};  // ms, of each key's last press
  Keys logged;  // the frets and the strum bar once, every other press, to find a guitar's other controls
  for (;;) {
    if (handle < 0) {
      handle = sceKeyboardOpen(user, 0, 0, nullptr);
      if (handle != last_error) {
        std::fprintf(stderr, "[keyboard] open 0x%08x\n", unsigned(handle));
        last_error = handle;
      }
      if (handle < 0) {
        std::this_thread::sleep_for(2s);
        continue;
      }
    }
    KeyboardData data{};
    const int result = sceKeyboardReadState(handle, &data);
    if (result != last_error && result < 0) {
      std::fprintf(stderr, "[keyboard] read 0x%08x\n", unsigned(result));
      last_error = result;
    }
    Keys held = result < 0 ? Keys{} : Held(data);
    // A turn or a press of the knob is a tap that can end between two frames: every key but the frets, the strum bar
    // and the whammy bar stays down for kShortestTap at least.
    const uint64_t now = SDL_GetTicks();
    for (size_t usage = 0; usage < held.size(); ++usage) {
      if (before[usage] && !held[usage] && !Plays(usage) && now - pressed_at[usage] < kShortestTap) {
        held.set(usage);
      }
    }
    if (held != before) {
      if (SDL_Window* window = SDL_GetKeyboardFocus()) {
        for (size_t usage = 0; usage < held.size(); ++usage) {
          if (held[usage] == before[usage]) {
            continue;
          }
          SDL_Event event{};
          event.type = held[usage] ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
          event.key.timestamp = SDL_GetTicksNS();
          event.key.windowID = SDL_GetWindowID(window);
          event.key.scancode = Translate(usage);
          event.key.down = held[usage];
          SDL_PushEvent(&event);
          if (held[usage]) {
            pressed_at[usage] = now;
          }
          if (held[usage] && !(Plays(usage) && logged[usage])) {
            logged.set(usage);
            REXLOG_INFO("[guitar keys] {} ({})", SDL_GetScancodeName(static_cast<SDL_Scancode>(usage)), usage);
          }
        }
        before = held;
      }
    }
    std::this_thread::sleep_for(result < 0 ? 100ms : 1ms);
  }
}

}  // namespace

namespace ghwor::ps5 {

void StartKeyboard() { std::thread(Run).detach(); }

}  // namespace ghwor::ps5
