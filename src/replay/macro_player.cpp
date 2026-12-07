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

#include "macro_player.hpp"

#include <algorithm>
#include <chrono>

#include "frame_data_analyser.hpp"
#include "input_decoding.hpp"
#include "input_dump_reader.hpp"
#include "logging.h"

namespace {

constexpr auto FRAME_POLL_INTERVAL = std::chrono::milliseconds(1);

bool is_empty(const InputDumpRecord &record) {
    return input_decoding::direction(record.raw) == InputDirection::NEUTRAL && input_decoding::buttons(record.raw) == 0;
}

} // namespace

MacroPlayer::~MacroPlayer() {
    disable();
}

bool MacroPlayer::enable() {
    if (m_gamepad) {
        return true;
    }

    m_gamepad = vgamepad_create();
    if (!m_gamepad) {
        log_error("failed to create virtual gamepad");
        return false;
    }
    return true;
}

void MacroPlayer::disable() {
    stop();
    m_gamepad.reset();
}

bool MacroPlayer::start(const std::string &path, const bool strip_empty_frames) {
    stop();

    InputDumpReader reader;
    if (!reader.open(path)) {
        log_error("failed to open macro \"%s\"", path.c_str());
        return false;
    }

    m_records.clear();
    InputDumpRecord record{};
    while (reader.read(record)) {
        m_records.push_back(record);
    }
    reader.close();

    if (m_records.empty()) {
        log_error("macro \"%s\" has no records", path.c_str());
        return false;
    }

    if (strip_empty_frames) {
        const auto first =
            std::ranges::find_if(m_records, [](const InputDumpRecord &record) { return !is_empty(record); });
        if (first == m_records.end()) {
            log_error("macro \"%s\" has no input", path.c_str());
            return false;
        }

        auto last = m_records.end();
        while (last != first && is_empty(*(last - 1))) {
            --last;
        }
        m_records = std::vector<InputDumpRecord>(first, last);
    }

    if (!m_gamepad) {
        log_error("virtual gamepad is not enabled");
        return false;
    }

    m_start_frame = FrameDataAnalyser::current_frame();
    m_first_record_frame = m_records.front().game_frame;
    apply(m_records.front());

    m_playing = true;
    m_thread = std::thread(&MacroPlayer::run, this);
    return true;
}

void MacroPlayer::stop() {
    m_playing = false;
    if (m_thread.joinable()) {
        m_thread.join();
    }

    if (m_gamepad) {
        (void) vgamepad_set_state(m_gamepad.get(), VGamepadState{.direction = 0, .buttons = 0});
    }

    m_records.clear();
}

bool MacroPlayer::is_playing() const {
    return m_playing.load();
}

void MacroPlayer::run() {
    std::size_t index = 0;
    uint32_t last_frame = m_start_frame;

    while (m_playing.load()) {
        const uint32_t frame = FrameDataAnalyser::current_frame();

        if (frame < m_start_frame) {
            break;
        }

        if (frame != last_frame) {
            last_frame = frame;
            const uint32_t relative = frame - m_start_frame;
            while (index < m_records.size()) {
                const uint32_t record_relative = m_records.at(index).game_frame - m_first_record_frame;
                if (record_relative > relative) {
                    break;
                }
                apply(m_records.at(index));
                index++;
            }

            if (index >= m_records.size()) {
                const uint32_t last_relative = m_records.back().game_frame - m_first_record_frame;
                if (relative > last_relative) {
                    break;
                }
            }
        }

        std::this_thread::sleep_for(FRAME_POLL_INTERVAL);
    }

    cleanup();
}

void MacroPlayer::apply(const InputDumpRecord &record) {
    if (!m_gamepad) {
        return;
    }

    // TODO: mirror BACK/FORWARD when the character is on the other side.
    const VGamepadState state{
        .direction = static_cast<uint8_t>(input_decoding::direction(record.raw)),
        .buttons = input_decoding::buttons(record.raw),
    };
    (void) vgamepad_set_state(m_gamepad.get(), state);
}

void MacroPlayer::cleanup() {
    if (m_gamepad) {
        (void) vgamepad_set_state(m_gamepad.get(), VGamepadState{.direction = 0, .buttons = 0});
    }
    m_playing = false;
}
