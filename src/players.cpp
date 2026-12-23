// ghwor - the profile follows the controller that starts the game, and each slot's kind of controller follows
// the one played.
//
// On the console the controller that presses a button at the start of the game plays with its own profile. Here there
// is one profile, the first controller's (the order Windows connected them in), and a guitar that started the game with
// a controller connected before it was the profile's guest. This game has no title screen: the intro video, the autosave
// notice, then the main menu. So the SDK's primary press window opens with the game (src/quit_prompt.cpp, each frame) and
// the controller that presses first, wherever that is, becomes user 0, the profile's; the others are its guests ("Name
// (1)", the SDK's signin_guests, set in src/startup.cpp), as when guests sign in on the console. While the window is open
// every new press on another controller takes user 0, so the first press from anyone closes it for good, as GH5's. A
// press on user 0's own controller is seen here; on another one, the SDK's read makes it user 0's, and its next read shows
// it here.
//
// The game asks a controller port for its kind (sub_823CF718: a guitar, the drums, or the singer for a plain gamepad)
// only when the port's controller connects. The keyboard's pad shares slot 0 with the first controller, and the SDK
// answers for the one in the player's hands, which at the start is the controller: with a controller set to sing in
// the launcher (or a kind the game gives the vocals) and the keyboard playing guitar, the keyboard's player was the
// singer (a player's report in GH Metallica, 2026-11-02). When the SDK finds the slot played on another kind of
// controller, the port's update asks again, outside a song.

#include "players.h"

#include "keyboard.h"
#include "settings.h"
#include <rex/hid/input_system.h>
#include <rex/logging/log_category.h>
#include <rex/ppc/context.h>
#include <rex/kernel/title_runtime.h>

#include <cstdint>
#include <cstring>

#include "widescreen.h"


namespace {

// sub_823D02A0's port: the guest user it reads, and its state (1: waiting for its controller, which the game then
// asks for its kind; 5: one more read; 2: reading it each frame).
constexpr uint32_t kPortUser = 12;
constexpr uint32_t kPortState = 228;
constexpr uint32_t kStateWaiting = 1;
constexpr uint32_t kStateReading = 2;

// The buttons user 0's controllers hold: its controller after a swap too. IInputSystem::GetStateForUI leaves the
// keyboard's pad out (UserZeroPresses has its presses); GetState is the game's read, with the host filter and the press
// window's swap.
uint16_t UserZeroButtons() {
  rex::hid::IInputSystem* input = ghwor::InputSystem();
  if (!input) {
    return 0;
  }
  auto state = input->GetStateForUI(0);
  return state ? state->buttons : 0;
}

// The buttons user 0 pressed since the last call, with the keyboard's, as the SDK keeps them from the game's reads
// (IInputSystem::TakePadPresses). A swap clears them: the controller that pressed first and became user 0's is seen
// by UserZeroButtons.
uint16_t UserZeroPresses() {
  rex::hid::IInputSystem* input = ghwor::InputSystem();
  if (!input) {
    return 0;
  }
  auto presses = input->TakePadPresses(0);
  return presses ? *presses : 0;
}

void SetPrimaryPressWindow(bool open) {
  if (rex::hid::IInputSystem* input = ghwor::InputSystem()) {
    input->SetPrimaryPressWindow(open);
  }
}

uint8_t* GuestBase() {
  rex::kernel::TitleRuntime* runtime = REX_RUNTIME();
  return runtime ? runtime->GetMembase().GetBase() : nullptr;
}

uint32_t Load32(const uint8_t* base, uint32_t address) {
  uint32_t value;
  std::memcpy(&value, base + address, 4);
  return __builtin_bswap32(value);
}

void Store32(uint8_t* base, uint32_t address, uint32_t value) {
  value = __builtin_bswap32(value);
  std::memcpy(base + address, &value, 4);
}

}  // namespace

// [[midasm_hook]] 0x823D02A0: the entry of sub_823D02A0, a controller port's update (r3 = the port). A port reading its
// controller goes back to waiting, so that this update reads it again and asks for its kind; its input is not read for
// two frames.
void GHWoRControllerPortHook(PPCRegister& r3) {
  uint8_t* base = GuestBase();
  if (!base || !ghwor::GetSettings().kind_follows_controller.Get() || ghwor::SongShown()) {
    return;
  }
  if (Load32(base, r3.u32 + kPortState) != kStateReading) {
    return;
  }
  const uint32_t user = Load32(base, r3.u32 + kPortUser);
  rex::hid::IInputSystem* input = ghwor::InputSystem();
  if (!input || !input->TakeDeviceKindChange(user)) {
    return;
  }
  Store32(base, r3.u32 + kPortState, kStateWaiting);
  REXLOG_INFO("[players] slot {}: the game asks for its kind of controller again", user);
}

namespace ghwor {

namespace {
bool g_press_window_done = false;  // the main thread's
}  // namespace

bool PressWindowDone() { return g_press_window_done; }

void UpdatePressWindow(bool dialog) {
  // kPaused: a dialog box takes the presses, and the window comes back after it.
  enum class Window { kWaiting, kOpen, kPaused, kDone };
  static Window window = Window::kWaiting;
  static uint16_t held = 0xFFFF;

  if (window == Window::kDone) {
    return;
  }
  if (!ghwor::GetSettings().profile_follows_press.Get()) {
    window = Window::kDone;
    g_press_window_done = true;
    return;
  }
  const bool open = window == Window::kOpen;
  if (open) {
    // A button held when the window opened is no press until it is let go of, as in the SDK (the keyboard's: its
    // presses taken when the window opened, below).
    const uint16_t buttons = UserZeroButtons();
    const uint16_t pressed = static_cast<uint16_t>((buttons & ~held) | UserZeroPresses());
    held = buttons;
    if (pressed != 0) {
      SetPrimaryPressWindow(false);
      window = Window::kDone;
      g_press_window_done = true;
      REXLOG_INFO("[players] the first press is user 0's, the profile's (buttons {:04X})", pressed);
      return;
    }
  }
  if (dialog) {
    if (open) {
      SetPrimaryPressWindow(false);
      window = Window::kPaused;
    }
    return;
  }
  if (!open) {
    held = 0xFFFF;
    UserZeroPresses();  // the presses before the window opened are not its
    SetPrimaryPressWindow(true);
    window = Window::kOpen;
    REXLOG_INFO("[players] the first controller to press takes the profile");
  }
}

}  // namespace ghwor
