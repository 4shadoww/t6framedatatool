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

#ifndef VGAMEPAD_HPP
#define VGAMEPAD_HPP

#include <cstdint>
#include <memory>

// Direction uses the InputDirection bit layout. Buttons use bits 0-3.
struct VGamepadState {
    uint8_t direction;
    uint8_t buttons;
};

struct VGamepadHandle;

void vgamepad_destroy(VGamepadHandle *handle);

struct VGamepadDeleter {
    void operator()(VGamepadHandle *handle) const;
};

using VGamepadPtr = std::unique_ptr<VGamepadHandle, VGamepadDeleter>;

VGamepadPtr vgamepad_create();
bool vgamepad_set_state(VGamepadHandle *handle, const VGamepadState &state);
bool vgamepad_available();

#endif
