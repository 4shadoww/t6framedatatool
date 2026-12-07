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

#include "configuration_manager.hpp"

#include <algorithm>
#include <fstream>
#include <optional>
#include <string>

#include <toml++/toml.hpp> // NOLINT

#include "logging.h"
#include "platform_configuration.hpp"

namespace {

constexpr const char *DEFAULT_CONFIGURATION_FILE = "config.toml";
constexpr const char *UI_KEY = "ui";
constexpr const char *SHOW_COMMAND_HISTORY_KEY = "show_command_history";
constexpr const char *SHOW_PLAYER2_COMMAND_HISTORY_KEY = "show_player2_command_history";
constexpr const char *SHOW_OWN_FRAME_DATA_KEY = "show_own_frame_data";
constexpr const char *SHOW_OPPONENT_FRAME_DATA_KEY = "show_opponent_frame_data";
constexpr const char *SHOW_ONLY_IN_PRACTICE_KEY = "show_only_in_practice";
constexpr const char *DISABLE_CONFIG_BUTTON_KEY = "disable_config_button";
constexpr const char *SHOW_MOVE_TIMELINE_KEY = "show_move_timeline";
constexpr const char *UI_SCALE_KEY = "scale";
constexpr const char *KEYBINDINGS_KEY = "keybindings";
constexpr const char *OPEN_CONFIG_KEY = "open_config";
constexpr const char *RECORD_TOGGLE_KEY = "record_toggle";
constexpr const char *MACRO_1_KEY = "macro_1";
constexpr const char *MACRO_2_KEY = "macro_2";
constexpr const char *MACRO_3_KEY = "macro_3";
constexpr const char *REPLAY_KEY = "replay";
constexpr const char *MACRO_1_PATH_KEY = "macro_1_path";
constexpr const char *MACRO_2_PATH_KEY = "macro_2_path";
constexpr const char *MACRO_3_PATH_KEY = "macro_3_path";
constexpr const char *STRIP_EMPTY_FRAMES_KEY = "strip_empty_frames";

void load_ui(const toml::table &table, ConfigurationData::Ui &ui) {
    if (const toml::value<bool> *const value = table.get_as<bool>(SHOW_COMMAND_HISTORY_KEY)) {
        ui.show_command_history = value->get();
    }

    if (const toml::value<bool> *const value = table.get_as<bool>(SHOW_PLAYER2_COMMAND_HISTORY_KEY)) {
        ui.show_player2_command_history = value->get();
    }

    if (const toml::value<bool> *const value = table.get_as<bool>(SHOW_OWN_FRAME_DATA_KEY)) {
        ui.show_own_frame_data = value->get();
    }

    if (const toml::value<bool> *const value = table.get_as<bool>(SHOW_OPPONENT_FRAME_DATA_KEY)) {
        ui.show_opponent_frame_data = value->get();
    }

    if (const toml::value<bool> *const value = table.get_as<bool>(SHOW_ONLY_IN_PRACTICE_KEY)) {
        ui.show_only_in_practice = value->get();
    }

    if (const toml::value<bool> *const value = table.get_as<bool>(DISABLE_CONFIG_BUTTON_KEY)) {
        ui.disable_config_button = value->get();
    }

    if (const toml::value<bool> *const value = table.get_as<bool>(SHOW_MOVE_TIMELINE_KEY)) {
        ui.show_move_timeline = value->get();
    }

    if (const toml::node *const node = table.get(UI_SCALE_KEY)) {
        if (const auto value = node->value<double>()) {
            ui.scale = std::clamp(static_cast<float>(*value), MIN_UI_SCALE, MAX_UI_SCALE);
        }
    }
}

toml::table save_ui(const ConfigurationData::Ui &ui) {
    return toml::table{
        {SHOW_COMMAND_HISTORY_KEY, ui.show_command_history},
        {SHOW_PLAYER2_COMMAND_HISTORY_KEY, ui.show_player2_command_history},
        {SHOW_OWN_FRAME_DATA_KEY, ui.show_own_frame_data},
        {SHOW_OPPONENT_FRAME_DATA_KEY, ui.show_opponent_frame_data},
        {SHOW_ONLY_IN_PRACTICE_KEY, ui.show_only_in_practice},
        {DISABLE_CONFIG_BUTTON_KEY, ui.disable_config_button},
        {SHOW_MOVE_TIMELINE_KEY, ui.show_move_timeline},
        {UI_SCALE_KEY, static_cast<double>(ui.scale)},
    };
}

std::optional<Key> load_key(const toml::table &table, const char *const name) {
    const toml::node *const node = table.get(name);
    if (node == nullptr) {
        return std::nullopt;
    }

    const auto value = node->value<std::string>();
    if (!value) {
        return std::nullopt;
    }

    return key_from_name(*value);
}

void load_keybindings(const toml::table &table, ConfigurationData::Keybindings &keybindings) {
    if (const auto key = load_key(table, OPEN_CONFIG_KEY)) {
        keybindings.open_config = *key;
    }
    if (const auto key = load_key(table, RECORD_TOGGLE_KEY)) {
        keybindings.record_toggle = *key;
    }
    if (const auto key = load_key(table, MACRO_1_KEY)) {
        keybindings.macro1 = *key;
    }
    if (const auto key = load_key(table, MACRO_2_KEY)) {
        keybindings.macro2 = *key;
    }
    if (const auto key = load_key(table, MACRO_3_KEY)) {
        keybindings.macro3 = *key;
    }
}

toml::table save_keybindings(const ConfigurationData::Keybindings &keybindings) {
    return toml::table{
        {OPEN_CONFIG_KEY, key_name(keybindings.open_config)},
        {RECORD_TOGGLE_KEY, key_name(keybindings.record_toggle)},
        {MACRO_1_KEY, key_name(keybindings.macro1)},
        {MACRO_2_KEY, key_name(keybindings.macro2)},
        {MACRO_3_KEY, key_name(keybindings.macro3)},
    };
}

void load_replay(const toml::table &table, ConfigurationData::Replay &replay) {
    const auto load_path = [&table](const char *const name, std::string &path)
    {
        if (const auto *const value = table.get_as<std::string>(name)) {
            path = value->get();
        }
    };

    load_path(MACRO_1_PATH_KEY, replay.macro_paths.at(0));
    load_path(MACRO_2_PATH_KEY, replay.macro_paths.at(1));
    load_path(MACRO_3_PATH_KEY, replay.macro_paths.at(2));

    if (const auto *const value = table.get_as<bool>(STRIP_EMPTY_FRAMES_KEY)) {
        replay.strip_empty_frames = value->get();
    }
}

toml::table save_replay(const ConfigurationData::Replay &replay) {
    return toml::table{
        {MACRO_1_PATH_KEY, replay.macro_paths.at(0)},
        {MACRO_2_PATH_KEY, replay.macro_paths.at(1)},
        {MACRO_3_PATH_KEY, replay.macro_paths.at(2)},
        {STRIP_EMPTY_FRAMES_KEY, replay.strip_empty_frames},
    };
}

} // namespace

