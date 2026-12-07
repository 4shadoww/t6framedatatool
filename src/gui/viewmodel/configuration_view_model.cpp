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

#include "viewmodel/configuration_view_model.hpp"

#include <algorithm>
#include <chrono>
#include <utility>

#include "configuration_manager.hpp"
#include "event_bus.hpp"
#include "frame_dumper.h"
#include "input_dumper.h"
#include "memory_reader_types.h"

namespace {

constexpr auto TOAST_DURATION = std::chrono::seconds(2);
constexpr uint64_t BYTES_PER_MB = 1024ULL * 1024ULL;

} // namespace

ConfigurationViewModel::ConfigurationViewModel(ConfigurationData *configuration) noexcept
    : m_configuration(configuration) {
    EventBus::subscribe<KeyEvent>(this);
}

void ConfigurationViewModel::on_event(const KeyEvent &event) {
    if (!event.pressed) {
        return;
    }

    if (event.key == m_configuration->keybindings.open_config) {
        set_open(!is_open());
    } else if (event.key == m_configuration->keybindings.record_toggle) {
        if (is_recording()) {
            stop_recording();
        } else {
            start_recording();
        }
    } else if (event.key == m_configuration->keybindings.macro1) {
        toggle_macro(0);
    } else if (event.key == m_configuration->keybindings.macro2) {
        toggle_macro(1);
    } else if (event.key == m_configuration->keybindings.macro3) {
        toggle_macro(2);
    }
}

void ConfigurationViewModel::set_open(const bool value) {
    m_model.open = value;
}

bool ConfigurationViewModel::is_open() const {
    return m_model.open;
}

void ConfigurationViewModel::set_disable_config_button(const bool value) {
    if (value && !m_configuration->ui.disable_config_button) {
        toast(std::string("Button hidden. ") + key_name(m_configuration->keybindings.open_config) +
              " opens configuration.");
    }

    m_configuration->ui.disable_config_button = value;
}

void ConfigurationViewModel::set_save_path(std::filesystem::path path) {
    m_save_path = std::move(path);
}

bool ConfigurationViewModel::save() {
    if (m_save_path.empty()) {
        return false;
    }

    const bool saved = ConfigurationManager::save(m_save_path, *m_configuration);
    if (saved) {
        toast("Configuration saved");
    }

    return saved;
}

void ConfigurationViewModel::reset_to_defaults() {
    *m_configuration = ConfigurationData{};
    toast("Configuration reset");
}

void ConfigurationViewModel::toast(std::string message) {
    m_model.toast_text = std::move(message);
    m_model.toast_active = true;
    m_model.toast_expires_at = std::chrono::steady_clock::now() + TOAST_DURATION;
}

bool ConfigurationViewModel::toast_visible() {
    if (!m_model.toast_active) {
        return false;
    }

    if (std::chrono::steady_clock::now() >= m_model.toast_expires_at) {
        m_model.toast_active = false;
        return false;
    }

    return true;
}

const std::string &ConfigurationViewModel::toast_message() const {
    return m_model.toast_text;
}

ConfigurationData &ConfigurationViewModel::configuration() {
    return *m_configuration;
}

const ConfigurationData &ConfigurationViewModel::configuration() const {
    return *m_configuration;
}

void ConfigurationViewModel::set_show_hit_level(const bool value) {
    m_model.show_hit_level = value;
}

bool ConfigurationViewModel::show_hit_level() const {
    return m_model.show_hit_level;
}

std::string &ConfigurationViewModel::frame_dump_path() {
    return m_frame_dump_path;
}

std::string &ConfigurationViewModel::input_dump_path() {
    return m_input_dump_path;
}

const std::string &ConfigurationViewModel::frame_dump_path() const {
    return m_frame_dump_path;
}

const std::string &ConfigurationViewModel::input_dump_path() const {
    return m_input_dump_path;
}

int ConfigurationViewModel::max_recording_mb() const {
    return m_max_recording_mb;
}

void ConfigurationViewModel::set_max_recording_mb(const int value) {
    m_max_recording_mb = std::max(MIN_MAX_RECORDING_MB, value);
}

