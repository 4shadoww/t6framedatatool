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

#include "viewmodel/frame_data_view_model.hpp"
#include "logging.h"

#define RESET_FRAME_DATA_MILLIS 5000

FrameDataViewModel::FrameDataViewModel(ConfigurationData *configuration) noexcept : m_configuration(configuration) {
    EventBus::subscribe<FrameDataEvent>(this);
    EventBus::subscribe<FrameDataCorrectionEvent>(this);
    EventBus::subscribe<DamageDealtEvent>(this);
    EventBus::subscribe<DistanceEvent>(this);
    EventBus::subscribe<StatusEvent>(this);
    EventBus::subscribe<GameHookedEvent>(this);
}

bool FrameDataViewModel::show_frame_data(const PlayerSide side) const {
    const ConfigurationData::Ui &ui = m_configuration->ui;
    const PlayerSide own_side = m_model.in_practice ? PlayerSide::LEFT : m_model.frame_data.player_side;
    return side == own_side ? ui.show_own_frame_data : ui.show_opponent_frame_data;
}

// Event receiver
void FrameDataViewModel::on_frame_data(const FrameDataPoint &frame_data) {
    m_model.last_update = std::chrono::steady_clock::now().time_since_epoch().count();
    m_model.frame_data = frame_data;
    m_model.corrected = false;

    const PlayerFrameData &local = frame_data.player_side == PlayerSide::LEFT ? frame_data.p1 : frame_data.p2;
    const PlayerFrameData &opponent = frame_data.player_side == PlayerSide::LEFT ? frame_data.p2 : frame_data.p1;
    log_info("local player: P%d, startup frames: %d (%d~%d), hit level: %d, damage: %u, frame advantage: %d, "
             "free frame: %u, opponent free frame: %u, KD: %d",
             frame_data.player_side == PlayerSide::LEFT ? 1 : 2,
             local.startup_frames,
             local.first_active_frame,
             local.last_active_frame,
             static_cast<int>(local.hit_level),
             local.damage,
             local.frame_advantage,
             local.free_frame,
             opponent.free_frame,
             local.knock_down);
}
void FrameDataViewModel::on_frame_data_correction(const FrameDataPoint &frame_data) {
    if (frame_data.game_frame != m_model.frame_data.game_frame &&
        frame_data.game_frame != m_model.frame_data.game_frame + 1) {
        return;
    }

    m_model.last_update = std::chrono::steady_clock::now().time_since_epoch().count();
    m_model.frame_data = frame_data;
    m_model.corrected = true;

    const PlayerFrameData &local = frame_data.player_side == PlayerSide::LEFT ? frame_data.p1 : frame_data.p2;
    const PlayerFrameData &opponent = frame_data.player_side == PlayerSide::LEFT ? frame_data.p2 : frame_data.p1;
    log_info("corrected local player: P%d, frame advantage: %d, free frame: %u, opponent free frame: %u, KD: %d",
             frame_data.player_side == PlayerSide::LEFT ? 1 : 2,
             local.frame_advantage,
             local.free_frame,
             opponent.free_frame,
             local.knock_down);
}

void FrameDataViewModel::on_damage_dealt(const uint32_t damage, const PlayerSide side) {
    m_model.last_update = std::chrono::steady_clock::now().time_since_epoch().count();
    if (side == PlayerSide::LEFT) {
        m_model.frame_data.p1.damage = damage;
    } else {
        m_model.frame_data.p2.damage = damage;
    }
}

void FrameDataViewModel::on_distance(const float distance) {
    m_model.distance = distance;
}
void FrameDataViewModel::on_player_status(const StatusEvent &status) {
    m_model.p1_status = status.p1;
    m_model.p2_status = status.p2;
    m_model.in_practice = status.in_practice;
}
void FrameDataViewModel::on_game_hooked(const bool hooked) {
    m_model.game_hooked = hooked;
}

// Accessors for view
bool FrameDataViewModel::has_frame_data() const {
    const auto now = std::chrono::steady_clock::now();
    const auto elapsed = now.time_since_epoch() - std::chrono::steady_clock::duration(m_model.last_update);
    const auto millis = std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count();

    return millis <= RESET_FRAME_DATA_MILLIS;
}
