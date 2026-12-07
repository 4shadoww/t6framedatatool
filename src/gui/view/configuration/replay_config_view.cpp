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

#include "view/configuration/replay_config_view.hpp"

#include <imgui.h> // NOLINT
#include <imgui_stdlib.h> // NOLINT

void ReplayConfigView::draw(ConfigurationViewModel &viewModel) {
#ifdef _WIN32
    ImGui::TextUnformatted("Replay not supported on Windows");
#else
    const bool recording = viewModel.is_recording();
    const bool playing = viewModel.is_macro_playing();

    ImGui::TextUnformatted("Macros");
    bool macros_enabled = viewModel.macros_enabled();
    if (ImGui::Checkbox("Enable macros", &macros_enabled)) {
        macros_enabled = viewModel.set_macros_enabled(macros_enabled);
    }
    bool strip_empty_frames = viewModel.configuration().replay.strip_empty_frames;
    if (ImGui::Checkbox("Strip empty frames", &strip_empty_frames)) {
        viewModel.configuration().replay.strip_empty_frames = strip_empty_frames;
    }
    if (!vgamepad_available()) {
        ImGui::TextUnformatted("Virtual gamepad is not available");
    }
    for (std::size_t i = 0; i < MACRO_SLOT_COUNT; i++) {
        ImGui::BeginDisabled(!macros_enabled || recording || playing);
        ImGui::PushID(static_cast<int>(i));
        ImGui::Text("Macro %zu", i + 1);
        ImGui::InputText("Move script", &viewModel.macro_path(static_cast<int>(i)));
        const bool active = viewModel.active_macro_slot() == static_cast<int>(i) && viewModel.is_macro_playing();
        ImGui::EndDisabled();
        ImGui::BeginDisabled(!macros_enabled || recording);
        // Play button
        if (ImGui::Button(active ? "Stop" : "Play")) {
            viewModel.toggle_macro(static_cast<int>(i));
        }
        ImGui::SameLine();
        ImGui::Text("Macro %zu", i + 1);
        ImGui::PopID();
        ImGui::EndDisabled();
    }
#endif
}
