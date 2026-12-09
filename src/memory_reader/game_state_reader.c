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


#include "game_state_reader.h"

#include <stdlib.h>
#include <string.h>

#include "address_config.h"
#include "logging.h"
#include "memory_reader.h"
#include "memory_reader_types.h"
#include "moveset_structs.h"
#include "number_conversions.h"
#include "refl_struct.h"

struct Player {
    uint8_t player_num;
    uint64_t attack_seq_address;
    uint64_t moveset_info_address;
    struct MovesetInfo *moveset_info;
    struct Move *move;
    uint32_t move_count;
    struct HitCondition *hit_condition;
    uint32_t hit_condition_count;
    struct Requirement *requirement;
    uint32_t requirement_count;
    struct Reactions *reactions;
    uint32_t reactions_count;
    struct Cancel *cancel;
    uint32_t cancel_count;
    struct Cancel *group_cancel;
    uint32_t group_cancel_count;
    // Tracks move indices whose static structs were already logged
    bool *logged_moves;
    uint32_t logged_move_count;
    // Move pointer is only set while a move is queued, so the current move is kept here
    ps3address current_move;
    struct Player *current_owner;
    uint32_t current_start;
    ps3address pending_move;
    struct Player *pending_owner;
};

static uint64_t g_player_side_address = 0;
static struct Player g_p1;
static struct Player g_p2;

static bool g_logging = false;

#define STRUCT_STRING_SIZE 3000

// Last requirement of a T6 requirement list
#define REQUIREMENT_END 397

int read_refl_struct(const uint64_t address, // NOLINT(misc-use-internal-linkage)
                     void *out,
                     const size_t size,
                     const struct Field *fields,
                     const size_t field_count) {
    if (out == NULL || size == 0) {
        log_error("read_refl_struct called with no output");
        return READ_ERROR;
    }

    unsigned char raw[size];
    if (read_bytes_raw((long long) address, raw, size) < 0) {
        return READ_ERROR;
    }
    if (load_refl_struct(out, raw, size, fields, field_count) != REFL_OK) {
        return READ_ERROR;
    }
    return READ_OK;
}

static void allocate_memory(void) {
    // Not freed, same life time as whole program
    if (g_p1.moveset_info == NULL) {
        g_p1.moveset_info = malloc(sizeof(struct MovesetInfo));
    }

    if (g_p2.moveset_info == NULL) {
        g_p2.moveset_info = malloc(sizeof(struct MovesetInfo));
    }
}

static int read_player_moveset_info_mem(const uint64_t address, struct MovesetInfo *destination) {
    if (read_refl_struct((long long) address,
                         destination,
                         offsetof(struct MovesetInfo, table),
                         moveset_info_fields,
                         moveset_info_field_count) == READ_ERROR) {
        return READ_ERROR;
    }
    return read_refl_struct((long long) address + (long long) offsetof(struct MovesetInfo, table),
                            &destination->table,
                            sizeof(struct MovesetTable),
                            moveset_table_fields,
                            moveset_table_field_count);
}

static int load_table(void **const out,
                      uint32_t *const out_count,
                      const ps3address guest,
                      const uint32_t count,
                      const size_t stride,
                      const struct Field *fields,
                      const size_t field_count) {
    free(*out);
    *out = NULL;
    *out_count = 0;
    if (guest == 0 || count == 0) {
        return READ_OK;
    }

    const size_t table_size = count * stride;
    unsigned char *const data = malloc(table_size);
    if (data == NULL) {
        log_error("failed to allocate %d bytes", table_size);
        return READ_ERROR;
    }

    const uint64_t base = ps3_address_to_x64(guest);
    for (uint64_t i = 0; i < count; i++) {
        const uint64_t game_address = base + (i * stride);
        unsigned char *const output_address = data + (i * stride);

        if (read_refl_struct(game_address, output_address, stride, fields, field_count) == READ_ERROR) {
            free(data);
            return READ_ERROR;
        }
    }

    *out = data;
    *out_count = count;
    return READ_OK;
}

static int load_player_tables(struct Player *player) {
    const struct MovesetTable *table = &player->moveset_info->table;

    if (load_table((void **) &player->move,
                   &player->move_count,
                   table->move,
                   table->move_count,
                   sizeof(struct Move),
                   move_fields,
                   move_field_count) == READ_ERROR) {
        return READ_ERROR;
    }
    free(player->logged_moves);
    player->logged_moves = NULL;
    player->logged_move_count = 0;
    if (player->move_count > 0) {
        player->logged_moves = calloc(player->move_count, sizeof(bool));
        if (player->logged_moves != NULL) {
            player->logged_move_count = player->move_count;
        }
    }
    if (load_table((void **) &player->hit_condition,
                   &player->hit_condition_count,
                   table->hit_condition,
                   table->hit_condition_count,
                   sizeof(struct HitCondition),
                   hit_condition_fields,
                   hit_condition_field_count) == READ_ERROR) {
        return READ_ERROR;
    }
    if (load_table((void **) &player->requirement,
                   &player->requirement_count,
                   table->requirement,
                   table->requirement_count,
                   sizeof(struct Requirement),
                   requirement_fields,
                   requirement_field_count) == READ_ERROR) {
        return READ_ERROR;
    }
    if (load_table((void **) &player->reactions,
                   &player->reactions_count,
                   table->reactions,
                   table->reactions_count,
                   sizeof(struct Reactions),
                   reactions_fields,
                   reactions_field_count) == READ_ERROR) {
        return READ_ERROR;
    }
    if (load_table((void **) &player->cancel,
                   &player->cancel_count,
                   table->cancel,
                   table->cancel_count,
                   sizeof(struct Cancel),
                   cancel_fields,
                   cancel_field_count) == READ_ERROR) {
        return READ_ERROR;
    }
    return load_table((void **) &player->group_cancel,
                      &player->group_cancel_count,
                      table->group_cancel,
                      table->group_cancel_count,
                      sizeof(struct Cancel),
                      cancel_fields,
                      cancel_field_count);
}

