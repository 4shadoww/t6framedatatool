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

#ifndef GUI_CONSTANTS_HPP
#define GUI_CONSTANTS_HPP

#define WINDOW_NAME "T6FDTOOL"
#define ANALYSER_START_INTERVAL 1

constexpr float OVERLAY_FONT_SIZE = 25.0F;
constexpr float REFERENCE_UI_HEIGHT = 1080.0F;
constexpr double TARGET_FPS = 60.0;
constexpr int MAX_WIDTH = static_cast<int>(OVERLAY_FONT_SIZE * 24.0F);
constexpr int MAX_HEIGTH = static_cast<int>(OVERLAY_FONT_SIZE * 12.0F);

// RPSC3 Window properties
#define RPSC3_CLASS "rpcs3"
#define RPSC3_NAME "fps:"

#endif
