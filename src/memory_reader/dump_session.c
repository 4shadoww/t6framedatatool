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

#include "dump_session.h"

#include <stdatomic.h>

static atomic_bool g_limit_reached = false;

void dump_session_reset(void) {
    atomic_store_explicit(&g_limit_reached, false, memory_order_relaxed);
}

void dump_session_mark_limit_reached(void) {
    atomic_store_explicit(&g_limit_reached, true, memory_order_relaxed);
}

bool dump_session_limit_reached(void) {
    return atomic_load_explicit(&g_limit_reached, memory_order_relaxed);
}