static int read_player_moveset_info(long long pointer_address, struct Player *player, const uint32_t game_frame) {
    int32_t value = 0;
    uint64_t address = 0;

    if (read_4bytes(pointer_address, &value) == READ_ERROR) {
        return READ_ERROR;
    }
    if (value == 0) {
        return READ_OK;
    }
    address = ps3_address_to_x64(value);
    if (address == player->moveset_info_address) {
        return READ_OK;
    }

    log_info("reading new P%d moveset info for FRAME %d", player->player_num, game_frame);
    if (read_player_moveset_info_mem(address, player->moveset_info) == READ_ERROR) {
        log_error("failed to read P%d moveset info", player->player_num);
        return READ_ERROR;
    }
    if (load_player_tables(player) == READ_ERROR) {
        log_error("failed to read P%d moveset tables", player->player_num);
        return READ_ERROR;
    }
    player->moveset_info_address = address;

    if (g_logging) {
        char struct_string[STRUCT_STRING_SIZE];
        format_refl_struct(struct_string,
                           STRUCT_STRING_SIZE,
                           "moveset info:",
                           player->moveset_info,
                           moveset_info_fields,
                           moveset_info_field_count);
        log_info("P%d moveset info for FRAME %d:\n%s", player->player_num, game_frame, struct_string);

        format_refl_struct(struct_string,
                           STRUCT_STRING_SIZE,
                           "moveset table:",
                           &player->moveset_info->table,
                           moveset_table_fields,
                           moveset_table_field_count);
        log_info("P%d moveset table for FRAME %d:\n%s", player->player_num, game_frame, struct_string);
    }

    return READ_OK;
}

static int update_moveset_infos(const uint32_t game_frame) {
    if (read_player_moveset_info(P1_MOVESET_INFO_PTR, &g_p1, game_frame) == READ_ERROR) {
        log_error("failed to read P1 move table");
        return READ_ERROR;
    }

    if (read_player_moveset_info(P2_MOVESET_INFO_PTR, &g_p2, game_frame) == READ_ERROR) {
        log_error("failed to read P2 move table");
        return READ_ERROR;
    }
    return READ_OK;
}

int init_memory_reader(void) {
    allocate_memory();
    g_p1.player_num = 1;
    g_p2.player_num = 2;

    const int platform_result = platform_init_memory_reader();
    if (platform_result != MR_INIT_OK) {
        return platform_result;
    }
    // Player side
    int32_t value = 0;
    if (read_4bytes(PLAYER_SIDE_PTR, &value) == READ_ERROR) {
        return MR_INIT_READ_ERROR;
    }

    value += PLAYER_SIDE_OFFSET;
    g_player_side_address = ps3_address_to_x64((ps3address) value);

    // Player 1 attack seq
    value = 0;
    if (read_4bytes(P1_ATTACK_SEQ_PTR, &value) == READ_ERROR) {
        return MR_INIT_READ_ERROR;
    }

    value += P1_ATTACK_SEQ_OFFSET;
    g_p1.attack_seq_address = ps3_address_to_x64((ps3address) value);

    // Player 2 attack seq
    value = 0;
    if (read_4bytes(P2_ATTACK_SEQ_PTR, &value) == READ_ERROR) {
        return MR_INIT_READ_ERROR;
    }

    value += P2_ATTACK_SEQ_OFFSET;
    g_p2.attack_seq_address = ps3_address_to_x64((ps3address) value);

    // Player moveset infos
    if (update_moveset_infos(0) == READ_ERROR) {
        return MR_INIT_READ_ERROR;
    }

    return MR_INIT_OK;
}

static int guest_index(const ps3address guest, const ps3address base, const uint32_t count, const uint32_t stride) {
    if (stride == 0 || guest < base) {
        return -1;
    }
    const uint32_t offset = guest - base;
    if (offset % stride != 0 || offset / stride >= count) {
        return -1;
    }
    return (int) (offset / stride);
}

static struct Move *preloaded_move(const struct Player *player, const ps3address guest) {
    if (player->move == NULL) {
        return NULL;
    }
    const int index = guest_index(guest, player->moveset_info->table.move, player->move_count, sizeof(struct Move));
    if (index < 0) {
        return NULL;
    }
    return &player->move[index];
}

static struct Cancel *preloaded_cancel(const struct Player *player, const ps3address guest) {
    if (player->cancel == NULL) {
        return NULL;
    }
    const int index =
        guest_index(guest, player->moveset_info->table.cancel, player->cancel_count, sizeof(struct Cancel));
    if (index < 0) {
        return NULL;
    }
    return &player->cancel[index];
}

static struct Cancel *preloaded_group_cancel(const struct Player *player, const ps3address guest) {
    if (player->group_cancel == NULL) {
        return NULL;
    }
    const int index =
        guest_index(guest, player->moveset_info->table.group_cancel, player->group_cancel_count, sizeof(struct Cancel));
    if (index < 0) {
        return NULL;
    }
    return &player->group_cancel[index];
}

static const struct Cancel *
cancel_list_start(const struct Player *player, const ps3address guest, const struct Cancel **end) {
    const struct Cancel *cancel = preloaded_cancel(player, guest);
    if (cancel != NULL) {
        *end = player->cancel + player->cancel_count;
        return cancel;
    }
    cancel = preloaded_group_cancel(player, guest);
    if (cancel != NULL) {
        *end = player->group_cancel + player->group_cancel_count;
        return cancel;
    }
    *end = NULL;
    return NULL;
}

