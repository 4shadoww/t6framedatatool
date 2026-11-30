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

#include "dump_path.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#define DUMP_PATH_MAX_ATTEMPTS 1000

static bool file_exists(const char *path) {
    struct stat st;
    return stat(path, &st) == 0;
}

static const char *file_name(const char *path) {
    const char *slash = strrchr(path, '/');
    const char *backslash = strrchr(path, '\\');
    if (backslash != NULL && (slash == NULL || backslash > slash)) {
        slash = backslash;
    }
    return slash == NULL ? path : slash + 1;
}

int dump_path_unique(const char *path, char *out, size_t out_size) {
    if (path == NULL || out == NULL || out_size == 0) {
        return -1;
    }

    const size_t path_len = strlen(path);
    if (path_len >= out_size) {
        return -1;
    }

    if (!file_exists(path)) {
        // NOLINTNEXTLINE(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
        memcpy(out, path, path_len + 1);
        return 0;
    }

    const char *const name = file_name(path);
    const char *const dot = strrchr(name, '.');
    bool has_extension = false;
    if (dot != NULL && dot != name) {
        has_extension = true;
    }
    const size_t stem_len = has_extension ? (size_t) (dot - path) : path_len;
    const size_t extension_len = has_extension ? path_len - stem_len : 0;
    const char *const extension = has_extension ? path + stem_len : "";

    for (unsigned int index = 1; index <= DUMP_PATH_MAX_ATTEMPTS; index++) {
        const int written =
            // NOLINTNEXTLINE(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
            snprintf(out, out_size, "%.*s_%u%.*s", (int) stem_len, path, index, (int) extension_len, extension);
        if (written < 0 || (size_t) written >= out_size) {
            return -1;
        }
        if (!file_exists(out)) {
            return 0;
        }
    }

    return -1;
}
