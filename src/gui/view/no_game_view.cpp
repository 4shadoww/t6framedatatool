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

#include <algorithm>

#include <imgui.h> // NOLINT

#include "gui_constants.hpp"

void NoGameView::draw(const ImVec2 canvas, const NoGameViewModel &viewModel) {
    constexpr const char *TEXT = "No game hooked";
    const GameAttachResult result = viewModel.game_attach_result();
    const bool has_reason = result != GameAttachResult::NONE;
    const char *const reason = game_attach_result_text(result);

    ImGui::PushFont(nullptr, OVERLAY_FONT_SIZE);

    const ImVec2 text_size = ImGui::CalcTextSize(TEXT);
    const ImVec2 reason_size = ImGui::CalcTextSize(reason);
    const ImGuiStyle &style = ImGui::GetStyle();

    const float content_width = has_reason ? std::max(text_size.x, reason_size.x) : text_size.x;
    const float line_spacing = has_reason ? style.ItemSpacing.y : 0.0F;
    const float reason_height = has_reason ? reason_size.y : 0.0F;
    const float content_height = text_size.y + line_spacing + reason_height;

    const ImVec2 panel_size(content_width + (style.WindowPadding.x * 2.0F),
                            content_height + (style.WindowPadding.y * 2.0F));

    const RelativePanel panel = {
        .id = "##no_game",
        .horizontal = HorizontalAnchor::LEFT,
        .vertical = VerticalAnchor::CENTER,
        .offset = {0.0F, 0.0F},
        .size = panel_size,
    };

    OverlayCanvas::begin_panel(panel, canvas);
    ImGui::TextUnformatted(TEXT);
    if (has_reason) {
        ImGui::TextUnformatted(reason);
    }
    OverlayCanvas::end_panel();

    ImGui::PopFont();
}