static const struct Cancel *idle_cancel(const struct Player *player, const ps3address guest) {
    const struct Cancel *end = NULL;
    const struct Cancel *cancel = cancel_list_start(player, guest, &end);
    if (cancel == NULL) {
        return NULL;
    }
    // The 0x8000 cancel ends the list and is taken automatically
    while (cancel < end) {
        if (cancel->input.direction == 0x8000) {
            return cancel;
        }
        cancel++;
    }
    return NULL;
}

#define ALIAS_COUNT 69

// Move ids >= 0x8000 are aliases; the alias array is still guest bytes
static int alias_move_index(const struct Player *owner, uint16_t move_id) {
    if (move_id < 0x8000) {
        return move_id;
    }
    const uint32_t alias = move_id - 0x8000U;
    if (alias >= ALIAS_COUNT) {
        return -1;
    }
    return (uint16_t) big16_to_little((const char *) &owner->moveset_info->current_aliases[alias]);
}

static const struct Cancel *reaction_idle_cancel(const struct Player *owner, uint16_t move_id) {
    const int index = alias_move_index(owner, move_id);
    if (index < 0 || (uint32_t) index >= owner->move_count || owner->move == NULL) {
        return NULL;
    }
    return idle_cancel(owner, owner->move[index].cancel_addr);
}

static void
log_reaction_move(const struct Player *owner, const struct Player *defender, const char *name, uint16_t move_id) {
    const int owner_index = alias_move_index(owner, move_id);
    const int defender_index = defender != NULL ? alias_move_index(defender, move_id) : owner_index;
    const struct Cancel *owner_cancel = reaction_idle_cancel(owner, move_id);
    const struct Cancel *defender_cancel = defender != NULL ? reaction_idle_cancel(defender, move_id) : owner_cancel;

    log_info("    %s = %u (0x%04x) owner move %d idle %d, defender move %d idle %d",
             name,
             move_id,
             move_id,
             owner_index,
             owner_cancel != NULL ? (int) owner_cancel->starting_frame : -1,
             defender_index,
             defender_cancel != NULL ? (int) defender_cancel->starting_frame : -1);
}

static void
log_reactions(const struct Player *owner, const struct Player *defender, const struct Reactions *reactions) {
    char struct_string[STRUCT_STRING_SIZE];
    format_refl_struct(struct_string,
                       STRUCT_STRING_SIZE,
                       "reactions:",
                       reactions,
                       reactions_fields,
                       reactions_field_count);
    log_info("%s", struct_string);
    log_info("reaction moves:");
    log_reaction_move(owner, defender, "standing_moveid", reactions->standing_moveid);
    log_reaction_move(owner, defender, "default_moveid", reactions->default_moveid);
    log_reaction_move(owner, defender, "crouch_moveid", reactions->crouch_moveid);
    log_reaction_move(owner, defender, "counterhit_moveid", reactions->counterhit_moveid);
    log_reaction_move(owner, defender, "crouch_counterhit_moveid", reactions->crouch_counterhit_moveid);
    log_reaction_move(owner, defender, "block_moveid", reactions->block_moveid);
    log_reaction_move(owner, defender, "crouch_block_moveid", reactions->crouch_block_moveid);
    log_reaction_move(owner, defender, "left_side_moveid", reactions->left_side_moveid);
    log_reaction_move(owner, defender, "crouch_left_side_moveid", reactions->crouch_left_side_moveid);
    log_reaction_move(owner, defender, "right_side_moveid", reactions->right_side_moveid);
    log_reaction_move(owner, defender, "crouch_right_side_moveid", reactions->crouch_right_side_moveid);
    log_reaction_move(owner, defender, "backturned_moveid", reactions->backturned_moveid);
    log_reaction_move(owner, defender, "crouch_backturned_moveid", reactions->crouch_backturned_moveid);
    log_reaction_move(owner, defender, "wallslump_moveid", reactions->wallslump_moveid);
    log_reaction_move(owner, defender, "downed_moveid", reactions->downed_moveid);
}

static const struct Requirement *preloaded_requirement(const struct Player *owner, ps3address guest) {
    if (owner->requirement == NULL) {
        return NULL;
    }
    const int index = guest_index(guest,
                                  owner->moveset_info->table.requirement,
                                  owner->requirement_count,
                                  sizeof(struct Requirement));
    return index < 0 ? NULL : &owner->requirement[index];
}

static bool requirement_is_unconditional(const struct Player *owner, const struct Cancel *cancel) {
    if (cancel->requirements_addr == 0) {
        return true;
    }
    const struct Requirement *requirement = preloaded_requirement(owner, cancel->requirements_addr);
    if (requirement == NULL || requirement->condition != 0) {
        return false;
    }
    return true;
}

static int auto_string_next(const struct Player *owner, const ps3address guest) {
    const struct Cancel *end = NULL;
    const struct Cancel *cancel = cancel_list_start(owner, guest, &end);
    if (cancel == NULL) {
        return -1;
    }
    while (cancel < end) {
        if (cancel->input.direction == 0x8000) {
            break;
        }
        if (cancel->input.direction == 0 && cancel->input.button == 0 && cancel->cancel_option == 65 &&
            requirement_is_unconditional(owner, cancel)) {
            const int index = alias_move_index(owner, cancel->move_id);
            if (index >= 0 && (uint32_t) index < owner->move_count && owner->move != NULL &&
                owner->move[index].hitlevel != 0) {
                return index;
            }
        }
        cancel++;
    }
    return -1;
}

static void clear_move_frame(struct PlayerFrame *player_frame) {
    player_frame->move.first_active_frame = 0;
    player_frame->move.last_active_frame = 0;
    player_frame->move.cancel_startup = 0;
    player_frame->move.index = -1;
    player_frame->move.string_next = -1;
    player_frame->move.hitlevel = 0;
    player_frame->move.hit_level = 0;
    player_frame->move.damage = 0;
    player_frame->move.anim_addr = 0;
    player_frame->move.start_frame = 0;
}

