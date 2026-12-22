// A USB keyboard on the PS5, for guitars that play as one: a CRKD Gibson Les Paul on its PC setting with dial 9
// (KEYJAM) sends 1 to 5 for the frets and the arrows for the strum bar. The console gives a title no other guitar.
//
// SDL has no PS5 keyboard, so a thread reads libSceKeyboard and pushes SDL key events for the game's window; the SDK's
// keyboard pad (hid.mnk_mode, src/startup.cpp) plays them. The console's key codes are USB HID usages, as SDL's
// scancodes are. The data layout is OpenOrbis' (include/orbis/_types/keyboard.h). The library is loaded at run time:
// without it the game runs without a keyboard.
#include "ps5_keyboard.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <bitset>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <thread>

extern "C" {
int sceSysmoduleLoadModule(uint16_t id);
int sceKernelLoadStartModule(const char* path, size_t args, const void* argp, uint32_t flags, void* option, int* result);
int sceKernelDlsym(int handle, const char* symbol, void** address);
const char* sceKernelGetFsSandboxRandomWord(void);
int sceUserServiceGetInitialUser(int32_t* user);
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

struct Library {
  int (*init)() = nullptr;
  int (*open)(int32_t user, int32_t type, int32_t index, void* param) = nullptr;
  int (*read_state)(int32_t handle, KeyboardData* data) = nullptr;
};

bool Load(Library& library) {
  const int sysmodule = sceSysmoduleLoadModule(kKeyboardModule);
  std::array<char, 128> sandbox{};
  const char* word = sceKernelGetFsSandboxRandomWord();
  std::snprintf(sandbox.data(), sandbox.size(), "/%s/common/lib/libSceKeyboard.sprx", word ? word : "system");
  int module = -1;
  for (const char* path : {static_cast<const char*>(sandbox.data()), "/system/common/lib/libSceKeyboard.sprx",
                           "libSceKeyboard.sprx"}) {
    module = sceKernelLoadStartModule(path, 0, nullptr, 0, nullptr, nullptr);
    if (module >= 0) {
      break;
    }
  }
  if (module >= 0) {
    sceKernelDlsym(module, "sceKeyboardInit", reinterpret_cast<void**>(&library.init));
    sceKernelDlsym(module, "sceKeyboardOpen", reinterpret_cast<void**>(&library.open));
    sceKernelDlsym(module, "sceKeyboardReadState", reinterpret_cast<void**>(&library.read_state));
  }
  const bool found = library.init && library.open && library.read_state;
  std::fprintf(stderr, "[keyboard] sysmodule 0x%08x, module 0x%08x, functions %s\n", unsigned(sysmodule),
               unsigned(module), found ? "found" : "missing");
  return found;
}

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
  Library library;
  if (!Load(library)) {
    return;
  }
  std::fprintf(stderr, "[keyboard] init 0x%08x\n", unsigned(library.init()));
  int32_t user = -1;
  sceUserServiceGetInitialUser(&user);
  int handle = -1;
  int last_error = 0;
  Keys before;
  Keys logged;  // each key's code once, to find a guitar's other controls
  for (;;) {
    if (handle < 0) {
      handle = library.open(user, 0, 0, nullptr);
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
    const int result = library.read_state(handle, &data);
    if (result != last_error && result < 0) {
      std::fprintf(stderr, "[keyboard] read 0x%08x\n", unsigned(result));
      last_error = result;
    }
    const Keys held = result < 0 ? Keys{} : Held(data);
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
          if (held[usage] && !logged[usage]) {
            logged.set(usage);
            std::fprintf(stderr, "[keyboard] key %zu (%s)\n", usage,
                         SDL_GetScancodeName(static_cast<SDL_Scancode>(usage)));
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
