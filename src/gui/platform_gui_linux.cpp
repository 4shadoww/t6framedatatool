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


#include "platform_gui.hpp"

#include <array>
#include <cstring>

#include <GLFW/glfw3.h>
#define GLFW_EXPOSE_NATIVE_X11
#include "GLFW/glfw3native.h"

#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/keysym.h>

#include "event_bus.hpp"
#include "events.hpp"
#include "gui_constants.hpp"
#include "input_key.hpp"
#include "logging.h"

namespace {
Window g_window;
Window g_game_window;
Display *g_display;
Display *g_event_display;
std::array<bool, KEY_COUNT> g_key_down{};

int handle_x_error(Display * /*display*/, XErrorEvent *const event) { // NOLINT(misc-const-correctness)
    log_warn("X11 error %d for resource 0x%lx", event->error_code, event->resourceid);
    return 0;
}

Window top_level_window(Window window) {
    const Window root = DefaultRootWindow(g_display);
    Window current = window;

    while (current != 0) {
        Window root_return = 0;
        Window parent_return = 0;
        Window *children = nullptr;
        unsigned int child_count = 0;
        if (XQueryTree(g_display, current, &root_return, &parent_return, &children, &child_count) == 0) {
            return 0;
        }
        if (children != nullptr) {
            XFree(children);
        }
        if (parent_return == root || parent_return == 0) {
            return current;
        }
        current = parent_return;
    }

    return 0;
}

void raise_overlay_above_game() {
    if (g_game_window == 0) {
        XMapRaised(g_display, g_window);
        return;
    }

    const Window sibling = top_level_window(g_game_window);
    if (sibling == 0) {
        g_game_window = 0;
        XMapRaised(g_display, g_window);
        return;
    }

    XWindowChanges changes{};
    changes.sibling = sibling;
    changes.stack_mode = Above;
    XMapWindow(g_display, g_window);
    XConfigureWindow(g_display, g_window, CWSibling | CWStackMode, &changes);
}

char *read_string_property(const Window window, const char *const property_name, unsigned long *const len) {
    const Atom prop = XInternAtom(g_display, property_name, False);
    Atom type = 0;
    int form = 0;
    unsigned long remain = 0;
    unsigned char *list = nullptr;

    if (XGetWindowProperty(g_display, window, prop, 0, 1024, False, XA_STRING, &type, &form, len, &remain, &list) !=
        Success) {
        log_error("failed to read window property %s", property_name);
        *len = 0;
        return nullptr;
    }

    return (char *) list; // NOLINT
}

// WM_CLASS is two NUL-separated strings (instance, then class). AppImage sets
// instance to "AppRun.wrapped" and class to "RPCS3", so both have to be searched.
bool property_contains(const char *const value, const unsigned long len, const char *const needle) {
    if (value == nullptr || needle == nullptr || len == 0) {
        return false;
    }

    const char *cursor = value;
    const char *const end = value + len;
    while (cursor < end) {
        if (*cursor != '\0' && strcasestr(cursor, needle) != nullptr) {
            return true;
        }

        while (cursor < end && *cursor != '\0') {
            cursor++;
        }
        if (cursor < end) {
            cursor++;
        }
    }

    return false;
}

Window *get_windows(unsigned long *const len) {
    const Atom prop = XInternAtom(g_display, "_NET_CLIENT_LIST", False);
    Atom type = 0;
    int form = 0;
    unsigned long remain = 0;
    unsigned char *list = nullptr;

    if (XGetWindowProperty(g_display,
                           XDefaultRootWindow(g_display),
                           prop,
                           0,
                           1024,
                           False,
                           XA_WINDOW,
                           &type,
                           &form,
                           len,
                           &remain,
                           &list) != Success) {
        log_error("failed to get window list");
        return nullptr;
    }
    return (Window *) list; // NOLINT
}
bool window_match(const char *const window_class,
                  const unsigned long class_len,
                  const char *const window_name,
                  const unsigned long name_len) {
    if (!property_contains(window_class, class_len, RPSC3_CLASS)) {
        return false;
    }

    if (!property_contains(window_name, name_len, RPSC3_NAME)) {
        return false;
    }

    return true;
}
} // namespace