static void log_cancel_requirement(const struct Player *owner, const struct Cancel *cancel) {
    if (cancel->requirements_addr == 0) {
        return;
    }
    const struct Requirement *requirement = preloaded_requirement(owner, cancel->requirements_addr);
    if (requirement == NULL) {
        log_info("    requirement unresolved");
        return;
    }
    log_info("    requirement %u param %u", requirement->condition, requirement->param);
}

static void log_cancel_target(const struct Player *owner, uint16_t move_id) {
    const int index = alias_move_index(owner, move_id);
    if (index < 0 || (uint32_t) index >= owner->move_count || owner->move == NULL) {
        log_info("    target move_id %u (0x%04x) unresolved", move_id, move_id);
        return;
    }
    const struct Move *move = &owner->move[index];
    const struct Cancel *cancel = idle_cancel(owner, move->cancel_addr);
    log_info("    target move %d hitlevel %u first_active %u last_active %u idle starting_frame %u",
             index,
             move->hitlevel,
             move->first_active_frame,
             move->last_active_frame,
             cancel == NULL ? 0 : cancel->starting_frame);
}

static void log_group_cancels(const struct Player *owner, uint16_t group_index) {
    if (owner->group_cancel == NULL || group_index >= owner->group_cancel_count) {
        log_info("    group_cancel %u missing", group_index);
        return;
    }
    const struct Cancel *cancel = &owner->group_cancel[group_index];
    const struct Cancel *end = owner->group_cancel + owner->group_cancel_count;
    char struct_string[STRUCT_STRING_SIZE];
    uint32_t row = 0;
    while (cancel < end) {
        format_refl_struct(struct_string,
                           STRUCT_STRING_SIZE,
                           "group_cancel:",
                           cancel,
                           cancel_fields,
                           cancel_field_count);
        log_info("    group %u row %u:\n%s", group_index, row, struct_string);
        log_cancel_requirement(owner, cancel);
        if (cancel->input.direction != 0x800C) {
            log_cancel_target(owner, cancel->move_id);
        }
        if (cancel->input.direction == 0x800C) {
            break;
        }
        cancel++;
        row++;
    }
}

static void log_cancel_list(const struct Player *fighter, const struct Player *owner, ps3address guest) {
    const struct Cancel *end = NULL;
    const struct Cancel *cancel = cancel_list_start(owner, guest, &end);
    if (cancel == NULL) {
        return;
    }
    char struct_string[STRUCT_STRING_SIZE];
    uint32_t row = 0;
    while (cancel < end) {
        format_refl_struct(struct_string, STRUCT_STRING_SIZE, "cancel:", cancel, cancel_fields, cancel_field_count);
        log_info("P%d cancel %u:\n%s", fighter->player_num, row, struct_string);
        log_cancel_requirement(owner, cancel);
        if (cancel->input.direction == 0x800B) {
            log_group_cancels(owner, cancel->move_id);
        } else {
            log_cancel_target(owner, cancel->move_id);
        }
        if (cancel->input.direction == 0x8000) {
            break;
        }
        cancel++;
        row++;
    }
}

static const struct Reactions *preloaded_reactions(const struct Player *owner, ps3address guest) {
    if (owner->reactions == NULL) {
        return NULL;
    }
    const int index =
        guest_index(guest, owner->moveset_info->table.reactions, owner->reactions_count, sizeof(struct Reactions));
    return index < 0 ? NULL : &owner->reactions[index];
}

static const struct HitCondition *preloaded_hit_condition(const struct Player *owner, ps3address guest) {
    if (owner->hit_condition == NULL) {
        return NULL;
    }
    const int index = guest_index(guest,
                                  owner->moveset_info->table.hit_condition,
                                  owner->hit_condition_count,
                                  sizeof(struct HitCondition));
    return index < 0 ? NULL : &owner->hit_condition[index];
}

static void log_requirements(const struct Player *owner, const ps3address requirements_addr) {
    const struct Requirement *requirement = preloaded_requirement(owner, requirements_addr);
    if (requirement == NULL) {
        log_info("    requirements: unresolved");
        return;
    }

    const struct Requirement *end = owner->requirement + owner->requirement_count;
    uint32_t index = 0;
    while (requirement < end) {
        if (requirement->condition == REQUIREMENT_END) {
            log_info("    requirement %u: END", index);
            break;
        }
        log_info("    requirement %u: condition %u param %u", index, requirement->condition, requirement->param);
        requirement++;
        index++;
    }
}

// Resolves one hit condition row. Returns the row's first requirement condition in *condition.
static int read_hit_condition(const struct Player *fighter,
                              const struct Player *owner,
                              const struct Player *defender,
                              const struct HitCondition *hit_condition,
                              uint32_t row,
                              uint32_t *condition) {
    *condition = 0;
    if (hit_condition->requirements_addr != 0) {
        const struct Requirement *requirement = preloaded_requirement(owner, hit_condition->requirements_addr);
        if (requirement == NULL) {
            log_error("failed to read P%d requirement %u", fighter->player_num, row);
            return READ_ERROR;
        }
        *condition = requirement->condition;
    }

    if (hit_condition->reactions_addr == 0) {
        return READ_OK;
    }
    const struct Reactions *reactions = preloaded_reactions(owner, hit_condition->reactions_addr);
    if (reactions == NULL) {
        log_error("failed to read P%d reactions %u", fighter->player_num, row);
        return READ_ERROR;
    }

    if (g_logging) {
        log_info("P%d hit condition %u damage %u requirements_addr %u reactions_addr %u",
                 fighter->player_num,
                 row,
                 hit_condition->damage,
                 hit_condition->requirements_addr,
                 hit_condition->reactions_addr);
        if (hit_condition->requirements_addr != 0) {
            log_requirements(owner, hit_condition->requirements_addr);
        } else {
            log_info("    requirements: none");
        }
        log_reactions(owner, defender, reactions);
    }
    return READ_OK;
}

