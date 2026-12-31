/****************************************************************************
 * Platform Abstraction Layer (Wii driver)
 * Daryl Borth 2026
 * WiiKeyboardDriver.cpp
 *
 * libwiikeyboard runs its own USB thread and queues events; this driver
 * only drains that queue. libwiikeyboard reports HID usage IDs as
 * keycodes, which is what KeyEvent carries, so no key translation happens
 * here. It does not synthesise key repeat, which is what the emulator
 * wants (raw press/release).
 ***************************************************************************/
#include <gctypes.h>
#include <wiikeyboard/keyboard.h>

#include "WiiKeyboardDriver.h"

void WiiKeyboardDriver::init()
{
	if (initialized)
		return;

	// No keypress callback: events are polled via KEYBOARD_GetEvent, and
	// hotplug arrives there as KEYBOARD_CONNECTED/DISCONNECTED events.
	initialized = (KEYBOARD_Init(nullptr) >= 0);
	connected = 0;
	heldHead = heldCount = 0;
}

void WiiKeyboardDriver::shutdown()
{
	if (initialized)
		KEYBOARD_Deinit();

	initialized = false;
	connected = 0;
	heldHead = heldCount = 0;
}

static uint16_t MapModifiers(uint16_t m)
{
	uint16_t mods = KEYMOD_NONE;

	if (m & MOD_SHIFT_L)   mods |= KEYMOD_LSHIFT;
	if (m & MOD_SHIFT_R)   mods |= KEYMOD_RSHIFT;
	if (m & MOD_CONTROL_L) mods |= KEYMOD_LCTRL;
	if (m & MOD_CONTROL_R) mods |= KEYMOD_RCTRL;
	if (m & MOD_META_L)    mods |= KEYMOD_LALT;  // libwiikeyboard's "meta" is Alt
	if (m & MOD_META_R)    mods |= KEYMOD_RALT;
	if (m & MOD_CAPSLOCK)  mods |= KEYMOD_CAPS;
	if (m & MOD_NUMLOCK)   mods |= KEYMOD_NUM;

	return mods;
}

bool WiiKeyboardDriver::fetch(KeyEvent & out)
{
	if (!initialized)
		return false;

	keyboard_event ke;

	// KEYBOARD_GetEvent returns 0 when the queue is empty
	while (KEYBOARD_GetEvent(&ke)) {
		switch (ke.type) {
			case KEYBOARD_CONNECTED:
				connected++;
				break;
			case KEYBOARD_DISCONNECTED:
				if (connected > 0)
					connected--;
				break;
			case KEYBOARD_PRESSED:
			case KEYBOARD_RELEASED:
				out.hidUsage = ke.keycode;
				out.symbol = ke.symbol;
				out.modifiers = MapModifiers(ke.modifiers);
				out.pressed = (ke.type == KEYBOARD_PRESSED);
				return true;
		}
	}

	return false;
}

bool WiiKeyboardDriver::poll(KeyEvent & out)
{
	if (heldCount > 0) {
		out = held[heldHead];
		heldHead = (heldHead + 1) % kHeldSize;
		heldCount--;
		return true;
	}

	return fetch(out);
}

// libwiikeyboard only reports attach/detach through the same queue as keys, so
// the count is only as current as the last drain. Nothing polls in the menu:
// drain here, and hold on to the keys so they still reach the next poll().
void WiiKeyboardDriver::refresh()
{
	KeyEvent ke;

	while (heldCount < kHeldSize && fetch(ke)) {
		held[(heldHead + heldCount) % kHeldSize] = ke;
		heldCount++;
	}
}
