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

#ifndef GAME_ATTACH_RESULT_HPP
#define GAME_ATTACH_RESULT_HPP

#include <cstdint>

enum class GameAttachResult : uint8_t {
    NONE,
    PROCESS_NOT_FOUND,
    MEMORY_READ_FAILED,
    ANALYSER_INIT_FAILED,
    ANALYSER_RUNTIME_FAILED,
    WINDOW_NOT_FOUND,
};

GameAttachResult parse_game_attach_result(int result);
const char *game_attach_result_text(GameAttachResult error);

#endif