// Walks the move's hit condition rows until the row whose requirement list is the end marker
static int read_move_hit_conditions(const struct Player *fighter,
                                    const struct Player *owner,
                                    const struct Move *move,
                                    const int move_index,
                                    const uint32_t game_frame,
                                    ps3address hit_condition_addr) {
    const struct HitCondition *hit_condition = preloaded_hit_condition(owner, hit_condition_addr);
    if (hit_condition == NULL) {
        log_error("failed to read P%d hit condition", fighter->player_num);
        return READ_ERROR;
    }
    const struct Player *defender = fighter == &g_p1 ? &g_p2 : &g_p1;
    const struct HitCondition *end = owner->hit_condition + owner->hit_condition_count;

    if (g_logging) {
        log_info("P%d move index %d id1 %u id2 %u hit conditions for FRAME %u:",
                 fighter->player_num,
                 move_index,
                 move != NULL ? move->move_id_val1 : 0,
                 move != NULL ? move->move_id_val2 : 0,
                 game_frame);
    }

    for (uint32_t row = 0; hit_condition < end; hit_condition++, row++) {
        uint32_t condition = 0;
        if (read_hit_condition(fighter, owner, defender, hit_condition, row, &condition) == READ_ERROR) {
            return READ_ERROR;
        }
        if (condition == REQUIREMENT_END) {
            break;
        }
    }
    return READ_OK;
}

void log_current_move_hit_conditions(const int player, const uint32_t game_frame, const int expected_move_index) {
    if (!g_logging) {
        return;
    }

    struct Player *const fighter = player == 2 ? &g_p2 : &g_p1;
    if (fighter->current_move == 0 || fighter->current_owner == NULL) {
        log_info("P%d connection hit conditions: no current move", player);
        return;
    }

    const struct Move *const move = preloaded_move(fighter->current_owner, fighter->current_move);
    if (move == NULL) {
        log_info("P%d connection hit conditions: unresolved move", player);
        return;
    }

    const int move_index = guest_index(fighter->current_move,
                                       fighter->current_owner->moveset_info->table.move,
                                       fighter->current_owner->move_count,
                                       sizeof(struct Move));
    if (move_index != expected_move_index) {
        log_info("P%d connection hit conditions: current move %d != attacker move %d",
                 player,
                 move_index,
                 expected_move_index);
        return;
    }

    (void) read_move_hit_conditions(fighter,
                                    fighter->current_owner,
                                    move,
                                    move_index,
                                    game_frame,
                                    move->hit_condition_addr);
}

// NOLINTNEXTLINE(readability-function-cognitive-complexity)
int log_connection_reaction(const int attacker_player,
                            const int move_index,
                            const uint32_t connection_frame,
                            const int defender_move_index,
                            const uint32_t defender_start,
                            const uint32_t defender_cancel) {
    struct Player *const attacker = attacker_player == 2 ? &g_p2 : &g_p1;
    struct Player *const defender = attacker == &g_p1 ? &g_p2 : &g_p1;
    if (move_index < 0 || (uint32_t) move_index >= attacker->move_count || attacker->move == NULL) {
        if (g_logging) {
            log_info("CONNECTION REACTION P%d frame %u move index %d unresolved",
                     attacker_player,
                     connection_frame,
                     move_index);
        }
        return -1;
    }

    const struct Move *const move = &attacker->move[move_index];
    const struct HitCondition *hit_condition = preloaded_hit_condition(attacker, move->hit_condition_addr);
    if (hit_condition == NULL) {
        if (g_logging) {
            log_info("CONNECTION REACTION P%d frame %u move index %d no hit conditions",
                     attacker_player,
                     connection_frame,
                     move_index);
        }
        return -1;
    }

    const struct HitCondition *const end = attacker->hit_condition + attacker->hit_condition_count;
    for (uint32_t row = 0; hit_condition < end; hit_condition++, row++) {
        bool end_after_row = false;
        if (hit_condition->requirements_addr != 0) {
            const struct Requirement *const requirement =
                preloaded_requirement(attacker, hit_condition->requirements_addr);
            if (requirement != NULL) {
                end_after_row = requirement->condition == REQUIREMENT_END;
            }
        }

        if (hit_condition->reactions_addr == 0) {
            if (end_after_row) {
                break;
            }
            continue;
        }
        const struct Reactions *const reactions = preloaded_reactions(attacker, hit_condition->reactions_addr);
        if (reactions == NULL) {
            if (end_after_row) {
                break;
            }
            continue;
        }

        const struct {
            const char *name;
            uint16_t move_id;
        } fields[] = {
            {"standing", reactions->standing_moveid},
            {"default", reactions->default_moveid},
            {"crouch", reactions->crouch_moveid},
            {"counterhit", reactions->counterhit_moveid},
            {"crouch_counterhit", reactions->crouch_counterhit_moveid},
            {"left_side", reactions->left_side_moveid},
            {"crouch_left_side", reactions->crouch_left_side_moveid},
            {"right_side", reactions->right_side_moveid},
            {"crouch_right_side", reactions->crouch_right_side_moveid},
            {"backturned", reactions->backturned_moveid},
            {"crouch_backturned", reactions->crouch_backturned_moveid},
            {"block", reactions->block_moveid},
            {"crouch_block", reactions->crouch_block_moveid},
            {"wallslump", reactions->wallslump_moveid},
            {"downed", reactions->downed_moveid},
        };

        for (size_t i = 0; i < sizeof(fields) / sizeof(fields[0]); i++) {
            const int resolved = alias_move_index(defender, fields[i].move_id);
            if (fields[i].move_id == 0 ||
                (resolved != defender_move_index && fields[i].move_id != defender_move_index)) {
                continue;
            }

            const struct Cancel *const cancel = reaction_idle_cancel(defender, fields[i].move_id);
            const int idle = cancel != NULL ? (int) cancel->starting_frame : -1;
            const uint32_t actionable = idle >= 0 ? defender_start + (uint32_t) idle : 0;
            if (g_logging) {
                log_info("CONNECTION REACTION P%d frame %u reaction frame %u move index %d row %u matched %s "
                         "move_id %u defender move %d start %u cancel %u idle %d actionable %u",
                         attacker_player,
                         connection_frame,
                         connection_frame + 1,
                         move_index,
                         row,
                         fields[i].name,
                         fields[i].move_id,
                         defender_move_index,
                         defender_start,
                         defender_cancel,
                         idle,
                         actionable);
            }
            return idle;
        }

        if (end_after_row) {
            break;
        }
    }

    if (g_logging) {
        log_info("CONNECTION REACTION P%d frame %u reaction frame %u move index %d defender move %d start %u "
                 "cancel %u unmatched",
                 attacker_player,
                 connection_frame,
                 connection_frame + 1,
                 move_index,
                 defender_move_index,
                 defender_start,
                 defender_cancel);
    }
    return -1;
}

