/*
  Copyright (C) 2026 Noa-Emil Nissinen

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

#include "vgamepad.hpp"

#include <array>
#include <cerrno>
#include <cstdio>
#include <cstring>

#include <fcntl.h>
#include <linux/uinput.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include "logging.h"

namespace {

constexpr uint8_t DIRECTION_UP = 1U;
constexpr uint8_t DIRECTION_DOWN = 2U;
constexpr uint8_t DIRECTION_BACK = 4U;
constexpr uint8_t DIRECTION_FORWARD = 8U;

constexpr std::array<int, 4> BUTTON_KEYS = {BTN_WEST, BTN_NORTH, BTN_SOUTH, BTN_EAST};
constexpr int BUTTON_COUNT = 4;

bool emit_event(const int fd, const uint16_t type, const uint16_t code, const int32_t value) {
    struct input_event event{};
    event.type = type;
    event.code = code;
    event.value = value;
    return write(fd, &event, sizeof(event)) == static_cast<ssize_t>(sizeof(event));
}

} // namespace

struct VGamepadHandle {
    int fd;
    int hat_x;
    int hat_y;
    uint8_t buttons;
};

VGamepadPtr vgamepad_create() {
    const int fd = open("/dev/uinput", O_WRONLY | O_NONBLOCK);
    if (fd < 0) {
        log_error("failed to open /dev/uinput: %s", std::strerror(errno));
        return {};
    }

    const auto set_bit = [fd](const unsigned long request, const int value) { return ioctl(fd, request, value) == 0; };

    bool configured = set_bit(UI_SET_EVBIT, EV_KEY) && set_bit(UI_SET_EVBIT, EV_ABS) && set_bit(UI_SET_EVBIT, EV_SYN);
    for (const int key : BUTTON_KEYS) {
        configured = configured && set_bit(UI_SET_KEYBIT, key);
    }
    configured = configured && set_bit(UI_SET_ABSBIT, ABS_HAT0X) && set_bit(UI_SET_ABSBIT, ABS_HAT0Y);

    if (!configured) {
        log_error("failed to configure uinput device");
        close(fd);
        return {};
    }

    struct uinput_setup setup{};
    setup.id.bustype = BUS_USB;
    setup.id.vendor = 0x1234;
    setup.id.product = 0x5678;
    setup.id.version = 1;
    const int written = std::snprintf(setup.name, UINPUT_MAX_NAME_SIZE, "Tekken Macro Pad");
    if (written < 0 || written >= UINPUT_MAX_NAME_SIZE) {
        log_error("failed to set uinput device name");
        close(fd);
        return {};
    }

    if (ioctl(fd, UI_DEV_SETUP, &setup) < 0 || ioctl(fd, UI_DEV_CREATE) < 0) {
        log_error("failed to create uinput device: %s", std::strerror(errno));
        close(fd);
        return {};
    }

    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    return VGamepadPtr(new VGamepadHandle{.fd = fd, .hat_x = 0, .hat_y = 0, .buttons = 0});
}

// NOLINTNEXTLINE(misc-const-correctness)
void vgamepad_destroy(VGamepadHandle *const handle) {
    if (handle == nullptr) {
        return;
    }

    (void) ioctl(handle->fd, UI_DEV_DESTROY);
    close(handle->fd);
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    delete handle;
}

void VGamepadDeleter::operator()(VGamepadHandle *const handle) const {
    vgamepad_destroy(handle);
}

bool vgamepad_set_state(VGamepadHandle *const handle, const VGamepadState &state) {
    if (handle == nullptr) {
        return false;
    }

    int hat_x = 0;
    int hat_y = 0;
    if ((state.direction & DIRECTION_FORWARD) != 0) {
        hat_x = 1;
    } else if ((state.direction & DIRECTION_BACK) != 0) {
        hat_x = -1;
    }
    if ((state.direction & DIRECTION_DOWN) != 0) {
        hat_y = 1;
    } else if ((state.direction & DIRECTION_UP) != 0) {
        hat_y = -1;
    }

    bool ok = true;
    if (hat_x != handle->hat_x) {
        ok = emit_event(handle->fd, EV_ABS, ABS_HAT0X, hat_x) && ok;
        handle->hat_x = hat_x;
    }
    if (hat_y != handle->hat_y) {
        ok = emit_event(handle->fd, EV_ABS, ABS_HAT0Y, hat_y) && ok;
        handle->hat_y = hat_y;
    }

    for (int i = 0; i < BUTTON_COUNT; i++) {
        const uint32_t mask = 1U << static_cast<uint32_t>(i);
        const bool pressed = (static_cast<uint32_t>(state.buttons) & mask) != 0;
        const bool was_pressed = (static_cast<uint32_t>(handle->buttons) & mask) != 0;
        if (pressed != was_pressed) {
            const int key = BUTTON_KEYS.at(static_cast<std::size_t>(i));
            ok = emit_event(handle->fd, EV_KEY, static_cast<uint16_t>(key), pressed ? 1 : 0) && ok;
        }
    }
    handle->buttons = state.buttons;

    ok = emit_event(handle->fd, EV_SYN, SYN_REPORT, 0) && ok;
    return ok;
}

bool vgamepad_available() {
    return access("/dev/uinput", W_OK) == 0;
}