bool ConfigurationViewModel::start_recording() {
    if (is_recording()) {
        return true;
    }
    if (is_macro_playing()) {
        stop_macro();
    }
    if (m_frame_dump_path.empty() && m_input_dump_path.empty()) {
        toast("Set an output path");
        return false;
    }

    const uint64_t max_bytes = static_cast<uint64_t>(m_max_recording_mb) * BYTES_PER_MB;
    if (!m_frame_dump_path.empty()) {
        frame_dump_set_max_bytes(max_bytes);
        if (frame_dump_start(m_frame_dump_path.c_str()) != READ_OK) {
            toast("Failed to start frame data recording");
        }
    }
    if (!m_input_dump_path.empty()) {
        input_dump_set_max_bytes(max_bytes);
        if (input_dump_start(m_input_dump_path.c_str()) != READ_OK) {
            toast("Failed to start input recording");
        }
    }

    return is_recording();
}

void ConfigurationViewModel::stop_recording() {
    const bool frame = frame_dump_active();
    const bool input = input_dump_active();
    if (frame) {
        frame_dump_stop();
    }
    if (input) {
        input_dump_stop();
    }
    if (frame || input) {
        toast("Recording stopped");
    }
}

bool ConfigurationViewModel::is_recording() {
    return frame_dump_active() || input_dump_active();
}

bool ConfigurationViewModel::is_frame_recording() {
    return frame_dump_active();
}

bool ConfigurationViewModel::is_input_recording() {
    return input_dump_active();
}

std::string &ConfigurationViewModel::macro_path(const int slot) {
    return m_configuration->replay.macro_paths.at(static_cast<std::size_t>(slot));
}

const std::string &ConfigurationViewModel::macro_path(const int slot) const {
    return m_configuration->replay.macro_paths.at(static_cast<std::size_t>(slot));
}

bool ConfigurationViewModel::macros_enabled() const {
    return m_macros_enabled;
}

bool ConfigurationViewModel::set_macros_enabled(const bool value) {
    if (value == m_macros_enabled) {
        return m_macros_enabled;
    }

    if (value) {
        if (!vgamepad_available()) {
            toast("Virtual gamepad is not available");
            return false;
        }
        if (!m_macro_player.enable()) {
            toast("Failed to create virtual gamepad");
            return false;
        }
        m_macros_enabled = true;
        toast("Macros enabled");
    } else {
        stop_macro();
        m_macro_player.disable();
        m_macros_enabled = false;
        toast("Macros disabled");
    }

    return m_macros_enabled;
}

void ConfigurationViewModel::toggle_macro(const int slot) {
    if (!m_macros_enabled) {
        toast("Enable macros first");
        return;
    }

    if (slot < 0) {
        return;
    }

    const auto index = static_cast<std::size_t>(slot);
    if (index >= MACRO_SLOT_COUNT) {
        return;
    }

    if (m_macro_player.is_playing() && m_active_macro_slot == slot) {
        stop_macro();
        return;
    }

    play_macro(slot);
}

void ConfigurationViewModel::play_macro(const int slot) {
    if (!m_macros_enabled) {
        toast("Enable macros first");
        return;
    }

    if (is_recording()) {
        toast("Stop recording first");
        return;
    }

    const std::string &path = m_configuration->replay.macro_paths.at(static_cast<std::size_t>(slot));
    if (path.empty()) {
        toast("Set a macro path");
        return;
    }

    stop_macro();
    if (m_macro_player.start(path, m_configuration->replay.strip_empty_frames)) {
        m_active_macro_slot = slot;
        toast("Macro playing");
    } else {
        toast("Failed to start macro");
    }
}

void ConfigurationViewModel::stop_macro() {
    m_macro_player.stop();
    m_active_macro_slot = -1;
}

bool ConfigurationViewModel::is_macro_playing() const {
    return m_macro_player.is_playing();
}

int ConfigurationViewModel::active_macro_slot() const {
    return m_active_macro_slot;
}