// Frames from the move start until the player can act.
// A 0x8000 cancel with starting_frame 0 and a concrete move id plays a recovery move first.
static uint32_t actionable_frame(const struct Player *owner, const struct Move *move, const struct Cancel *idle) {
    if (idle == NULL) {
        return 0;
    }
    if (idle->starting_frame != 0 || idle->move_id >= 0x8000) {
        return idle->starting_frame;
    }

    const int index = alias_move_index(owner, idle->move_id);
    if (index < 0 || (uint32_t) index >= owner->move_count || owner->move == NULL || move->anim_len <= 0) {
        return 0;
    }
    const struct Move *recovery = &owner->move[index];
    if (recovery->hitlevel != 0 || recovery->cancel_addr == 0) {
        return 0;
    }
    const struct Cancel *recovery_idle = idle_cancel(owner, recovery->cancel_addr);
    if (recovery_idle == NULL || recovery_idle->starting_frame == 0) {
        return 0;
    }
    return (uint32_t) move->anim_len + recovery_idle->starting_frame;
}

static struct Player *player_for_move(struct Player *player, ps3address guest) {
    if (preloaded_move(player, guest) != NULL) {
        return player;
    }
    struct Player *other = player == &g_p1 ? &g_p2 : &g_p1;
    if (preloaded_move(other, guest) != NULL) {
        return other;
    }
    return NULL;
}

static void fill_move_frame(struct PlayerFrame *player_frame, const struct Player *player, const struct Player *owner) {
    const ps3address guest = player->current_move;
    const struct Move *move = preloaded_move(owner, guest);

    player_frame->move.first_active_frame = move->first_active_frame;
    player_frame->move.last_active_frame = move->last_active_frame;
    player_frame->move.index =
        guest_index(guest, owner->moveset_info->table.move, owner->move_count, sizeof(struct Move));
    player_frame->move.string_next = move->cancel_addr == 0 ? -1 : auto_string_next(owner, move->cancel_addr);
    player_frame->move.hitlevel = move->hitlevel;
    player_frame->move.hit_level = (move->hitlevel >> 8U) & 0xFU;
    player_frame->move.damage = 0;
    player_frame->move.anim_addr = move->anim_addr;
    player_frame->move.start_frame = player->current_start;

    const struct Cancel *cancel = NULL;
    if (move->cancel_addr != 0) {
        cancel = idle_cancel(owner, move->cancel_addr);
        if (cancel == NULL) {
            const struct MovesetTable *table = &owner->moveset_info->table;
            log_error("failed to read P%d cancel 0x%08x (cancel table 0x%08x count %u, group cancel 0x%08x count %u)",
                      player->player_num,
                      move->cancel_addr,
                      table->cancel,
                      table->cancel_count,
                      table->group_cancel,
                      table->group_cancel_count);
        }
    }
    player_frame->move.cancel_startup = actionable_frame(owner, move, cancel);
}

// Queued move becomes the current move
static void promote_pending_move(struct Player *player, const uint32_t game_frame) {
    player->current_move = player->pending_move;
    player->current_owner = player->pending_owner;
    player->current_start = game_frame;
    player->pending_move = 0;
    player->pending_owner = NULL;
}

// Logs the queued move once
static int log_pending_move(const struct Player *player, struct Player *owner, const uint32_t game_frame) {
    const struct Move *move = preloaded_move(owner, player->pending_move);
    const int move_index =
        guest_index(player->pending_move, owner->moveset_info->table.move, owner->move_count, sizeof(struct Move));

    bool log_details = true;
    if (move_index >= 0 && (uint32_t) move_index < owner->logged_move_count && owner->logged_moves != NULL) {
        if (owner->logged_moves[move_index]) {
            log_details = false;
        } else {
            owner->logged_moves[move_index] = true;
        }
    }

    if (g_logging && log_details) {
        char struct_string[STRUCT_STRING_SIZE];
        format_refl_struct(struct_string, STRUCT_STRING_SIZE, "move:", move, move_fields, move_field_count);
        log_info("P%d move structs for FRAME %d index %d string_next %d:\n%s",
                 player->player_num,
                 game_frame,
                 move_index,
                 move->cancel_addr == 0 ? -1 : auto_string_next(owner, move->cancel_addr),
                 struct_string);
        if (move->cancel_addr != 0) {
            log_cancel_list(player, owner, move->cancel_addr);
        }
    }
    return read_move_hit_conditions(player, owner, move, move_index, game_frame, move->hit_condition_addr);
}

