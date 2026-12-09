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

#include "game_attach_result.hpp"

#include "memory_reader_types.h"

GameAttachResult parse_game_attach_result(const int result) {
    switch (result) {
    case MR_INIT_OK:
        return GameAttachResult::NONE;
    case MR_INIT_PROCESS_NOT_FOUND:
        return GameAttachResult::PROCESS_NOT_FOUND;
    case MR_INIT_READ_ERROR:
        return GameAttachResult::MEMORY_READ_FAILED;
    default:
        return GameAttachResult::ANALYSER_INIT_FAILED;
    }
}

const char *game_attach_result_text(const GameAttachResult error) {
    switch (error) {
    case GameAttachResult::NONE:
        return "Unknown state";
    case GameAttachResult::PROCESS_NOT_FOUND:
        return "RPCS3 process not found";
    case GameAttachResult::MEMORY_READ_FAILED:
        return "Could not read game memory";
    case GameAttachResult::ANALYSER_INIT_FAILED:
        return "Analyser could not be initialised";
    case GameAttachResult::ANALYSER_RUNTIME_FAILED:
        return "Analyser stopped";
    case GameAttachResult::WINDOW_NOT_FOUND:
        return "Game window not found";
    }

    return "";
}
