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

#include "view/no_game_view.hpp"

#include <imgui.h> // NOLINT

#include "gui_constants.hpp"

void NoGameView::draw(const ImVec2 canvas) {
    constexpr const char *TEXT = "No game hooked";

    ImGui::PushFont(nullptr, OVERLAY_FONT_SIZE);

    const ImVec2 text_size = ImGui::CalcTextSize(TEXT);
    const ImGuiStyle &style = ImGui::GetStyle();
    const ImVec2 panel_size(text_size.x + (style.WindowPadding.x * 2.0F), text_size.y + (style.WindowPadding.y * 2.0F));

    const RelativePanel panel = {
        .id = "##no_game",
        .horizontal = HorizontalAnchor::LEFT,
        .vertical = VerticalAnchor::CENTER,
        .offset = {0.0F, 0.0F},
        .size = panel_size,
    };

    OverlayCanvas::begin_panel(panel, canvas);
    ImGui::TextUnformatted(TEXT);
    OverlayCanvas::end_panel();

    ImGui::PopFont();
}