// The move pointer is set only while the next move is queued. It is cleared on
// the frame the move starts, so the queued move becomes current on that frame.
static int read_move_structs(const uint64_t ptr_address,
                             struct PlayerFrame *player_frame,
                             struct Player *player,
                             const uint32_t game_frame) {
    //// Read move pointer
    int value = 0;

    if (read_4bytes((long long) ptr_address, &value) == READ_ERROR) {
        log_error("failed to read P%d move struct pointer", player->player_num);
        clear_move_frame(player_frame);
        return READ_ERROR;
    }

    int result = READ_OK;
    if (value == 0) {
        if (player->pending_move != 0) {
            promote_pending_move(player, game_frame);
        }
    } else if ((ps3address) value != player->pending_move) {
        struct Player *owner = player_for_move(player, (ps3address) value);
        if (owner == NULL) {
            log_error("failed to read P%d move struct", player->player_num);
            clear_move_frame(player_frame);
            return READ_ERROR;
        }
        // A new move got queued while another one was still queued
        if (player->pending_move != 0) {
            promote_pending_move(player, game_frame);
        }
        player->pending_move = (ps3address) value;
        player->pending_owner = owner;
        result = log_pending_move(player, owner, game_frame);
    }

    // Tables may have been reloaded under the current move
    if (player->current_move == 0 || player->current_owner == NULL ||
        preloaded_move(player->current_owner, player->current_move) == NULL) {
        player->current_move = 0;
        player->current_owner = NULL;
        clear_move_frame(player_frame);
        return result;
    }

    fill_move_frame(player_frame, player, player->current_owner);
    return result;
}

int p1_frames_last_action(int32_t *value) {
    return read_4bytes(P1_FRAMES_LAST_ACTION, value);
}

int p1_connection(int16_t *value) {
    return read_2bytes(P1_CONNECTION_BOOL, value);
}

int p1_recovery_frames(uint32_t *value) {
    return read_4bytes(P1_RECOVERY_FRAMES, (int32_t *) value);
}

int p1_intent(int32_t *value) {
    return read_4bytes(P1_INTENT, value);
}

int p1_move_id(int32_t *value) {
    return read_4bytes(P1_MOVE, value);
}

int p1_state(int32_t *value) {
    return read_4bytes(P1_STATE, value);
}

int p1_position(struct PlayerCoordinate *value) {
    int read = read_bytes_raw(P1_POSITION, value, sizeof(struct PlayerCoordinate));
    if (read == READ_ERROR) {
        return READ_ERROR;
    }

    value->x = big32_to_little_float((char *) value);
    value->y = big32_to_little_float(&((char *) value)[4]);
    value->z = big32_to_little_float(&((char *) value)[8]);

    return READ_OK;
}

int p1_attack_seq(int32_t *value) {
    return read_4bytes((long long) g_p1.attack_seq_address, value);
}

int p1_move_structs(struct PlayerFrame *player_frame, const uint32_t game_frame) {
    return read_move_structs(P1_MOVE_STRUCT_PTR, player_frame, &g_p1, game_frame);
}

int p2_frames_last_action(int32_t *value) {
    return read_4bytes(P2_FRAMES_LAST_ACTION, value);
}

int p2_connection(int16_t *value) {
    return read_2bytes(P2_CONNECTION_BOOL, value);
}

int p2_recovery_frames(uint32_t *value) {
    return read_4bytes(P2_RECOVERY_FRAMES, (int32_t *) value);
}

int p2_intent(int32_t *value) {
    return read_4bytes(P2_INTENT, value);
}

int p2_move_id(int32_t *value) {
    return read_4bytes(P2_MOVE, value);
}

int p2_state(int32_t *value) {
    return read_4bytes(P2_STATE, value);
}

int p2_position(struct PlayerCoordinate *value) {
    int read = read_bytes_raw(P2_POSITION, value, sizeof(struct PlayerCoordinate));
    if (read == READ_ERROR) {
        return READ_ERROR;
    }

    value->x = big32_to_little_float((char *) value);
    value->y = big32_to_little_float(&((char *) value)[4]);
    value->z = big32_to_little_float(&((char *) value)[8]);

    return READ_OK;
}

int p2_attack_seq(int32_t *value) {
    return read_4bytes((long long) g_p2.attack_seq_address, value);
}

int p2_move_structs(struct PlayerFrame *player_frame, const uint32_t game_frame) {
    return read_move_structs(P2_MOVE_STRUCT_PTR, player_frame, &g_p2, game_frame);
}

int current_game_frame(uint32_t *value) {
    return read_4bytes(CURRENT_GAME_FRAME, (int32_t *) value);
}

int player_side(int32_t *value) {
    return read_4bytes((long long) g_player_side_address, value);
}

uint64_t player_side_address(void) {
    return g_player_side_address;
}

static int read_raw_input(const long long address, struct RawPlayerInput *input) {
    if (input == NULL) {
        log_error("read_raw_input called with no output");
        return READ_ERROR;
    }

    int32_t value = 0;
    if (read_4bytes(address, &value) == READ_ERROR) {
        log_debug("readed invalid current input");
        return READ_ERROR;
    }

    input->bits = (uint32_t) value;

    return READ_OK;
}

int read_raw_player_input(struct RawPlayerInput *input) {
    return read_raw_input(P1_INPUT, input);
}

int read_raw_player2_input(struct RawPlayerInput *input) {
    return read_raw_input(P2_INPUT, input);
}

