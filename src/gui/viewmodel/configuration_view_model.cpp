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

#include <chrono>
#include <utility>

#include "configuration_manager.hpp"
#include "event_bus.hpp"
#include "frame_dumper.h"
#include "input_dumper.h"
#include "memory_reader_types.h"

namespace {

constexpr auto TOAST_DURATION = std::chrono::seconds(2);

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

bool ConfigurationViewModel::start_recording() {
    if (is_recording()) {
        return true;
    }
    if (m_frame_dump_path.empty() && m_input_dump_path.empty()) {
        toast("Set an output path");
        return false;
    }

    if (!m_frame_dump_path.empty()) {
        if (frame_dump_start(m_frame_dump_path.c_str()) == READ_OK) {
            m_frame_recording = true;
        } else {
            toast("Failed to start frame data recording");
        }
    }
    if (!m_input_dump_path.empty()) {
        if (input_dump_start(m_input_dump_path.c_str()) == READ_OK) {
            m_input_recording = true;
        } else {
            toast("Failed to start input recording");
        }
    }

    return is_recording();
}

void ConfigurationViewModel::stop_recording() {
    bool stopped = false;
    if (m_frame_recording) {
        frame_dump_stop();
        m_frame_recording = false;
        stopped = true;
    }
    if (m_input_recording) {
        input_dump_stop();
        m_input_recording = false;
        stopped = true;
    }
    if (stopped) {
        toast("Recording stopped");
    }
}

bool ConfigurationViewModel::is_recording() const {
    return m_frame_recording || m_input_recording;
}

bool ConfigurationViewModel::is_frame_recording() const {
    return m_frame_recording;
}

bool ConfigurationViewModel::is_input_recording() const {
    return m_input_recording;
}
