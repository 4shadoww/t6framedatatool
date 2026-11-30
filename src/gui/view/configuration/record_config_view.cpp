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

#include "view/configuration/record_config_view.hpp"

#include <imgui.h> // NOLINT
#include <imgui_stdlib.h> // NOLINT

void RecordConfigView::draw(ConfigurationViewModel &viewModel) {
    const bool recording = viewModel.is_recording();

    ImGui::TextUnformatted("Recording");
    ImGui::BeginDisabled(recording);
    ImGui::InputText("Frame data output", &viewModel.frame_dump_path());
    ImGui::InputText("Move script output", &viewModel.input_dump_path());
    int max_mb = viewModel.max_recording_mb();
    if (ImGui::InputInt("Max recording size (MB)", &max_mb)) {
        viewModel.set_max_recording_mb(max_mb);
    }
    ImGui::EndDisabled();

    if (recording) {
        if (ImGui::Button("Stop recording")) {
            viewModel.stop_recording();
        }
        if (viewModel.is_frame_recording()) {
            ImGui::TextUnformatted("Recording frame data");
        }
        if (viewModel.is_input_recording()) {
            ImGui::TextUnformatted("Recording input");
        }
    } else if (ImGui::Button("Start recording")) {
        viewModel.start_recording();
    }
}
