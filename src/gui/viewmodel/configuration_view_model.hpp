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

#ifndef CONFIGURATION_VIEW_MODEL_HPP
#define CONFIGURATION_VIEW_MODEL_HPP

#include <array>
#include <chrono>
#include <filesystem>
#include <string>

#include "configuration.hpp"
#include "events.hpp"
#include "macro_player.hpp"

constexpr int DEFAULT_MAX_RECORDING_MB = 10;
constexpr int MIN_MAX_RECORDING_MB = 1;
constexpr std::size_t MACRO_SLOT_COUNT = 3;

struct ConfigurationModel {
    bool open = false;
    bool show_hit_level = true;
    bool toast_active = false;
    std::chrono::steady_clock::time_point toast_expires_at;
    std::string toast_text;
};

class ConfigurationViewModel {
public:
    explicit ConfigurationViewModel(ConfigurationData *configuration) noexcept;

    void on_event(const KeyEvent &event);

    void set_open(bool value);
    [[nodiscard]] bool is_open() const;

    void set_disable_config_button(bool value);

    void set_save_path(std::filesystem::path path);
    bool save();
    void reset_to_defaults();
    bool toast_visible();
    [[nodiscard]] const std::string &toast_message() const;

    [[nodiscard]] ConfigurationData &configuration();
    [[nodiscard]] const ConfigurationData &configuration() const;

    void set_show_hit_level(bool value);
    [[nodiscard]] bool show_hit_level() const;

    [[nodiscard]] std::string &frame_dump_path();
    [[nodiscard]] std::string &input_dump_path();
    [[nodiscard]] const std::string &frame_dump_path() const;
    [[nodiscard]] const std::string &input_dump_path() const;
    [[nodiscard]] int max_recording_mb() const;
    void set_max_recording_mb(int value);

    bool start_recording();
    void stop_recording();
    [[nodiscard]] static bool is_recording();
    [[nodiscard]] static bool is_frame_recording();
    [[nodiscard]] static bool is_input_recording();

    [[nodiscard]] std::string &macro_path(int slot);
    [[nodiscard]] const std::string &macro_path(int slot) const;
    [[nodiscard]] bool macros_enabled() const;
    bool set_macros_enabled(bool value);
    void toggle_macro(int slot);
    void stop_macro();
    [[nodiscard]] bool is_macro_playing() const;
    [[nodiscard]] int active_macro_slot() const;

private:
    void toast(std::string message);
    void play_macro(int slot);

    ConfigurationData *m_configuration;
    std::filesystem::path m_save_path;
    ConfigurationModel m_model{};
    std::string m_frame_dump_path;
    std::string m_input_dump_path;
    int m_max_recording_mb = DEFAULT_MAX_RECORDING_MB;
    std::array<std::string, MACRO_SLOT_COUNT> m_macro_paths;
    MacroPlayer m_macro_player;
    bool m_macros_enabled = false;
    int m_active_macro_slot = -1;
};

#endif
