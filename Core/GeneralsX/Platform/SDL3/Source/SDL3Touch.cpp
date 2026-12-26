/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 Electronic Arts Inc.
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

// SDL3Touch.cpp - touch controls
//
//   tap                    left click: select, give an order, press a button; skips the intro videos
//   drag                   selection box, sliders; in a list, highlight the row under the finger and select it at the end
//   hold                   right click: deselect; shows the tooltip
//   tap with two fingers   right click
//   drag with two fingers  move the camera; in menus and over a list, scroll
//   pinch                  zoom
//   tap with three fingers Escape: menu, skip a video
//
// GeneralsX @feature ClaudeCode 24/12/2026 The gesture recognition follows the iPad port by Ammaar Reshi
// (github.com/ammaarreshi/Generals-Mac-iOS-iPad, GPL v3), the camera control the Android port by molotovgit
// (github.com/molotovgit/CnC-Generals-ZeroHour-Android, GPL v3).

#include "Platform/PlatformMobile.h"

#if GX_MOBILE

#include "SDL3Platform/SDL3Mouse.h"
#include "SDL3Platform/SDL3Keyboard.h"
#include "Common/GlobalData.h"
#include "GameClient/Display.h"
#include "GameClient/Gadget.h"
#include "GameClient/GadgetListBox.h"
#include "GameClient/GameClient.h"
#include "GameClient/GameWindow.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/InGameUI.h"
#include "GameClient/View.h"
#include "GameLogic/GameLogic.h"

#include <SDL3/SDL.h>

extern Keyboard *TheKeyboard;

