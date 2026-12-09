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

#ifndef NO_GAME_VIEW_MODEL_HPP
#define NO_GAME_VIEW_MODEL_HPP

#include "events.hpp"
#include "game_attach_result.hpp"

struct NoGameModel {
    bool game_hooked;
    GameAttachResult attach_result;
};

class NoGameViewModel {
public:
    NoGameViewModel() noexcept;

    void on_event(const GameHookedEvent & /*event*/) {
        on_game_hooked(true);
    }

    void on_game_hooked(bool hooked);
    void on_not_hooked(GameAttachResult result);

    [[nodiscard]] bool is_game_hooked() const {
        return m_model.game_hooked;
    }
    [[nodiscard]] GameAttachResult game_attach_result() const {
        return m_model.attach_result;
    }

private:
    NoGameModel m_model{};
};

#endif
