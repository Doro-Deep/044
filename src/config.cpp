/**
 * @file config.cpp
 * @brief 配置管理实现
 * @author Distributed Cache System
 * @date 2024
 */

#include "config.h"
#include <sstream>
#include <algorithm>
#include <cctype>

bool ConfigManager::load_from_file(const std::string& filename) {
    config_file_ = filename;
    
    LOG_INFO("Loading config from: " + filename);
    
    std::ifstream file(filename);
    if (!file.is_open()) {
        LOG_WARNING("Config file not found: " + filename);
        return false;
    }
    
    std::string line;
    while (std::getline(file, line)) {
        parse_line(line);
    }
    
    file.close();
    apply_config();
    
    LOG_INFO("Config loaded successfully");
    return true;
}

bool ConfigManager::load_from_args(int argc, char* argv[]) {
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        
        if (arg == "--config" || arg == "-c") {
            if (i + 1 < argc) {
                load_from_file(argv[i + 1]);
                i++;
            }
        } else if (arg.substr(0, 2) == "--") {
            size_t eq_pos = arg.find('=');
            if (eq_pos != std::string::npos) {
                std::string key = arg.substr(2, eq_pos - 2);
                std::string value = arg.substr(eq_pos + 1);
                config_map_[key] = value;
            }
        } else if (arg[0] == '-' && arg.length() > 1) {
            if (i + 1 < argc) {
                config_map_[arg.substr(1)] = argv[i + 1];
                i++;
            }
        }
    }
    
    apply_config();
    return true;
}

bool ConfigManager::load_from_string(const std::string& config_str) {
    std::istringstream iss(config_str);
    std::string line;
    
    while (std::getline(iss, line)) {
        parse_line(line);
    }
    
    apply_config();
    return true;
}

bool ConfigManager::parse_line(const std::string& line) {
    std::string trimmed = trim_comment(line);
    if (trimmed.empty()) return false;
    
    size_t space_pos = trimmed.find_first_of(" \t");
    if (space_pos == std::string::npos) {
        return false;
    }
    
    std::string key = trimmed.substr(0, space_pos);
    std::string value = trimmed.substr(space_pos);
    value = trim_string(value);
    
    if (!value.empty() && value[0] == '"' && value[value.size() - 1] == '"') {
        value = value.substr(1, value.size() - 2);
    }
    
    config_map_[key] = value;
    return true;
}

std::string ConfigManager::trim_comment(const std::string& line) {
    size_t comment_pos = line.find('#');
    if (comment_pos == std::string::npos) {
        return trim_string(line);
    }
    
    std::string before_comment = line.substr(0, comment_pos);
    return trim_string(before_comment);
}

void ConfigManager::apply_config() {
    if (config_map_.count("port")) {
        try {
            server_config_.port = static_cast<uint16_t>(std::stoi(config_map_["port"]));
        } catch (...) {}
    }
    
    if (config_map_.count("bind")) {
        server_config_.bind_address = config_map_["bind"];
    }
    
    if (config_map_.count("maxmemory")) {
        server_config_.maxmemory = parse_size_string(config_map_["maxmemory"]);
    }
    
    if (config_map_.count("maxmemory-policy")) {
        server_config_.maxmemory_policy = config_map_["maxmemory-policy"];
    }
    
    if (config_map_.count("requirepass")) {
        server_config_.requirepass = config_map_["requirepass"];
    }
    
    if (config_map_.count("daemonize")) {
        server_config_.daemonize = config_map_["daemonize"];
    }
    
    if (config_map_.count("logfile")) {
        server_config_.logfile = config_map_["logfile"];
    }
    
    if (config_map_.count("loglevel")) {
        server_config_.loglevel = config_map_["loglevel"];
    }
    
    if (config_map_.count("dbfilename")) {
        server_config_.rdb_filename = config_map_["dbfilename"];
    }
    
    if (config_map_.count("appendonly")) {
        server_config_.appendonly = config_map_["appendonly"];
    }
    
    if (config_map_.count("appendfilename")) {
        server_config_.appendfilename = config_map_["appendfilename"];
    }
    
    if (config_map_.count("appendfsync")) {
        server_config_.appendfsync = config_map_["appendfsync"];
    }
    
    if (config_map_.count("cluster-enabled")) {
        server_config_.cluster_enabled = config_map_["cluster-enabled"];
    }
    
    if (config_map_.count("cluster-config-file")) {
        server_config_.cluster_config_file = config_map_["cluster-config-file"];
    }
    
    if (config_map_.count("slowlog-log-slower-than")) {
        try {
            server_config_.slowlog_log_slower_than = std::stoll(config_map_["slowlog-log-slower-than"]);
        } catch (...) {}
    }
    
    if (config_map_.count("slowlog-max-len")) {
        try {
            server_config_.slowlog_max_len = static_cast<size_t>(std::stoull(config_map_["slowlog-max-len"]));
        } catch (...) {}
    }
}

bool ConfigManager::save_to_file(const std::string& filename) {
    std::string actual_filename = filename.empty() ? config_file_ : filename;
    if (actual_filename.empty()) {
        return false;
    }
    
    LOG_INFO("Saving config to: " + actual_filename);
    
    std::ofstream file(actual_filename);
    if (!file.is_open()) {
        LOG_ERROR("Failed to open config file for writing: " + actual_filename);
        return false;
    }
    
    file << "# Distributed Cache System Configuration\n";
    file << "# Generated: " << CacheEntry::get_current_timestamp_seconds() << "\n\n";
    
    for (const auto& pair : config_map_) {
        file << pair.first << " " << pair.second << "\n";
    }
    
    file.close();
    
    LOG_INFO("Config saved successfully");
    return true;
}