namespace GeneralsX
{
namespace Platform
{
namespace Mobile
{
namespace
{

enum class Phase
{
	Idle,
	Pending,     // One finger is down, nothing was sent but the cursor position
	Dragging,    // Left button held
	ChoosingRow, // One finger is on a list, the row under it gets selected when the finger goes
	Held,        // Right click was sent, waiting for the finger to go
	TwoFingers,  // Camera, or a two finger tap
	Swallow      // Three fingers, waiting for all of them to go
};

struct Finger
{
	SDL_FingerID id = 0;
	bool down = false;
	float x = 0.0f;
	float y = 0.0f;
};

constexpr Uint64 HOLD_MS = 550;
constexpr Uint64 TAP_MS = 350;
constexpr Uint64 DOUBLE_TAP_MS = 400;
constexpr float PAN_X = 1.0f / (250.0f * 0.609f);
constexpr float PAN_Y = PAN_X / 0.609f;

Phase s_phase = Phase::Idle;
Finger s_fingers[2];
int s_fingerCount = 0;
float s_downX = 0.0f;
float s_downY = 0.0f;
Uint64 s_downTicks = 0;
float s_lastTapX = 0.0f;
float s_lastTapY = 0.0f;
Uint64 s_lastTapTicks = 0;
float s_centerX = 0.0f;
float s_centerY = 0.0f;
float s_distance = 0.0f;
bool s_moved = false;
bool s_scrolling = false;
GameWindow *s_list = nullptr;
bool s_sentRightClick = false;
SDL_Window *s_window = nullptr;
float s_scrollX = 0.0f;
float s_scrollY = 0.0f;

// About two millimetres on every screen: window units are points on iOS and pixels on Android.
float tapRadius(SDL_Window *window)
{
#if GX_ANDROID
	const float scale = SDL_GetWindowDisplayScale(window);
	return 12.0f * (scale > 0.0f ? scale : 1.0f);
#else
	(void)window;
	return 10.0f;
#endif
}

void sendMotion(SDL3Mouse *mouse, SDL_Window *window, float x, float y)
{
	SDL_Event event;
	SDL_zero(event);
	event.type = SDL_EVENT_MOUSE_MOTION;
	event.motion.timestamp = SDL_GetTicksNS();
	event.motion.windowID = SDL_GetWindowID(window);
	event.motion.x = x;
	event.motion.y = y;
	mouse->addSDLEvent(&event);
}

void sendButton(SDL3Mouse *mouse, SDL_Window *window, Uint8 button, bool down, float x, float y, Uint8 clicks = 1)
{
	SDL_Event event;
	SDL_zero(event);
	event.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
	event.button.timestamp = SDL_GetTicksNS();
	event.button.windowID = SDL_GetWindowID(window);
	event.button.button = button;
	event.button.down = down;
	event.button.clicks = clicks;
	event.button.x = x;
	event.button.y = y;
	mouse->addSDLEvent(&event);
}

void sendClick(SDL3Mouse *mouse, SDL_Window *window, Uint8 button, float x, float y, Uint8 clicks = 1)
{
	sendMotion(mouse, window, x, y);
	sendButton(mouse, window, button, true, x, y, clicks);
	sendButton(mouse, window, button, false, x, y, clicks);
}

void sendTap(SDL3Mouse *mouse, SDL_Window *window, float x, float y)
{
	const Uint64 now = SDL_GetTicks();
	const bool second = now - s_lastTapTicks <= DOUBLE_TAP_MS
		&& SDL_fabsf(x - s_lastTapX) + SDL_fabsf(y - s_lastTapY) < 2.0f * tapRadius(window);
	sendClick(mouse, window, SDL_BUTTON_LEFT, x, y, second ? 2 : 1);
	s_lastTapTicks = second ? 0 : now;
	s_lastTapX = x;
	s_lastTapY = y;
}

void sendEscape()
{
	SDL3Keyboard *keyboard = dynamic_cast<SDL3Keyboard *>(TheKeyboard);
	if (!keyboard)
		return;
	SDL_Event event;
	SDL_zero(event);
	event.key.timestamp = SDL_GetTicksNS();
	event.key.scancode = SDL_SCANCODE_ESCAPE;
	event.key.key = SDLK_ESCAPE;
	event.type = SDL_EVENT_KEY_DOWN;
	event.key.down = true;
	keyboard->addSDLEvent(&event);
	event.type = SDL_EVENT_KEY_UP;
	event.key.down = false;
	keyboard->addSDLEvent(&event);
}

bool canMoveCamera()
{
	return TheTacticalView && TheDisplay && TheGameLogic && TheGameLogic->isInGame() && !TheGameLogic->isInShellGame()
		&& !(TheInGameUI && !TheInGameUI->getInputEnabled());
}

void measureTwoFingers(float &centerX, float &centerY, float &distance)
{
	centerX = (s_fingers[0].x + s_fingers[1].x) * 0.5f;
	centerY = (s_fingers[0].y + s_fingers[1].y) * 0.5f;
	const float dx = s_fingers[0].x - s_fingers[1].x;
	const float dy = s_fingers[0].y - s_fingers[1].y;
	distance = SDL_sqrtf(dx * dx + dy * dy);
}

bool toDisplay(SDL_Window *window, float x, float y, ICoord2D &position)
{
	int windowWidth = 0;
	int windowHeight = 0;
	SDL_GetWindowSize(window, &windowWidth, &windowHeight);
	if (!TheDisplay || windowWidth <= 0 || windowHeight <= 0)
		return false;
	position.x = static_cast<Int>(x * TheDisplay->getWidth() / windowWidth);
	position.y = static_cast<Int>(y * TheDisplay->getHeight() / windowHeight);
	return true;
}

GameWindow *findWindow(SDL_Window *window, float x, float y)
{
	ICoord2D position;
	return TheWindowManager && toDisplay(window, x, y, position) ? TheWindowManager->getWindowUnderCursor(position.x, position.y) : nullptr;
}

bool isList(GameWindow *target)
{
	return target && BitIsSet(target->winGetStyle(), GWS_SCROLL_LISTBOX);
}

bool isDropDownList(GameWindow *list)
{
	GameWindow *parent = list->winGetParent();
	return parent && BitIsSet(parent->winGetStyle(), GWS_COMBO_BOX);
}

const ListboxData *findList(SDL_Window *window, float x, float y)
{
	GameWindow *target = findWindow(window, x, y);
	return isList(target) ? static_cast<const ListboxData *>(target->winGetUserData()) : nullptr;
}

// Sends the mouse wheel to where the fingers landed. A step moves a list by one row, so the rows follow the fingers.
void scrollMenu(SDL3Mouse *mouse, SDL_Window *window, float centerY)
{
	int windowWidth = 0;
	int windowHeight = 0;
	SDL_GetWindowSize(window, &windowWidth, &windowHeight);
	if (!TheDisplay || windowHeight <= 0)
		return;
	float step = windowHeight / 30.0f;
	const ListboxData *list = findList(window, s_scrollX, s_scrollY);
	if (list && list->endPos > 0 && list->totalHeight > 0)
		step = static_cast<float>(list->totalHeight) / list->endPos * windowHeight / TheDisplay->getHeight();
	step = SDL_max(step, 1.0f);

	while (SDL_fabsf(centerY - s_centerY) >= step)
	{
		const float direction = centerY > s_centerY ? 1.0f : -1.0f;
		SDL_Event event;
		SDL_zero(event);
		event.type = SDL_EVENT_MOUSE_WHEEL;
		event.wheel.timestamp = SDL_GetTicksNS();
		event.wheel.windowID = SDL_GetWindowID(window);
		event.wheel.y = direction;
		event.wheel.mouse_x = s_scrollX;
		event.wheel.mouse_y = s_scrollY;
		mouse->addSDLEvent(&event);
		s_centerY += direction * step;
	}
}

// The ground follows the fingers. scrollBy() moves by 1/250 of the distance between camera and ground
// for every screen pixel, and the camera looks down at about 37.5 degrees.
void moveTwoFingers(SDL3Mouse *mouse, SDL_Window *window)
{
	float centerX, centerY, distance;
	measureTwoFingers(centerX, centerY, distance);
	const float radius = tapRadius(window);
	if (!s_moved)
	{
		if (SDL_fabsf(centerX - s_centerX) + SDL_fabsf(centerY - s_centerY) < radius
			&& SDL_fabsf(distance - s_distance) < radius)
			return;
		s_moved = true;
	}

	if (s_scrolling)
	{
		scrollMenu(mouse, window, centerY);
		return;
	}
	if (canMoveCamera())
	{
		int windowWidth = 0;
		int windowHeight = 0;
		SDL_GetWindowSize(window, &windowWidth, &windowHeight);
		if (windowWidth > 0 && windowHeight > 0)
		{
			Coord2D delta;
			const float height = TheTacticalView->getHeightAboveGround();
			delta.x = (s_centerX - centerX) * TheDisplay->getWidth() / windowWidth * height * PAN_X;
			delta.y = (s_centerY - centerY) * TheDisplay->getHeight() / windowHeight * height * PAN_Y;
			if (delta.x != 0.0f || delta.y != 0.0f)
				TheTacticalView->userScrollBy(&delta);
			if (distance > radius && distance != s_distance)
				TheTacticalView->userZoom(height * (s_distance / distance - 1.0f));
		}
	}
	s_centerX = centerX;
	s_centerY = centerY;
	s_distance = distance;
}

// A click on the selected row would deselect it. That is fine for a tap, but not after sliding back to that row.
void chooseRow(SDL3Mouse *mouse, SDL_Window *window)
{
	if (findWindow(window, s_fingers[0].x, s_fingers[0].y) != s_list)
		return;
	const ListboxData *list = static_cast<const ListboxData *>(s_list->winGetUserData());
	const bool wasTap = !s_moved && SDL_GetTicks() - s_downTicks < HOLD_MS;
	if (wasTap || list->multiSelect || list->forceSelect || getRowUnderFinger(s_list) != list->selectPos)
		sendTap(mouse, window, s_fingers[0].x, s_fingers[0].y);
}

Finger *findFinger(SDL_FingerID id)
{
	for (Finger &finger : s_fingers)
	{
		if (finger.down && finger.id == id)
			return &finger;
	}
	return nullptr;
}

} // namespace

void handleTouchEvent(SDL3Mouse *mouse, SDL_Window *window, const SDL_Event &event)
{
	if (!mouse || !window)
		return;

	int windowWidth = 0;
	int windowHeight = 0;
	SDL_GetWindowSize(window, &windowWidth, &windowHeight);
	const float x = event.tfinger.x * windowWidth;
	const float y = event.tfinger.y * windowHeight;
	const float radius = tapRadius(window);

	switch (event.type)
	{
		case SDL_EVENT_FINGER_DOWN:
		{
			++s_fingerCount;
			if (s_fingerCount == 1)
			{
				s_fingers[0] = { event.tfinger.fingerID, true, x, y };
				s_fingers[1].down = false;
				s_downX = x;
				s_downY = y;
				s_downTicks = SDL_GetTicks();
				s_moved = false;
				s_sentRightClick = false;
				s_window = window;
				s_list = findWindow(window, x, y);
				s_phase = isList(s_list) ? Phase::ChoosingRow : Phase::Pending;
				// Some menu buttons only take a click after the cursor was over them for a frame.
				sendMotion(mouse, window, x, y);
			}
			else if (s_fingerCount == 2 && (s_phase == Phase::Pending || s_phase == Phase::Dragging || s_phase == Phase::ChoosingRow))
			{
				if (s_phase == Phase::Dragging)
					sendButton(mouse, window, SDL_BUTTON_LEFT, false, s_fingers[0].x, s_fingers[0].y);
				s_fingers[1] = { event.tfinger.fingerID, true, x, y };
				measureTwoFingers(s_centerX, s_centerY, s_distance);
				s_moved = s_phase == Phase::Dragging;
				s_scrollX = s_centerX;
				s_scrollY = s_centerY;
				s_scrolling = !canMoveCamera() || findList(window, s_scrollX, s_scrollY) != nullptr;
				s_phase = Phase::TwoFingers;
			}
			else if (s_fingerCount == 3)
			{
				if (s_phase == Phase::Dragging)
					sendButton(mouse, window, SDL_BUTTON_LEFT, false, s_fingers[0].x, s_fingers[0].y);
				if (s_phase == Phase::TwoFingers && !s_moved && SDL_GetTicks() - s_downTicks <= TAP_MS)
					sendEscape();
				s_phase = Phase::Swallow;
			}
			break;
		}

		case SDL_EVENT_FINGER_MOTION:
		{
			Finger *finger = findFinger(event.tfinger.fingerID);
			if (!finger)
				break;
			finger->x = x;
			finger->y = y;
			if (s_phase == Phase::Pending && SDL_fabsf(x - s_downX) + SDL_fabsf(y - s_downY) >= radius)
			{
				// The selection box starts where the finger landed.
				sendMotion(mouse, window, s_downX, s_downY);
				sendButton(mouse, window, SDL_BUTTON_LEFT, true, s_downX, s_downY);
				sendMotion(mouse, window, x, y);
				s_phase = Phase::Dragging;
			}
			else if (s_phase == Phase::Dragging)
				sendMotion(mouse, window, x, y);
			else if (s_phase == Phase::ChoosingRow)
			{
				s_moved = s_moved || SDL_fabsf(x - s_downX) + SDL_fabsf(y - s_downY) >= radius;
				sendMotion(mouse, window, x, y);
			}
			else if (s_phase == Phase::TwoFingers)
				moveTwoFingers(mouse, window);
			break;
		}

		case SDL_EVENT_FINGER_UP:
		case SDL_EVENT_FINGER_CANCELED:
		{
			const bool canceled = event.type == SDL_EVENT_FINGER_CANCELED;
			if (s_fingerCount > 0)
				--s_fingerCount;
			if (Finger *finger = findFinger(event.tfinger.fingerID))
				finger->down = false;

			const bool skippedIntro = s_phase == Phase::Pending && !canceled && TheGameClient && TheGameClient->skipCurrentIntroStage();
			if (s_phase == Phase::Pending && !canceled && !skippedIntro)
				sendTap(mouse, window, s_downX, s_downY);
			else if (s_phase == Phase::ChoosingRow && !canceled)
				chooseRow(mouse, window);
			else if (s_phase == Phase::Dragging)
				sendButton(mouse, window, SDL_BUTTON_LEFT, false, x, y);
			else if (s_phase == Phase::TwoFingers && !s_moved && !canceled && SDL_GetTicks() - s_downTicks <= TAP_MS)
				sendClick(mouse, window, SDL_BUTTON_RIGHT, s_centerX, s_centerY);

			// One finger of a pair that stays must not start a selection.
			s_phase = s_fingerCount > 0 ? Phase::Swallow : Phase::Idle;
			break;
		}

		default:
			break;
	}
}

bool isHoldingFinger()
{
	const bool resting = s_phase == Phase::Pending || s_phase == Phase::Held || (s_phase == Phase::ChoosingRow && !s_moved);
	return resting && SDL_GetTicks() - s_downTicks >= TAP_MS;
}

int getRowUnderFinger(GameWindow *list)
{
	ICoord2D position;
	if (s_phase != Phase::ChoosingRow || list != s_list || !toDisplay(s_window, s_fingers[0].x, s_fingers[0].y, position)
		|| TheWindowManager->getWindowUnderCursor(position.x, position.y) != list)
		return -1;
	Int row, column;
	return GadgetListBoxGetEntryBasedOnXY(list, position.x, position.y, row, column);
}

// Every frame: a finger that does not move sends no events.
void updateTouch(SDL3Mouse *mouse, SDL_Window *window)
{
	if (isSuspended())
	{
		// The system may keep the events of fingers that go while the app is away.
		if (s_phase == Phase::Dragging && mouse && window)
			sendButton(mouse, window, SDL_BUTTON_LEFT, false, s_fingers[0].x, s_fingers[0].y);
		s_phase = Phase::Idle;
		s_fingerCount = 0;
		return;
	}
	if (!mouse || !window)
		return;
	const bool held = SDL_GetTicks() - s_downTicks >= HOLD_MS;
	if (s_phase == Phase::Pending && held)
	{
		sendClick(mouse, window, SDL_BUTTON_RIGHT, s_downX, s_downY);
		s_phase = Phase::Held;
	}
	else if (s_phase == Phase::ChoosingRow)
	{
		// The list is gone, or the right click opened a player's menu on top of it.
		if (findWindow(window, s_downX, s_downY) != s_list)
			s_phase = Phase::Held;
		else if (held && !s_moved && !s_sentRightClick && !isDropDownList(s_list))
		{
			sendClick(mouse, window, SDL_BUTTON_RIGHT, s_downX, s_downY);
			s_sentRightClick = true;
		}
	}
}

} // namespace Mobile
} // namespace Platform
} // namespace GeneralsX

#endif // GX_MOBILE
