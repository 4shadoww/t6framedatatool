/*
  Copyright (C) 2025 Noa-Emil Nissinen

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

#include "frame_data_analyser.hpp"

#include "event_bus.hpp"

#include "frame_data_defs.hpp"
#include "input_decoding.hpp"
#include "refl_struct.h"
#include "ring_buffer.hpp"

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <sstream>
#include <thread>

#include "frame_dumper.h"
#include "game_state_reader.h"
#include "input_dumper.h"
#include "logging.h"
#include "memory_reader_types.h"


// Constants

// Poll the game frame counter at 1 kHz; the full state is read only when the
// frame counter changes.
#define TICK_LENGTH 1000000

// Ten seconds of frames
#define FRAME_BUFFER_SIZE (size_t) (60 * 10)

//// frame_data_analyser
///
volatile bool FrameDataAnalyser::m_stop = false;

std::atomic<uint32_t> FrameDataAnalyser::m_current_frame{0};

RingBuffer<GameFrame> FrameDataAnalyser::m_frame_buffer(FRAME_BUFFER_SIZE);

AttackChain FrameDataAnalyser::m_p1_chain{};

AttackChain FrameDataAnalyser::m_p2_chain{};

bool FrameDataAnalyser::m_logging = false;

int FrameDataAnalyser::m_last_player_intent = 0;

PlayerSide FrameDataAnalyser::m_player_side = PlayerSide::LEFT;

bool FrameDataAnalyser::m_in_practice = false;

void FrameDataAnalyser::log_frame() {
    const GameFrame *const state = m_frame_buffer.head();

    std::stringstream stream;
    stream << "FRAME: " << state->game_frame << std::endl
           << "P1 last action: " << state->p1.frames_last_action << std::endl
           << "P1 recovery frames: " << state->p1.recovery_frames << std::endl
           << "P1 connection: " << (bool) state->p1.connection << std::endl
           << "P1 intent: " << state->p1.intent << std::endl
           << "P1 move: " << state->p1.move_id << std::endl
           << "P1 state: " << state->p1.state << std::endl
           << "P1 position: " << state->p1.position.x << ", " << state->p1.position.y << ", " << state->p1.position.z
           << std::endl
           << "P1 attack seq: " << state->p1.attack_seq << std::endl
           << "P1 move index: " << state->p1.move.index << std::endl
           << "P1 hit level: " << state->p1.move.hit_level << std::endl
           << "P1 damage: " << state->p1.move.damage << std::endl
           << "P1 throw damage: " << state->p1.throw_damage << std::endl
           << "P1 move start: " << state->p1.move.start_frame << std::endl
           << "P1 idle starting_frame: " << state->p1.move.cancel_startup << std::endl
           << "P1 string next: " << state->p1.move.string_next << std::endl
           << "P1 chain start: " << m_p1_chain.start_frame << std::endl
           << "P1 anim start: " << m_p1_chain.anim_start << std::endl
           << "P2 last action: " << state->p2.frames_last_action << std::endl
           << "P2 recovery frames: " << state->p2.recovery_frames << std::endl
           << "P2 connection: " << (bool) state->p2.connection << std::endl
           << "P2 intent: " << state->p2.intent << std::endl
           << "P2 move: " << state->p2.move_id << std::endl
           << "P2 state: " << state->p2.state << std::endl
           << "P2 position: " << state->p2.position.x << ", " << state->p2.position.y << ", " << state->p2.position.z
           << std::endl
           << "P2 attack seq: " << state->p2.attack_seq << std::endl
           << "P2 move index: " << state->p2.move.index << std::endl
           << "P2 hit level: " << state->p2.move.hit_level << std::endl
           << "P2 damage: " << state->p2.move.damage << std::endl
           << "P2 throw damage: " << state->p2.throw_damage << std::endl
           << "P2 move start: " << state->p2.move.start_frame << std::endl
           << "P2 idle starting_frame: " << state->p2.move.cancel_startup << std::endl
           << "P2 string next: " << state->p2.move.string_next << std::endl
           << "P2 chain start: " << m_p2_chain.start_frame << std::endl
           << "P2 anim start: " << m_p2_chain.anim_start << std::endl;

    log_info(stream.str().c_str());
}

const char *FrameDataAnalyser::player_status(const PlayerState state) {
    static const char STANDING[] = "Standing";
    static const char CROUCH[] = "Crouch";
    static const char CROUCHING[] = "Crouching";
    static const char JUMPING[] = "Jumping";
    static const char AIRBORNE[] = "Airborne";
    static const char GROUNDED[] = "Grounded";
    static const char UNDETERMINABLE[] = "Undeterminable";

    switch (state) {
    case PlayerState::STANDING:
    case PlayerState::STANDING_TRAINING:
    case PlayerState::MOVE_BACKWARDS:
    case PlayerState::MOVE_FORWARDS:
    case PlayerState::DASH_BACKWARDS:
    case PlayerState::DASH_FORWARDS:
    case PlayerState::MOVE:
    case PlayerState::RECOVER1:
    case PlayerState::RECOVER2:
    case PlayerState::STRING:
    case PlayerState::STANDING_HIT:
    case PlayerState::CROUCH_DASH_JUMP:
    case PlayerState::POWER_STANCE:
    case PlayerState::SPINNING1:
    case PlayerState::SPINNING2:
    case PlayerState::SPIN_TO_STANDUP:
    case PlayerState::TRANSITION1:
    case PlayerState::TRANSITION2:
    case PlayerState::UNBLOCKABLE1:
    case PlayerState::UNBLOCKABLE2:
    case PlayerState::SLIDE1:
    case PlayerState::SLIDE2:
    case PlayerState::STAND_SWORD:
    case PlayerState::DES1_STANDING:
    case PlayerState::DES2_STANDING:
    case PlayerState::DES3_STANDING:
        return STANDING;
    case PlayerState::CROUCH:
    case PlayerState::AOP_CROUCH:
    case PlayerState::SITTING:
        return CROUCH;
    case PlayerState::CROUCHING:
    case PlayerState::CROUCHING_TRAINING:
    case PlayerState::AOP_CROUCHING1:
    case PlayerState::AOP_CROUCHING2:
    case PlayerState::CROUCHING_ATTACK:
    case PlayerState::CROUCHING_BACKWARDS:
    case PlayerState::CROUCHING_FORWARDS:
    case PlayerState::JIR_FLIP1:
    case PlayerState::JIR_FLIP2:
        return CROUCHING;
    case PlayerState::JUMPING:
    case PlayerState::JUMPING_FORWARDS:
    case PlayerState::JUMPING_BACKWARDS:
    case PlayerState::JIR_JUMP:
        return JUMPING;
    case PlayerState::AIRBORNE1:
    case PlayerState::AIRBORNE2:
    case PlayerState::DRAGONFLY:
        return AIRBORNE;
    case PlayerState::GROUNDED1:
    case PlayerState::GROUNDED2:
        return GROUNDED;
    case PlayerState::UNKNOWN:
        break;
    }

    if (m_last_player_intent != (int) state) {
        log_debug("unknown player status %d", state);
        m_last_player_intent = (int) state;
    }

    return UNDETERMINABLE;
}

bool FrameDataAnalyser::is_knockdown(const PlayerFrame *const player_frame) {
    switch ((PlayerState) player_frame->state) {
    case PlayerState::AIRBORNE1:
    case PlayerState::AIRBORNE2:
    case PlayerState::GROUNDED1:
    case PlayerState::GROUNDED2:
        return true;

    default:
        return false;
    }
}

bool FrameDataAnalyser::is_throw_move(const PlayerFrame *const player_frame) {
    constexpr uint32_t THROW_HITLEVEL_FLAG = 0x00400000;
    return (player_frame->move.hitlevel & THROW_HITLEVEL_FLAG) != 0 ||
           player_frame->move.hit_level == static_cast<uint32_t>(HitLevel::THROW);
}

// Updates the chain when a move became current on this frame.
// A move is chained when it was entered from an attack that had not reached
// its idle cancel yet, or through an automatic string cancel.
void FrameDataAnalyser::track_chain(const PlayerFrame *const previous,
                                    const PlayerFrame *const current,
                                    AttackChain *const chain,
                                    const uint32_t game_frame) {
    if (current->move.index < 0 || current->move.start_frame != game_frame) {
        return;
    }

    const bool previous_attack = previous->move.index >= 0 && previous->move.hitlevel != 0;
    const bool auto_string = previous_attack && previous->move.string_next == current->move.index;
    const bool cancelled = previous_attack && (game_frame - previous->move.start_frame) < previous->move.cancel_startup;
    const bool chained = chain->start_frame != 0 && (auto_string || cancelled);

    if (!is_throw_move(current)) {
        report_replaced_string(previous, current, chain, auto_string);
    }

    if (!chained || left_before_hitbox(previous, current, chain, auto_string, game_frame)) {
        if (current->move.hitlevel == 0) {
            *chain = {};
            return;
        }
        *chain = {};
        chain->start_frame = game_frame;
        if (m_logging) {
            log_info("MARK STARTUP P%d: %u", chain == &m_p1_chain ? 1 : 2, game_frame);
        }
    }

    if (current->move.hit_level != 0) {
        chain->hit_level = static_cast<HitLevel>(current->move.hit_level);
        if (chain->start_frame == game_frame) {
            chain->damage = current->move.damage;
        }
    }

    // The animation frame continues only through an automatic string in the same animation
    if (!auto_string || previous->move.anim_addr != current->move.anim_addr) {
        chain->anim_start = game_frame;
    }
}

void FrameDataAnalyser::track_chains() {
    const GameFrame *const current = m_frame_buffer.head();
    const GameFrame *const previous = m_frame_buffer.get_from_head(1);

    if (current == previous || previous == nullptr) {
        return;
    }

    track_chain(&previous->p1, &current->p1, &m_p1_chain, current->game_frame);
    track_chain(&previous->p2, &current->p2, &m_p2_chain, current->game_frame);
}

void FrameDataAnalyser::report_throw_connection(const PlayerFrame *const attacker,
                                                const PlayerFrame *const defender,
                                                AttackChain *const chain,
                                                const bool p2) {
    if (!is_throw_move(attacker) || chain->reported || chain->first_connection == 0) {
        return;
    }

    chain->defender_free = chain->connection_frame + defender->recovery_frames;
    report_chain(chain, p2, attacker->recovery_frames);
}

void FrameDataAnalyser::report_throw_connections() {
    const GameFrame *const current = m_frame_buffer.head();
    report_throw_connection(&current->p1, &current->p2, &m_p1_chain, false);
    report_throw_connection(&current->p2, &current->p1, &m_p2_chain, true);
}

bool FrameDataAnalyser::new_connection(const PlayerFrame *const previous, const PlayerFrame *const current) {
    return previous->connection == 0 && current->connection != 0;
}

// The previous hitbox never came out and the follow-up is another attack
bool FrameDataAnalyser::left_before_hitbox(const PlayerFrame *const previous,
                                           const PlayerFrame *const current,
                                           const AttackChain *const chain,
                                           const bool auto_string,
                                           const uint32_t game_frame) {
    return previous->move.index >= 0 && previous->move.hitlevel != 0 && chain->first_connection == 0 && !auto_string &&
           current->move.hitlevel != 0 && previous->move.first_active_frame != 0 &&
           previous->move.anim_addr != current->move.anim_addr &&
           (game_frame - previous->move.start_frame) < previous->move.first_active_frame;
}

// The automatic string did not continue, so the recorded hit is the finisher
void FrameDataAnalyser::report_replaced_string(const PlayerFrame *const previous,
                                               const PlayerFrame *const current,
                                               AttackChain *const chain,
                                               const bool auto_string) {
    if (chain->first_connection == 0 || chain->reported || auto_string) {
        return;
    }

    uint32_t recovery = previous->move.cancel_startup;
    if (current->move.hitlevel == 0 && current->move.cancel_startup != 0) {
        // A shared animation stores the idle from the animation start.
        // A different animation stores it from the move that just started.
        if (current->move.anim_addr == previous->move.anim_addr) {
            recovery = current->move.cancel_startup;
        } else if (current->move.start_frame >= chain->anim_start) {
            recovery = current->move.start_frame - chain->anim_start + current->move.cancel_startup;
        }
    }
    report_chain(chain, chain == &m_p2_chain, recovery);
}

// Frame advantage from the idle cancel of the finisher and the recovery of the
// defender recorded on the last connection
void FrameDataAnalyser::report_chain(AttackChain *const chain, const bool p2, const uint32_t recovery) {
    const uint32_t attacker_free = chain->hit_start_frame + recovery;
    const int32_t frame_advantage = (int32_t) chain->defender_free - (int32_t) attacker_free;

    const struct PlayerFrameData attacker_data = {
        .startup_frames = (int32_t) chain->hit_first_active,
        .first_active_frame = chain->hit_first_active,
        .last_active_frame = chain->hit_last_active,
        .hit_level = chain->hit_level,
        .damage = chain->hit_damage,
        .frame_advantage = frame_advantage,
        .knock_down = chain->knock_down,
        .is_attacker = true,
        .free_frame = attacker_free,
    };

    const struct PlayerFrameData defender = {
        .startup_frames = 0,
        .first_active_frame = 0,
        .last_active_frame = 0,
        .hit_level = HitLevel::NONE,
        .damage = 0,
        .frame_advantage = -frame_advantage,
        .knock_down = chain->knock_down,
        .is_attacker = false,
        .free_frame = chain->defender_free,
    };

    const struct FrameDataPoint data_point = {
        .p1 = p2 ? defender : attacker_data,
        .p2 = p2 ? attacker_data : defender,
        .player_side = m_player_side,
        .game_frame = m_frame_buffer.head()->game_frame,
    };

    chain->reported = true;
    chain->reported_data = data_point;
    chain->has_reported_data = true;
    EventBus::dispatch(FrameDataEvent{data_point});
}

// Records the defender's recovery on a hit. Called before the chain is updated
// for this frame, so the chain still describes the move that was active when
// the hit landed.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
void FrameDataAnalyser::calculate_connection(const GameFrame *const previous,
                                             const GameFrame *const current,
                                             const bool p2) {
    const PlayerFrame *attacker = p2 ? &current->p2 : &current->p1;
    const PlayerFrame *const defender = p2 ? &current->p1 : &current->p2;
    AttackChain *const chain = p2 ? &m_p2_chain : &m_p1_chain;
    const uint32_t frame = current->game_frame;

    // A cancel fired on the hit frame, the connecting move is the previous one.
    // A throw connects on its start frame, so keep the current move.
    const bool current_throw = is_throw_move(attacker);
    if (!current_throw && attacker->move.start_frame == frame) {
        attacker = p2 ? &previous->p2 : &previous->p1;
    }
    const bool throw_move = is_throw_move(attacker);

    chain->hit_start_frame = chain->anim_start;
    chain->hit_first_active = attacker->move.first_active_frame;
    chain->hit_last_active = attacker->move.last_active_frame;
    chain->hit_damage = attacker->move.damage;

    const uint32_t first_active = attacker->move.first_active_frame;
    if (!throw_move && chain->first_connection == 0 && first_active != 0 && frame >= first_active) {
        const uint32_t active_start = attacker->move.start_frame + first_active;
        if (frame < active_start) {
            chain->hit_start_frame = frame - first_active;
        }
    }

    if (m_logging) {
        const PlayerFrame *const previous_defender = p2 ? &previous->p1 : &previous->p2;
        log_info("MARK CONNECTION P%d: %u", p2 ? 2 : 1, frame);
        log_info("CONNECTION P%d frame %u attacker state %d move index %d hit level %u damage %u defender state %d "
                 "previous state %d move index %d start %u cancel %u",
                 p2 ? 2 : 1,
                 frame,
                 attacker->state,
                 attacker->move.index,
                 attacker->move.hit_level,
                 attacker->move.damage,
                 defender->state,
                 previous_defender->state,
                 defender->move.index,
                 defender->move.start_frame,
                 defender->move.cancel_startup);
    }
    log_current_move_hit_conditions(p2 ? 2 : 1, frame, attacker->move.index);

    if (chain->start_frame == 0 || attacker->move.index < 0) {
        log_debug("connection without tracked attack");
        return;
    }

    // Throws have no normal defender move
    if (!throw_move && defender->move.index < 0) {
        log_debug("connection without defender move");
        return;
    }

    if (chain->first_connection == 0) {
        chain->first_connection = frame;
    }

    chain->connection_frame = frame;
    chain->connection_move_index = attacker->move.index;
    chain->reaction_logged = false;

    int reaction_idle = -1;
    if (!throw_move && defender->move.index >= 0 && defender->move.start_frame >= chain->connection_frame) {
        reaction_idle = log_connection_reaction(p2 ? 2 : 1,
                                                attacker->move.index,
                                                frame,
                                                defender->move.index,
                                                defender->move.start_frame,
                                                defender->move.cancel_startup);
        chain->reaction_logged = true;
    }

    chain->defender_free = defender->move.start_frame + defender->move.cancel_startup;
    if (reaction_idle >= 0 && defender->move.cancel_startup == 0) {
        chain->defender_free = defender->move.start_frame + static_cast<uint32_t>(reaction_idle);
    }
    chain->knock_down = is_knockdown(defender);
    chain->reported = false;

    // Throw damage is cumulative, report it after the chain is updated
    if (throw_move) {
        if (attacker->throw_damage != 0) {
            chain->damage = attacker->throw_damage;
            chain->hit_damage = chain->damage;
        }
        return;
    }

    const uint32_t damage = p2 ? current->p2.move.damage : current->p1.move.damage;
    if (damage != 0) {
        chain->damage += damage;
    }

    // More hits of an automatic string are scheduled, wait for the finisher
    if (attacker->move.string_next >= 0) {
        return;
    }

    report_chain(chain, p2, attacker->move.cancel_startup);
}

// Emits the frame data when the finisher's active window passed without a hit
void FrameDataAnalyser::handle_whiff(const PlayerFrame *const attacker, AttackChain *const chain, const bool p2) {
    if (chain->start_frame == 0 || chain->first_connection == 0 || chain->reported || attacker->move.index < 0 ||
        attacker->move.string_next >= 0) {
        return;
    }

    const uint32_t frame = m_frame_buffer.head()->game_frame;
    if (frame - chain->anim_start <= attacker->move.last_active_frame) {
        return;
    }

    if (m_logging) {
        log_info("MARK WHIFF P%d: %u", p2 ? 2 : 1, frame);
    }
    report_chain(chain, p2, attacker->move.cancel_startup);
}

void FrameDataAnalyser::handle_whiffs() {
    const GameFrame *const current = m_frame_buffer.head();
    handle_whiff(&current->p1, &m_p1_chain, false);
    handle_whiff(&current->p2, &m_p2_chain, true);
}

void FrameDataAnalyser::handle_connection() {
    const GameFrame *const current = m_frame_buffer.head();
    const GameFrame *const previous = m_frame_buffer.get_from_head(1);

    if (current == previous || previous == nullptr) {
        return;
    }

    if (new_connection(&previous->p1, &current->p1)) {
        calculate_connection(previous, current, false);
    }
    if (new_connection(&previous->p2, &current->p2)) {
        calculate_connection(previous, current, true);
    }
}

void FrameDataAnalyser::log_pending_reactions() {
    const GameFrame *const current = m_frame_buffer.head();
    if (current == nullptr) {
        return;
    }

    const auto check = [&](AttackChain &chain, const PlayerFrame &defender, const int attacker_player)
    {
        if (chain.reaction_logged || chain.first_connection == 0) {
            return;
        }
        if (defender.move.index < 0 || defender.move.start_frame < chain.connection_frame) {
            return;
        }
        const int reaction_idle = log_connection_reaction(attacker_player,
                                                          chain.connection_move_index,
                                                          chain.connection_frame,
                                                          defender.move.index,
                                                          defender.move.start_frame,
                                                          defender.move.cancel_startup);
        chain.reaction_logged = true;
        if (reaction_idle < 0) {
            return;
        }
        if (defender.move.cancel_startup == 0) {
            chain.defender_free = defender.move.start_frame + static_cast<uint32_t>(reaction_idle);
        }
        if (!chain.has_reported_data) {
            return;
        }
        FrameDataPoint &data = chain.reported_data;
        PlayerFrameData &attacker_data = attacker_player == 1 ? data.p1 : data.p2;
        PlayerFrameData &defender_data = attacker_player == 1 ? data.p2 : data.p1;
        defender_data.free_frame = chain.defender_free;
        const int32_t advantage =
            static_cast<int32_t>(defender_data.free_frame) - static_cast<int32_t>(attacker_data.free_frame);
        attacker_data.frame_advantage = advantage;
        defender_data.frame_advantage = -advantage;
        data.game_frame = chain.connection_frame + 1;
        EventBus::dispatch(FrameDataCorrectionEvent{data});
    };

    check(m_p1_chain, current->p2, 1);
    check(m_p2_chain, current->p1, 2);
}

void FrameDataAnalyser::update_throw_damage(const PlayerFrame *const attacker, AttackChain *const chain) {
    if (!is_throw_move(attacker) || !chain->reported) {
        return;
    }

    const uint32_t previous = chain->damage;
    if (attacker->throw_damage != 0) {
        chain->damage = attacker->throw_damage;
    }
    if (chain->damage != previous) {
        EventBus::dispatch(DamageDealtEvent{
            .damage = chain->damage,
            .side = chain == &m_p2_chain ? PlayerSide::RIGHT : PlayerSide::LEFT,
        });
    }
}

void FrameDataAnalyser::update_throw_damages() {
    const GameFrame *const current = m_frame_buffer.head();
    update_throw_damage(&current->p1, &m_p1_chain);
    update_throw_damage(&current->p2, &m_p2_chain);
}

void FrameDataAnalyser::handle_knock_down(const PlayerFrame *const defender, AttackChain *const chain) {
    if (!chain->has_reported_data || !chain->reported || chain->knock_down || chain->first_connection == 0) {
        return;
    }

    if (!is_knockdown(defender)) {
        return;
    }

    chain->knock_down = true;
    chain->reported_data.p1.knock_down = true;
    chain->reported_data.p2.knock_down = true;
    EventBus::dispatch(FrameDataCorrectionEvent{chain->reported_data});
}

void FrameDataAnalyser::handle_knock_downs() {
    const GameFrame *const current = m_frame_buffer.head();
    handle_knock_down(&current->p2, &m_p1_chain);
    handle_knock_down(&current->p1, &m_p2_chain);
}

float FrameDataAnalyser::calculate_distance(const GameFrame *const state) {
    return (float) (std::sqrt(std::pow(state->p1.position.x - state->p2.position.x, 2) +
                              std::pow(state->p1.position.z - state->p2.position.z, 2)) /
                    1000);
}

void FrameDataAnalyser::handle_distance() {
    const GameFrame *const current = m_frame_buffer.head();
    const float distance = calculate_distance(current);
    EventBus::dispatch(DistanceEvent{distance});
}

void FrameDataAnalyser::handle_status() {
    const GameFrame *const current = m_frame_buffer.head();
    if (current == nullptr) {
        return;
    }

    EventBus::dispatch(StatusEvent{
        .p1 = static_cast<PlayerState>(current->p1.state),
        .p2 = static_cast<PlayerState>(current->p2.state),
        .in_practice = m_in_practice,
        .game_frame = current->game_frame,
    });
}

void FrameDataAnalyser::handle_input(const uint32_t game_frame) {
    RawPlayerInput p1_raw{};
    if (read_raw_player_input(&p1_raw) == READ_OK) {
        const InputState input = {
            .game_frame = game_frame,
            .raw = p1_raw.bits,
            .direction = input_decoding::direction_p1(p1_raw.bits),
            .buttons = input_decoding::buttons(p1_raw.bits, PlayerSide::LEFT),
            .side = PlayerSide::LEFT,
        };

        (void) input_dump_write(input.game_frame, input.raw);
        EventBus::dispatch(InputEvent{.input = input, .own_side = m_player_side});
    }

    RawPlayerInput p2_raw{};
    if (read_raw_player2_input(&p2_raw) == READ_OK) {
        const InputState input = {
            .game_frame = game_frame,
            .raw = p2_raw.bits,
            .direction = input_decoding::direction(p2_raw.bits),
            .buttons = input_decoding::buttons(p2_raw.bits, PlayerSide::RIGHT),
            .side = PlayerSide::RIGHT,
        };

        EventBus::dispatch(InputEvent{.input = input, .own_side = m_player_side});
    }
}

bool FrameDataAnalyser::update_game_state() {
    // Read the game's state
    GameFrame state{};
    if (read_game_state(&state) != READ_OK) {
        return false;
    }

    // Discard the snapshot if the game advanced while it was being read
    uint32_t frame_after = 0;
    if (current_game_frame(&frame_after) == READ_ERROR) {
        log_error("failed to read game frame after state");
        return false;
    }

    if (frame_after != state.game_frame) {
        return true;
    }

    int32_t side_val = 0;
    if (player_side(&side_val) == READ_ERROR) {
        log_error("failed to read player side");
        return false;
    }

    m_in_practice = read_in_practice();

    // Practice always places the local player on the left
    const int32_t effective_side = m_in_practice ? static_cast<int32_t>(PlayerSide::LEFT) : side_val;

    if (frame_dump_write(&state, effective_side) != READ_OK) {
        return false;
    }

    if (!process_frame(state, effective_side)) {
        return false;
    }

    handle_input(state.game_frame);

    return true;
}

bool FrameDataAnalyser::process_frame(GameFrame state, const int32_t side_val) {
    if (side_val != (int32_t) PlayerSide::LEFT && side_val != (int32_t) PlayerSide::RIGHT) {
        log_error("unknown player side value %d", side_val);
        return false;
    }

    m_player_side = static_cast<PlayerSide>(side_val);

    return process_frame(state);
}

bool FrameDataAnalyser::process_frame(GameFrame state) {
    m_frame_buffer.push(state);

    handle_connection();
    log_pending_reactions();
    update_throw_damages();
    handle_knock_downs();
    track_chains();
    report_throw_connections();
    handle_whiffs();
    handle_distance();
    handle_status();

    if (m_logging) {
        log_frame();
    }

    return true;
}

bool FrameDataAnalyser::loop() {
    // Cheap poll: only read the game frame counter until it changes
    uint32_t current_frame = 0;
    if (current_game_frame(&current_frame) == READ_ERROR) {
        log_fatal("failed to read game's current frame number");
        return false;
    }
    m_current_frame.store(current_frame, std::memory_order_relaxed);

    const GameFrame *const previous = m_frame_buffer.head();
    if (previous != nullptr && previous->game_frame == current_frame) {
        return true;
    }

    if (previous != nullptr && current_frame > previous->game_frame + 1) {
        log_warn("analyser skipped %u frames", current_frame - previous->game_frame - 1);
    }

    if (!update_game_state()) {
        log_fatal("failed to update game's state");
        return false;
    }

    return true;
}

GameAttachResult FrameDataAnalyser::init() {
    const int result = init_memory_reader();
    if (result != MR_INIT_OK) {
        return parse_game_attach_result(result);
    }

    // Analysis logic
    if (!update_game_state()) {
        log_fatal("failed to update game's state");
        return GameAttachResult::ANALYSER_INIT_FAILED;
    }

    return GameAttachResult::NONE;
}

GameAttachResult FrameDataAnalyser::start() {
    const GameAttachResult init_error = init();
    if (init_error != GameAttachResult::NONE) {
        log_error("failed to init analyser: %s", game_attach_result_text(init_error));
        return init_error;
    }

    EventBus::dispatch(GameHookedEvent{});

    // Main loop
    while (!m_stop) {
        const auto start = std::chrono::high_resolution_clock::now();

        if (!loop()) {
            // Unrecoverable error has occurred
            return GameAttachResult::ANALYSER_RUNTIME_FAILED;
        }
        auto end = std::chrono::high_resolution_clock::now();

        // Wait until next tick
        auto delta = end - start;
        auto nanos = std::chrono::duration_cast<std::chrono::nanoseconds>(delta).count();
        while (nanos < TICK_LENGTH) {
            // Sleep for a bit to save CPU time
            std::this_thread::sleep_for(std::chrono::nanoseconds((TICK_LENGTH - nanos) / 2));

            end = std::chrono::high_resolution_clock::now();
            delta = end - start;
            nanos = std::chrono::duration_cast<std::chrono::nanoseconds>(delta).count();
        }
    }

    return GameAttachResult::NONE;
}

void FrameDataAnalyser::stop() {
    m_stop = true;
}

bool FrameDataAnalyser::should_stop() {
    return m_stop;
}

uint32_t FrameDataAnalyser::current_frame() {
    return m_current_frame.load(std::memory_order_relaxed);
}

void FrameDataAnalyser::reset() {
    m_stop = false;
    m_current_frame.store(0, std::memory_order_relaxed);
    m_frame_buffer.clear();
    m_logging = false;
    m_last_player_intent = 0;
    m_player_side = PlayerSide::LEFT;
    m_in_practice = false;
    m_p1_chain = {};
    m_p2_chain = {};
}

void FrameDataAnalyser::set_logging(const bool enabled) {
    m_logging = enabled;
}

#undef TICK_LENGTH
#undef FRAME_BUFFER_SIZE