std::string ConfigManager::to_string() const {
    std::stringstream ss;
    for (const auto& pair : config_map_) {
        ss << pair.first << " " << pair.second << "\n";
    }
    return ss.str();
}

std::string ConfigManager::get(const std::string& key, const std::string& default_value) const {
    std::shared_lock<std::shared_mutex> lock(mutex_);
    
    auto it = config_map_.find(key);
    if (it != config_map_.end()) {
        return it->second;
    }
    return default_value;
}

int64_t ConfigManager::get_int(const std::string& key, int64_t default_value) const {
    std::string value = get(key);
    if (value.empty()) return default_value;
    
    try {
        return std::stoll(value);
    } catch (...) {
        return default_value;
    }
}

size_t ConfigManager::get_size(const std::string& key, size_t default_value) const {
    std::string value = get(key);
    if (value.empty()) return default_value;
    
    return parse_size_string(value);
}

bool ConfigManager::get_bool(const std::string& key, bool default_value) const {
    std::string value = get(key);
    if (value.empty()) return default_value;
    
    std::transform(value.begin(), value.end(), value.begin(), ::tolower);
    
    if (value == "yes" || value == "on" || value == "true" || value == "1") {
        return true;
    }
    if (value == "no" || value == "off" || value == "false" || value == "0") {
        return false;
    }
    
    return default_value;
}

ServerConfig ConfigManager::get_server_config() const {
    return server_config_;
}

std::vector<std::string> ConfigManager::get_keys(const std::string& pattern) const {
    std::shared_lock<std::shared_mutex> lock(mutex_);
    
    std::vector<std::string> result;
    
    for (const auto& pair : config_map_) {
        if (pattern == "*" || pattern.empty()) {
            result.push_back(pair.first);
        } else if (pair.first.find(pattern) != std::string::npos) {
            result.push_back(pair.first);
        }
    }
    
    return result;
}

bool ConfigManager::set(const std::string& key, const std::string& value) {
    std::unique_lock<std::shared_mutex> lock(mutex_);
    config_map_[key] = value;
    return true;
}

bool ConfigManager::set_int(const std::string& key, int64_t value) {
    return set(key, std::to_string(value));
}

bool ConfigManager::set_size(const std::string& key, size_t value) {
    return set(key, format_size(value));
}

bool ConfigManager::set_bool(const std::string& key, bool value) {
    return set(key, value ? "yes" : "no");
}

bool ConfigManager::validate(std::vector<std::string>& errors) const {
    errors.clear();
    
    if (server_config_.port == 0) {
        errors.push_back("Invalid port number");
    }
    
    if (server_config_.maxmemory == 0) {
        errors.push_back("maxmemory should be greater than 0");
    }
    
    return errors.empty();
}

bool ConfigManager::has_key(const std::string& key) const {
    std::shared_lock<std::shared_mutex> lock(mutex_);
    return config_map_.find(key) != config_map_.end();
}

size_t ConfigManager::parse_size_string(const std::string& str) {
    if (str.empty()) return 0;
    
    std::string lower = str;
    std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);
    
    size_t multiplier = 1;
    size_t num_end = lower.find_first_not_of("0123456789");
    
    if (num_end != std::string::npos) {
        std::string unit = lower.substr(num_end);
        if (unit == "kb" || unit == "k") {
            multiplier = 1024;
        } else if (unit == "mb" || unit == "m") {
            multiplier = 1024 * 1024;
        } else if (unit == "gb" || unit == "g") {
            multiplier = 1024 * 1024 * 1024;
        }
    }
    
    try {
        size_t num = std::stoull(lower.substr(0, num_end));
        return num * multiplier;
    } catch (...) {
        return 0;
    }
}

std::string ConfigManager::format_size(size_t bytes) {
    const char* units[] = {"", "kb", "mb", "gb"};
    int unit = 0;
    double size = static_cast<double>(bytes);
    
    while (size >= 1024.0 && unit < 3) {
        size /= 1024.0;
        unit++;
    }
    
    std::stringstream ss;
    if (unit == 0) {
        ss << bytes;
    } else {
        ss << std::fixed << std::setprecision(0) << size << units[unit];
    }
    return ss.str();
}

int64_t ConfigManager::parse_time_string(const std::string& str, const std::string& default_unit) {
    if (str.empty()) return 0;
    
    std::string lower = str;
    std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);
    
    int64_t multiplier = 1;
    size_t num_end = lower.find_first_not_of("0123456789");
    
    if (num_end != std::string::npos) {
        std::string unit = lower.substr(num_end);
        if (unit == "s" || unit == "sec" || unit == "seconds") {
            multiplier = 1;
        } else if (unit == "m" || unit == "min" || unit == "minutes") {
            multiplier = 60;
        } else if (unit == "h" || unit == "hour" || unit == "hours") {
            multiplier = 60 * 60;
        } else if (unit == "d" || unit == "day" || unit == "days") {
            multiplier = 60 * 60 * 24;
        }
    } else {
        if (default_unit == "m") multiplier = 60;
        else if (default_unit == "h") multiplier = 60 * 60;
        else if (default_unit == "d") multiplier = 60 * 60 * 24;
    }
    
    try {
        int64_t num = std::stoll(lower.substr(0, num_end));
        return num * multiplier;
    } catch (...) {
        return 0;
    }
}
