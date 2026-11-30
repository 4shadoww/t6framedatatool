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

#include "input_dumper.h"

#include <pthread.h>
#include <stdio.h>
#include <string.h>

#include "dump_path.h"
#include "dump_session.h"
#include "logging.h"
#include "memory_reader_types.h"

static FILE *g_input_dump = NULL;
static pthread_mutex_t g_input_dump_mutex = PTHREAD_MUTEX_INITIALIZER;
static uint64_t g_input_dump_bytes = 0;
static uint64_t g_input_dump_max_bytes = 0;

static const struct InputDumpHeader input_dump_header = {
    .magic = {'T', '6', 'M', 'S'},
    .version = INPUT_DUMP_VERSION,
    .record_size = sizeof(struct InputDumpRecord),
};

bool input_dump_active(void) {
    pthread_mutex_lock(&g_input_dump_mutex);
    const bool active = g_input_dump != NULL;
    pthread_mutex_unlock(&g_input_dump_mutex);
    return active;
}

void input_dump_set_max_bytes(const uint64_t max_bytes) {
    pthread_mutex_lock(&g_input_dump_mutex);
    g_input_dump_max_bytes = max_bytes;
    pthread_mutex_unlock(&g_input_dump_mutex);
}

int input_dump_start(const char *base_path) {
    if (base_path == NULL || base_path[0] == '\0') {
        log_error("no input dump base path given");
        return READ_ERROR;
    }

    char path[INPUT_DUMP_PATH_MAX];
    const size_t base_len = strlen(base_path);
    const size_t extension_len = strlen(INPUT_DUMP_EXTENSION);
    bool has_extension = false;
    if (base_len >= extension_len) {
        has_extension = strcmp(base_path + base_len - extension_len, INPUT_DUMP_EXTENSION) == 0;
    }

    // NOLINTNEXTLINE(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
    const int written = snprintf(path,
                                 sizeof(path),
                                 has_extension ? "%s" : "%s%s",
                                 base_path,
                                 has_extension ? "" : INPUT_DUMP_EXTENSION);
    if (written < 0 || written >= (int) sizeof(path)) {
        log_error("input dump path is too long");
        return READ_ERROR;
    }

    char unique_path[DUMP_PATH_MAX];
    if (dump_path_unique(path, unique_path, sizeof(unique_path)) != 0) {
        log_error("failed to find a free input dump path for \"%s\"", path);
        return READ_ERROR;
    }

    pthread_mutex_lock(&g_input_dump_mutex);
    if (g_input_dump != NULL) {
        pthread_mutex_unlock(&g_input_dump_mutex);
        log_error("input dump is already open");
        return READ_ERROR;
    }

    FILE *const file = fopen(unique_path, "wb");
    if (file == NULL) {
        pthread_mutex_unlock(&g_input_dump_mutex);
        log_error("failed to open input dump \"%s\"", unique_path);
        return READ_ERROR;
    }

    if (fwrite(&input_dump_header, sizeof(input_dump_header), 1, file) != 1) {
        if (fclose(file) != 0) {
            log_error("failed to close input dump");
        }
        pthread_mutex_unlock(&g_input_dump_mutex);
        log_error("failed to write input dump header");
        return READ_ERROR;
    }

    g_input_dump = file;
    g_input_dump_bytes = sizeof(input_dump_header);
    dump_session_reset();
    pthread_mutex_unlock(&g_input_dump_mutex);

    log_info("recording input dump to \"%s\"", unique_path);

    return READ_OK;
}

int input_dump_write(const uint32_t game_frame, const uint32_t raw) {
    pthread_mutex_lock(&g_input_dump_mutex);
    if (g_input_dump == NULL) {
        pthread_mutex_unlock(&g_input_dump_mutex);
        return READ_OK;
    }

    if (dump_session_limit_reached()) {
        const int result = fclose(g_input_dump);
        g_input_dump = NULL;
        pthread_mutex_unlock(&g_input_dump_mutex);
        if (result != 0) {
            log_error("failed to close input dump");
        }
        log_info("input dump stopped: recording size limit reached");
        return READ_OK;
    }

    const struct InputDumpRecord record = {
        .game_frame = game_frame,
        .raw = raw,
    };

    if (g_input_dump_max_bytes != 0 && g_input_dump_bytes + sizeof(record) > g_input_dump_max_bytes) {
        const int result = fclose(g_input_dump);
        g_input_dump = NULL;
        dump_session_mark_limit_reached();
        pthread_mutex_unlock(&g_input_dump_mutex);
        if (result != 0) {
            log_error("failed to close input dump");
        }
        log_info("input dump size limit reached");
        return READ_OK;
    }

    bool failed = false;
    if (fwrite(&record, sizeof(record), 1, g_input_dump) != 1 || fflush(g_input_dump) != 0) {
        failed = true;
    } else {
        g_input_dump_bytes += sizeof(record);
    }
    pthread_mutex_unlock(&g_input_dump_mutex);

    if (failed) {
        log_error("failed to write input dump record");
        return READ_ERROR;
    }

    return READ_OK;
}

void input_dump_stop(void) {
    pthread_mutex_lock(&g_input_dump_mutex);
    if (g_input_dump == NULL) {
        pthread_mutex_unlock(&g_input_dump_mutex);
        return;
    }

    const int result = fclose(g_input_dump);
    g_input_dump = NULL;
    g_input_dump_bytes = 0;
    pthread_mutex_unlock(&g_input_dump_mutex);
    dump_session_reset();

    if (result != 0) {
        log_error("failed to close input dump");
    } else {
        log_info("input dump stopped");
    }
}