bool ConfigurationManager::load(const std::filesystem::path &path, ConfigurationData &configuration) {
    try {
        const toml::table table = toml::parse_file(path.string());

        const toml::table *const ui = table.get_as<toml::table>(UI_KEY);
        if (ui != nullptr) {
            load_ui(*ui, configuration.ui);
        }

        const toml::table *const keybindings = table.get_as<toml::table>(KEYBINDINGS_KEY);
        if (keybindings != nullptr) {
            load_keybindings(*keybindings, configuration.keybindings);
        }

        const toml::table *const replay = table.get_as<toml::table>(REPLAY_KEY);
        if (replay != nullptr) {
            load_replay(*replay, configuration.replay);
        }

        return true;
    } catch (const toml::parse_error &) {
        return false;
    }
}

bool ConfigurationManager::load_default(ConfigurationData &configuration) {
    const std::filesystem::path path = default_path();
    if (path.empty()) {
        log_debug("failed to resolve executable directory");
        return false;
    }

    if (!std::filesystem::exists(path)) {
        log_debug("configuration file not found: %s", path.string().c_str());
        return true;
    }

    if (!load(path, configuration)) {
        log_warn("failed to load configuration file: %s", path.string().c_str());
        return false;
    }

    return true;
}

std::filesystem::path ConfigurationManager::default_path() {
    const std::filesystem::path directory = executable_directory();
    if (directory.empty()) {
        return {};
    }

    return directory / DEFAULT_CONFIGURATION_FILE;
}

bool ConfigurationManager::save(const std::filesystem::path &path, const ConfigurationData &configuration) {
    const toml::table table{
        {UI_KEY, save_ui(configuration.ui)},
        {KEYBINDINGS_KEY, save_keybindings(configuration.keybindings)},
        {REPLAY_KEY, save_replay(configuration.replay)},
    };

    std::ofstream stream(path);
    if (!stream) {
        return false;
    }

    stream << table;
    return static_cast<bool>(stream);
}
