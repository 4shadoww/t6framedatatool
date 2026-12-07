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

#ifndef MACRO_PLAYER_HPP
#define MACRO_PLAYER_HPP

#include <atomic>
#include <cstdint>
#include <string>
#include <thread>
#include <vector>

#include "input_dumper.h"
#include "vgamepad.hpp"

class MacroPlayer {
public:
    MacroPlayer() = default;
    ~MacroPlayer();

    MacroPlayer(const MacroPlayer &) = delete;
    MacroPlayer &operator=(const MacroPlayer &) = delete;
    MacroPlayer(MacroPlayer &&) = delete;
    MacroPlayer &operator=(MacroPlayer &&) = delete;

    bool enable();
    void disable();
    bool start(const std::string &path, bool strip_empty_frames);
    void stop();
    [[nodiscard]] bool is_playing() const;

private:
    void run();
    void apply(const InputDumpRecord &record);
    void cleanup();

    std::vector<InputDumpRecord> m_records;
    std::thread m_thread;
    std::atomic<bool> m_playing{false};
    VGamepadPtr m_gamepad;
    uint32_t m_start_frame = 0;
    uint32_t m_first_record_frame = 0;
};

#endif
