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

#include "logging.h"

VGamepadPtr vgamepad_create() {
    log_error("vgamepad is not implemented on Windows");
    return {};
}

void vgamepad_destroy(VGamepadHandle * /*handle*/) {}

void VGamepadDeleter::operator()(VGamepadHandle *const handle) const {
    vgamepad_destroy(handle);
}

bool vgamepad_set_state(VGamepadHandle * /*handle*/, const VGamepadState & /*state*/) {
    return false;
}

bool vgamepad_available() {
    return false;
}
