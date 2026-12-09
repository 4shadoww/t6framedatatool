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

#include "frame_dumper.h"

#include <pthread.h>
#include <stdio.h>
#include <string.h>

#include "dump_path.h"
#include "dump_session.h"
#include "logging.h"
#include "memory_reader_types.h"

static FILE *g_frame_dump = NULL;
static pthread_mutex_t g_frame_dump_mutex = PTHREAD_MUTEX_INITIALIZER;
static uint64_t g_frame_dump_bytes = 0;
static uint64_t g_frame_dump_max_bytes = 0;

static const struct FrameDumpHeader frame_dump_header = {
    .magic = {'T', '6', 'F', 'D'},
    .version = FRAME_DUMP_VERSION,
    .record_size = sizeof(struct FrameDumpRecord),
};

bool frame_dump_active(void) {
    pthread_mutex_lock(&g_frame_dump_mutex);
    const bool active = g_frame_dump != NULL;
    pthread_mutex_unlock(&g_frame_dump_mutex);
    return active;
}

void frame_dump_set_max_bytes(const uint64_t max_bytes) {
    pthread_mutex_lock(&g_frame_dump_mutex);
    g_frame_dump_max_bytes = max_bytes;
    pthread_mutex_unlock(&g_frame_dump_mutex);
}

int frame_dump_start(const char *base_path) {
    if (base_path == NULL || base_path[0] == '\0') {
        log_error("no frame dump path given");
        return READ_ERROR;
    }

    char path[DUMP_PATH_MAX];
    const size_t base_len = strlen(base_path);
    const size_t extension_len = strlen(FRAME_DUMP_EXTENSION);
    bool has_extension = false;
    if (base_len >= extension_len) {
        has_extension = strcmp(base_path + base_len - extension_len, FRAME_DUMP_EXTENSION) == 0;
    }

    // NOLINTNEXTLINE(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
    const int written = snprintf(path,
                                 sizeof(path),
                                 has_extension ? "%s" : "%s%s",
                                 base_path,
                                 has_extension ? "" : FRAME_DUMP_EXTENSION);
    if (written < 0 || written >= (int) sizeof(path)) {
        log_error("frame dump path is too long");
        return READ_ERROR;
    }

    char unique_path[DUMP_PATH_MAX];
    if (dump_path_unique(path, unique_path, sizeof(unique_path)) != 0) {
        log_error("failed to find a free frame dump path for \"%s\"", path);
        return READ_ERROR;
    }

    pthread_mutex_lock(&g_frame_dump_mutex);
    if (g_frame_dump != NULL) {
        pthread_mutex_unlock(&g_frame_dump_mutex);
        log_error("frame dump is already open");
        return READ_ERROR;
    }

    FILE *const file = fopen(unique_path, "wb");
    if (file == NULL) {
        pthread_mutex_unlock(&g_frame_dump_mutex);
        log_error("failed to open frame dump \"%s\"", unique_path);
        return READ_ERROR;
    }

    if (fwrite(&frame_dump_header, sizeof(frame_dump_header), 1, file) != 1) {
        if (fclose(file) != 0) {
            log_error("failed to close frame dump");
        }
        pthread_mutex_unlock(&g_frame_dump_mutex);
        log_error("failed to write frame dump header");
        return READ_ERROR;
    }

    g_frame_dump = file;
    g_frame_dump_bytes = sizeof(frame_dump_header);
    dump_session_reset();
    pthread_mutex_unlock(&g_frame_dump_mutex);

    log_info("recording frame dump to \"%s\"", unique_path);

    return READ_OK;
}

int frame_dump_write(const struct GameFrame *frame, const int32_t player_side) {
    if (frame == NULL) {
        log_error("frame dump record has no frame");
        return READ_ERROR;
    }

    pthread_mutex_lock(&g_frame_dump_mutex);
    if (g_frame_dump == NULL) {
        pthread_mutex_unlock(&g_frame_dump_mutex);
        return READ_OK;
    }

    if (dump_session_limit_reached()) {
        const int result = fclose(g_frame_dump);
        g_frame_dump = NULL;
        pthread_mutex_unlock(&g_frame_dump_mutex);
        if (result != 0) {
            log_error("failed to close frame dump");
        }
        log_info("frame dump stopped: recording size limit reached");
        return READ_OK;
    }

    const struct FrameDumpRecord record = {
        .player_side = player_side,
        .frame = *frame,
    };

    if (g_frame_dump_max_bytes != 0 && g_frame_dump_bytes + sizeof(record) > g_frame_dump_max_bytes) {
        const int result = fclose(g_frame_dump);
        g_frame_dump = NULL;
        dump_session_mark_limit_reached();
        pthread_mutex_unlock(&g_frame_dump_mutex);
        if (result != 0) {
            log_error("failed to close frame dump");
        }
        log_info("frame dump size limit reached");
        return READ_OK;
    }

    bool failed = false;
    if (fwrite(&record, sizeof(record), 1, g_frame_dump) != 1 || fflush(g_frame_dump) != 0) {
        failed = true;
    } else {
        g_frame_dump_bytes += sizeof(record);
    }
    pthread_mutex_unlock(&g_frame_dump_mutex);

    if (failed) {
        log_error("failed to write frame dump record");
        return READ_ERROR;
    }

    return READ_OK;
}

void frame_dump_stop(void) {
    pthread_mutex_lock(&g_frame_dump_mutex);
    if (g_frame_dump == NULL) {
        pthread_mutex_unlock(&g_frame_dump_mutex);
        return;
    }

    const int result = fclose(g_frame_dump);
    g_frame_dump = NULL;
    g_frame_dump_bytes = 0;
    pthread_mutex_unlock(&g_frame_dump_mutex);
    dump_session_reset();

    if (result != 0) {
        log_error("failed to close frame dump");
    } else {
        log_info("frame dump stopped");
    }
}