bool platform_make_overlay(GLFWwindow *const window) {
    XSetErrorHandler(handle_x_error);
    g_display = glfwGetX11Display();
    if (g_display == nullptr) {
        log_error("failed to get GLFW X11 display");
        return false;
    }

    g_event_display = XOpenDisplay(nullptr);

    if (g_event_display == nullptr) {
        log_error("failed to get display X11 display");
        return false;
    }

    g_window = glfwGetX11Window(window);
    if (g_window == 0) {
        log_error("failed to get X11 window");
        return false;
    }

    // Set override_redirect true to make WM not manage this window
    XSetWindowAttributes attrs;
    attrs.override_redirect = True;
    XChangeWindowAttributes(g_display, g_window, CWOverrideRedirect, &attrs);
    XMapWindow(g_display, g_window);

    return true;
}

void platform_update_ui_bounds(const int game_x, const int game_y, const int game_width, const int game_height) {
    if (game_width <= 0 || game_height <= 0) {
        return;
    }

    XMoveResizeWindow(g_display, g_window, game_x, game_y, (unsigned int) game_width, (unsigned int) game_height);
    raise_overlay_above_game();
}

void platform_update_no_game_bounds(const int width, const int height) {
    if (width <= 0 || height <= 0) {
        return;
    }

    const int screen_height = DisplayHeight(g_display, DefaultScreen(g_display));
    const int y = (screen_height - height) / 2;
    XMoveResizeWindow(g_display, g_window, 0, y, (unsigned int) width, (unsigned int) height);
    XMapRaised(g_display, g_window);
}

bool platform_find_game_window() {
    unsigned long len = 0;

    Window *const windows = get_windows(&len);

    if (windows == nullptr) {
        return false;
    }

    bool found = false;
    for (unsigned long i = 0; i < len; i++) {
        unsigned long class_len = 0;
        unsigned long name_len = 0;
        char *const window_class = read_string_property(windows[i], "WM_CLASS", &class_len);
        char *const window_name = read_string_property(windows[i], "WM_NAME", &name_len);
        if (window_match(window_class, class_len, window_name, name_len)) {
            log_info("found game window %s, %s", window_class, window_name);
            g_game_window = windows[i];
            found = true;
        }

        if (window_class != nullptr) {
            XFree(window_class);
        }
        if (window_name != nullptr) {
            XFree(window_name);
        }
        if (found) {
            break;
        }
    }

    XFree(windows);

    if (!found) {
        log_error("no game window found");
        return false;
    }

    XSelectInput(g_event_display, g_game_window, StructureNotifyMask);

    XWindowAttributes xwa;
    XGetWindowAttributes(g_display, g_game_window, &xwa);
    platform_update_ui_bounds(xwa.x, xwa.y, xwa.width, xwa.height);
    return true;
}

void platform_focus_overlay() {
    if (g_display == nullptr || g_window == 0) {
        return;
    }

    XSetInputFocus(g_display, g_window, RevertToParent, CurrentTime);
    XFlush(g_display);
}

void platform_focus_game() {
    if (g_display == nullptr || g_game_window == 0) {
        return;
    }

    XSetInputFocus(g_display, g_game_window, RevertToParent, CurrentTime);
    XFlush(g_display);
}

void platform_update() {
    if (g_event_display == nullptr) {
        log_error("no event display");
        return;
    }

    while (XPending(g_event_display) > 0) {
        XEvent e;
        XNextEvent(g_event_display, &e);

        if (e.type == DestroyNotify && e.xdestroywindow.window == g_game_window) {
            g_game_window = 0;
            continue;
        }

        if (e.type == ConfigureNotify && e.xconfigure.window == g_game_window) {
            const XConfigureEvent xce = e.xconfigure;
            platform_update_ui_bounds(xce.x, xce.y, xce.width, xce.height);
        }
    }

    if (g_game_window != 0) {
        raise_overlay_above_game();
    }

    std::array<char, 32> keys{};
    XQueryKeymap(g_event_display, keys.data());

    for (std::size_t i = 0; i < KEY_COUNT; i++) {
        const KeySym sym = XK_F1 + static_cast<KeySym>(i);
        const KeyCode code = XKeysymToKeycode(g_event_display, sym);
        if (code == 0) {
            continue;
        }

        const auto index = static_cast<std::size_t>(code) / 8U;
        const auto bit = static_cast<unsigned char>(1U << (static_cast<unsigned int>(code) % 8U));
        const bool down = (static_cast<unsigned char>(keys.at(index)) & bit) != 0;
        if (down != g_key_down.at(i)) {
            g_key_down.at(i) = down;
            EventBus::dispatch(KeyEvent{.key = static_cast<Key>(i), .pressed = down});
        }
    }
}
