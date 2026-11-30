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

#ifndef DUMP_PATH_H
#define DUMP_PATH_H

#include <stddef.h>

#define DUMP_PATH_MAX 1024

/*
 * Return a path that does not overwrite an existing file.
 * Inserts _1, _2, ... before the extension. If there is no extension,
 * the suffix is appended to the file name.
 * @param path requested path
 * @param out output buffer
 * @param out_size output buffer size
 * @return 0 on success, -1 on error
 */
int dump_path_unique(const char *path, char *out, size_t out_size);

#endif