bool read_in_practice(void) {
    int32_t value = 0;
    if (read_4bytes(IN_PRACTICE, &value) == READ_ERROR) {
        log_debug("failed to read practice state");
        return false;
    }

    return value != 0;
}

int read_game_state(struct GameFrame *state) {
    int32_t value = 0;

    int result = current_game_frame((uint32_t *) &value);

    if (result == READ_ERROR) {
        log_debug("readed invalid game frame number");
        return READ_ERROR;
    }
    state->game_frame = (uint32_t) value;

    update_moveset_infos(value);

    // Needed because the read is 2 bytes while strucutre holds 1 byte bool
    int16_t temp_p1_connection = 0;
    int16_t temp_p2_connection = 0;

    const struct ReadRange static_ranges[] = {
        {P1_FRAMES_LAST_ACTION, &state->p1.frames_last_action, sizeof(state->p1.frames_last_action)},
        {P1_CONNECTION_BOOL, &temp_p1_connection, sizeof(temp_p1_connection)},
        {P1_RECOVERY_FRAMES, &state->p1.recovery_frames, sizeof(state->p1.recovery_frames)},
        {P1_INTENT, &state->p1.intent, sizeof(state->p1.intent)},
        {P1_MOVE, &state->p1.move_id, sizeof(state->p1.move_id)},
        {P1_STATE, &state->p1.state, sizeof(state->p1.state)},
        {P1_POSITION, &state->p1.position, sizeof(state->p1.position)},
        {(long long) g_p1.attack_seq_address, &state->p1.attack_seq, sizeof(state->p1.attack_seq)},
        {P2_FRAMES_LAST_ACTION, &state->p2.frames_last_action, sizeof(state->p2.frames_last_action)},
        {P2_CONNECTION_BOOL, &temp_p2_connection, sizeof(temp_p2_connection)},
        {P2_RECOVERY_FRAMES, &state->p2.recovery_frames, sizeof(state->p2.recovery_frames)},
        {P2_INTENT, &state->p2.intent, sizeof(state->p2.intent)},
        {P2_MOVE, &state->p2.move_id, sizeof(state->p2.move_id)},
        {P2_STATE, &state->p2.state, sizeof(state->p2.state)},
        {P2_POSITION, &state->p2.position, sizeof(state->p2.position)},
        {(long long) g_p2.attack_seq_address, &state->p2.attack_seq, sizeof(state->p2.attack_seq)},
    };

    if (read_ranges(static_ranges, sizeof(static_ranges) / sizeof(static_ranges[0])) != READ_OK) {
        return READ_ERROR;
    }

    state->p1.frames_last_action = big32_to_little((char *) &state->p1.frames_last_action);
    state->p1.connection = (int8_t) big16_to_little((char *) &temp_p1_connection);
    state->p1.recovery_frames = (uint32_t) big32_to_little((char *) &state->p1.recovery_frames);
    state->p1.intent = big32_to_little((char *) &state->p1.intent);
    state->p1.move_id = big32_to_little((char *) &state->p1.move_id);
    state->p1.state = big32_to_little((char *) &state->p1.state);
    state->p1.position.x = big32_to_little_float((char *) &state->p1.position.x);
    state->p1.position.y = big32_to_little_float((char *) &state->p1.position.y);
    state->p1.position.z = big32_to_little_float((char *) &state->p1.position.z);
    state->p1.attack_seq = big32_to_little((char *) &state->p1.attack_seq);

    state->p2.frames_last_action = big32_to_little((char *) &state->p2.frames_last_action);
    state->p2.connection = (int8_t) big16_to_little((char *) &temp_p2_connection);
    state->p2.recovery_frames = (uint32_t) big32_to_little((char *) &state->p2.recovery_frames);
    state->p2.intent = big32_to_little((char *) &state->p2.intent);
    state->p2.move_id = big32_to_little((char *) &state->p2.move_id);
    state->p2.state = big32_to_little((char *) &state->p2.state);
    state->p2.position.x = big32_to_little_float((char *) &state->p2.position.x);
    state->p2.position.y = big32_to_little_float((char *) &state->p2.position.y);
    state->p2.position.z = big32_to_little_float((char *) &state->p2.position.z);
    state->p2.attack_seq = big32_to_little((char *) &state->p2.attack_seq);

    result = p1_move_structs(&state->p1, state->game_frame);
    if (result == READ_ERROR) {
        log_debug("failed to read p1 move");
        return READ_ERROR;
    }

    result = p2_move_structs(&state->p2, state->game_frame);
    if (result == READ_ERROR) {
        log_debug("failed to read p2 move");
        return READ_ERROR;
    }

    const struct ReadRange damage_ranges[] = {
        {P1_DAMAGE_DEALT, &state->p1.move.damage, sizeof(state->p1.move.damage)},
        {P1_CUMULATIVE_DAMAGE_DEALT, &state->p1.throw_damage, sizeof(state->p1.throw_damage)},
        {P2_DAMAGE_DEALT, &state->p2.move.damage, sizeof(state->p2.move.damage)},
        {P2_CUMULATIVE_DAMAGE_DEALT, &state->p2.throw_damage, sizeof(state->p2.throw_damage)},
    };

    if (read_ranges(damage_ranges, sizeof(damage_ranges) / sizeof(damage_ranges[0])) != READ_OK) {
        return READ_ERROR;
    }

    state->p1.move.damage = (uint32_t) big32_to_little((char *) &state->p1.move.damage);
    state->p1.throw_damage = (uint32_t) big32_to_little((char *) &state->p1.throw_damage);
    state->p2.move.damage = (uint32_t) big32_to_little((char *) &state->p2.move.damage);
    state->p2.throw_damage = (uint32_t) big32_to_little((char *) &state->p2.throw_damage);

    return 0;
}

void set_memory_reader_logging(const bool enabled) {
    g_logging = enabled;
}
