/*
  Copyright (C) 2025 Noa-Emil Nissinen

  This program is free software: you can redistribute it and/or modify
  it under the terms of the GNU General Public License as published by
  the Free Software Foundation, either version 3 of the License, or
  (at your option) any later version.

  This program is distributed in the hope that it will be useful,
  but WITHOUT ANY WARRANTY; without even the implied warranty of
  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.    See the
  GNU General Public License for more details.

  You should have received a copy of the GNU General Public License
  along with this program.    If not, see <https://www.gnu.org/licenses/>.
*/

// DANGER: this is vibe coded

#include "platform_gui.hpp"

#include <algorithm>
#include <array>
#include <string>

#include <windows.h>

#include <GLFW/glfw3.h>
#define GLFW_EXPOSE_NATIVE_WIN32
#include "GLFW/glfw3native.h"

#include "event_bus.hpp"
#include "events.hpp"
#include "gui_constants.hpp"
#include "input_key.hpp"
#include "logging.h"

#define GAME_WINDOW_NAME L"tekken 6"

namespace {
HWND g_window;
HWND g_game_window;
HWINEVENTHOOK g_h_win_event_hook;
std::array<bool, KEY_COUNT> g_key_down{};

bool game_client_rect(RECT *const rect) {
    if (g_game_window == nullptr || rect == nullptr) {
        return false;
    }

    RECT client;
    if (GetClientRect(g_game_window, &client) == 0) {
        return false;
    }

    POINT origin = {0, 0};
    if (ClientToScreen(g_game_window, &origin) == 0) {
        return false;
    }

    rect->left = origin.x;
    rect->top = origin.y;
    rect->right = origin.x + client.right;
    rect->bottom = origin.y + client.bottom;
    return true;
}

VOID CALLBACK WinEventProc(HWINEVENTHOOK /*hWinEventHook*/,
                           DWORD event,
                           HWND hwnd,
                           LONG /*idObject*/,
                           LONG /*idChild*/,
                           DWORD /*dwEventThread*/,
                           DWORD /*dwmsEventTime*/) {
    if (hwnd != g_game_window || event != EVENT_OBJECT_LOCATIONCHANGE) {
        return;
    }

    RECT rect;
    if (!game_client_rect(&rect)) {
        return;
    }

    platform_update_ui_bounds(rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top);
}

bool window_match(const wchar_t *window_name) {
    std::wstring window_name_lower(window_name);
    std::ranges::transform(window_name_lower, window_name_lower.begin(), ::towlower);
    return wcsstr(window_name_lower.c_str(), GAME_WINDOW_NAME) != nullptr;
}

BOOL CALLBACK EnumWindowsProc(HWND hwnd, LPARAM /*lParam*/) {
    wchar_t class_name[256];
    wchar_t window_name[256];

    GetClassNameW(hwnd, class_name, sizeof(class_name) / sizeof(wchar_t));
    GetWindowTextW(hwnd, window_name, sizeof(window_name) / sizeof(wchar_t));

    if (!window_match(window_name)) {
        return TRUE;
    }

    log_info("found game window %ls, %ls", class_name, window_name);
    g_game_window = hwnd;
    return FALSE;
}

bool setup_hook() {
    CoInitialize(nullptr);
    g_h_win_event_hook = SetWinEventHook(EVENT_OBJECT_LOCATIONCHANGE,
                                         EVENT_OBJECT_LOCATIONCHANGE,
                                         nullptr,
                                         WinEventProc,
                                         0,
                                         0,
                                         WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
    return g_h_win_event_hook != nullptr;
}

HWND overlay_insert_after() {
    if (g_game_window == nullptr) {
        return HWND_TOP;
    }

    HWND const insert_after = GetWindow(g_game_window, GW_HWNDPREV);
    return insert_after != nullptr ? insert_after : HWND_TOP;
}

void raise_overlay_above_game() {
    if (g_window == nullptr || g_game_window == nullptr) {
        return;
    }

    const HWND insert_after = overlay_insert_after();
    if (insert_after == g_window) {
        return;
    }

    SetWindowPos(g_window, insert_after, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

void set_overlay_bounds(const int x, const int y, const int width, const int height) {
    const HWND insert_after = overlay_insert_after();
    if (insert_after == g_window) {
        SetWindowPos(g_window, nullptr, x, y, width, height, SWP_NOACTIVATE | SWP_NOZORDER);
        return;
    }

    SetWindowPos(g_window, insert_after, x, y, width, height, SWP_NOACTIVATE);
}

} // namespace

bool platform_make_overlay(GLFWwindow *window) {
    g_window = glfwGetWin32Window(window);
    if (g_window == nullptr) {
        log_error("failed to get Win32 window");
        return false;
    }

    SetWindowLongPtr(g_window, GWL_EXSTYLE, WS_EX_LAYERED | WS_EX_TRANSPARENT);

    // Window styles
    LONG style = GetWindowLong(g_window, GWL_STYLE);
    style &= ~(WS_CAPTION | WS_THICKFRAME | WS_MINIMIZE | WS_MAXIMIZE | WS_SYSMENU); // NOLINT
    SetWindowLong(g_window, GWL_STYLE, style);

    SetLayeredWindowAttributes(g_window, 0, 255, LWA_ALPHA);

    // Events need to be subscribed here because Windblows doesn't allow
    // another thread to subscribe events and other one to consume
    setup_hook();

    return true;
}

void platform_update_ui_bounds(const int game_x, const int game_y, const int game_width, const int game_height) {
    if (game_width <= 0 || game_height <= 0) {
        return;
    }

    set_overlay_bounds(game_x, game_y, game_width, game_height);
}

void platform_update_no_game_bounds(const int width, const int height) {
    if (width <= 0 || height <= 0) {
        return;
    }

    const int screen_height = GetSystemMetrics(SM_CYSCREEN);
    const int y = (screen_height - height) / 2;
    SetWindowPos(g_window, HWND_TOPMOST, 0, y, width, height, SWP_NOACTIVATE);
}

bool platform_find_game_window() {
    EnumWindows(EnumWindowsProc, 0);
    if (g_game_window == nullptr) {
        log_error("no game window found");
        return false;
    }

    // Get initial position
    RECT rect;
    if (!game_client_rect(&rect)) {
        return false;
    }

    platform_update_ui_bounds(rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top);
    return true;
}

void platform_focus_overlay() {
    if (g_window == nullptr) {
        return;
    }

    SetForegroundWindow(g_window);
    SetFocus(g_window);
}

void platform_focus_game() {
    if (g_game_window == nullptr) {
        return;
    }

    SetForegroundWindow(g_game_window);
    SetFocus(g_game_window);
}

void platform_update() {
    MSG msg;
    while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    raise_overlay_above_game();

    for (std::size_t i = 0; i < KEY_COUNT; i++) {
        const int vk = VK_F1 + static_cast<int>(i);
        const bool down = (static_cast<unsigned short>(GetAsyncKeyState(vk)) & 0x8000U) != 0;
        if (down != g_key_down.at(i)) {
            g_key_down.at(i) = down;
            EventBus::dispatch(KeyEvent{.key = static_cast<Key>(i), .pressed = down});
        }
    }
}
