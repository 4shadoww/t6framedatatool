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

#include "viewmodel/no_game_view_model.hpp"

#include "event_bus.hpp"

NoGameViewModel::NoGameViewModel() noexcept {
    EventBus::subscribe<GameHookedEvent>(this);
}

void NoGameViewModel::on_game_hooked(const bool hooked) {
    m_model.game_hooked = hooked;
    if (hooked) {
        m_model.attach_result = GameAttachResult::NONE;
    }
}

void NoGameViewModel::on_not_hooked(const GameAttachResult result) {
    m_model.game_hooked = false;
    m_model.attach_result = result;
}
