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

#include "view/configuration/keybindings_config_view.hpp"

#include <imgui.h> // NOLINT

#include "input_key.hpp"

namespace {

void draw_key_combo(const char *const label, Key &key, const Key other_key) {
    if (!ImGui::BeginCombo(label, key_name(key))) {
        return;
    }

    for (std::size_t i = 0; i < KEY_COUNT; i++) {
        const auto option = static_cast<Key>(i);
        const bool selected = key == option;
        ImGui::BeginDisabled(option == other_key && option != key);
        if (ImGui::Selectable(key_name(option), selected)) {
            key = option;
        }
        ImGui::EndDisabled();
        if (selected) {
            ImGui::SetItemDefaultFocus();
        }
    }

    ImGui::EndCombo();
}

} // namespace

void KeybindingsConfigView::draw(ConfigurationViewModel &viewModel) {
    ConfigurationData::Keybindings &keybindings = viewModel.configuration().keybindings;
    draw_key_combo("Open configuration", keybindings.open_config, keybindings.record_toggle);
    draw_key_combo("Start/stop recording", keybindings.record_toggle, keybindings.open_config);
}
