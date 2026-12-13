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

#include "view/configuration_view.hpp"

#include <imgui.h> // NOLINT

#include "gui_constants.hpp"
#include "platform_gui.hpp"
#include "version.hpp"
#include "view/configuration/keybindings_config_view.hpp"
#include "view/configuration/record_config_view.hpp"
#include "view/configuration/replay_config_view.hpp"
#include "view/configuration/ui_config_view.hpp"

RelativePanel ConfigurationView::panel(const ImVec2 canvas) {
    constexpr float WIDTH_SCALE = 0.8F;
    constexpr float HEIGHT_SCALE = 0.8F;

    return {
        .id = "##configuration",
        .horizontal = HorizontalAnchor::CENTER,
        .vertical = VerticalAnchor::CENTER,
        .offset = {0.0F, 0.0F},
        .size = {canvas.x * WIDTH_SCALE, canvas.y * HEIGHT_SCALE},
    };
}

void ConfigurationView::draw(const ImVec2 canvas, ConfigurationViewModel &viewModel) {
    if (!viewModel.is_open()) {
        // Not open nothing to draw
        return;
    }
    OverlayCanvas::begin_panel(panel(canvas), canvas);

    if (ImGui::IsWindowHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        platform_focus_overlay();
    }

    const float content_padding = ui::em(2.0F);
    const ImVec2 content_padding_y = ui::em(0.0F, 0.5F);

    ImGui::PushFont(nullptr, OVERLAY_FONT_SIZE);

    bool hide_save = false;
    if (ImGui::BeginTabBar("##configuration_tabs")) {
        if (ImGui::BeginTabItem("User Interface")) {
            ImGui::Dummy(content_padding_y);
            ImGui::Indent(content_padding);
            UiConfigView::draw(viewModel);
            ImGui::Unindent(content_padding);
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Keybindings")) {
            ImGui::Dummy(content_padding_y);
            ImGui::Indent(content_padding);
            KeybindingsConfigView::draw(viewModel);
            ImGui::Unindent(content_padding);
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Record")) {
            hide_save = true;
            ImGui::Dummy(content_padding_y);
            ImGui::Indent(content_padding);
            RecordConfigView::draw(viewModel);
            ImGui::Unindent(content_padding);
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Replay")) {
            ImGui::Dummy(content_padding_y);
            ImGui::Indent(content_padding);
            ReplayConfigView::draw(viewModel);
            ImGui::Unindent(content_padding);
            ImGui::EndTabItem();
        }

        ImGui::EndTabBar();
    }

    const float close_button_size = ui::em(1.5F);
    const ImVec2 content_max = ImGui::GetWindowContentRegionMax();
    ImGui::SetCursorPos(ImVec2(content_max.x - close_button_size, 0.0F));
    if (ImGui::Button("X", ImVec2(close_button_size, close_button_size))) {
        viewModel.set_open(false);
    }

    if (!hide_save) {
        draw_config_buttons(viewModel, content_max);
    }

    if (viewModel.toast_visible()) {
        const char *const text = viewModel.toast_message().c_str();
        const ImVec2 text_size = ImGui::CalcTextSize(text);
        const ImVec2 window_position = ImGui::GetWindowPos();
        const ImVec2 window_size = ImGui::GetWindowSize();
        const ImVec2 text_position(window_position.x + ((window_size.x - text_size.x) * 0.5F),
                                   window_position.y + ((window_size.y - text_size.y) * 0.5F));

        ImGui::GetWindowDrawList()->AddText(text_position, ImGui::GetColorU32(ImGuiCol_TextDisabled), text);
    }

    const char *const version_text = "v" VERSION;
    const ImVec2 version_size = ImGui::CalcTextSize(version_text);
    const ImVec2 window_position = ImGui::GetWindowPos();
    const ImVec2 window_size = ImGui::GetWindowSize();
    const float version_padding = ui::em(0.6F);
    const ImVec2 version_position(window_position.x + window_size.x - version_size.x - version_padding,
                                  window_position.y + window_size.y - version_size.y - version_padding);
    ImGui::GetWindowDrawList()->AddText(version_position, ImGui::GetColorU32(ImGuiCol_TextDisabled), version_text);

    ImGui::PopFont();

    OverlayCanvas::end_panel();
}

void ConfigurationView::draw_config_buttons(ConfigurationViewModel &viewModel, const ImVec2 content_max) {
    const float button_width = ui::em(4.0F);
    const float button_height = ui::em(1.5F);
    const float button_padding = ui::em(1.0F);
    const float button_gap = ui::em(1.0F);
    const ImVec2 content_min = ImGui::GetWindowContentRegionMin();
    const float button_y = content_max.y - button_height - button_padding;
    ImGui::SetCursorPos(ImVec2(content_min.x + button_padding, button_y));
    if (ImGui::Button("Save", ImVec2(button_width, button_height))) {
        (void) viewModel.save();
    }
    ImGui::SetCursorPos(ImVec2(content_min.x + button_padding + button_width + button_gap, button_y));
    if (ImGui::Button("Reset", ImVec2(button_width, button_height))) {
        viewModel.reset_to_defaults();
    }
}
