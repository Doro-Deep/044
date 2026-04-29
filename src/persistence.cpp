/**
 * @file persistence.cpp
 * @brief 数据持久化实现
 * @author Distributed Cache System
 * @date 2024
 */

#include "persistence.h"
#include <sstream>
#include <iomanip>

PersistenceManager::PersistenceManager(ThreadSafeCache* cache, PersistenceMode mode)
    : cache_(cache),
      mode_(mode),
      changes_since_save_(0),
      last_save_time_(0),
      aof_file_size_(0),
      aof_base_size_(0),
      running_(false),
      rdb_saves_(0),
      aof_writes_(0),
      aof_rewrites_(0) {
    
    if (cache_) {
        cache_->add_observer(this);
    }
}

PersistenceManager::~PersistenceManager() {
    if (cache_) {
        cache_->remove_observer(this);
    }
    stop();
    if (aof_file_.is_open()) {
        aof_file_.close();
    }
}

void PersistenceManager::on_cache_event(const CacheEvent& event) {
    if (mode_ == PersistenceMode::NONE) return;
    
    if (event.type == CacheEventType::SET || 
        event.type == CacheEventType::DEL ||
        event.type == CacheEventType::FLUSH) {
        changes_since_save_++;
    }
    
    if ((mode_ == PersistenceMode::AOF || mode_ == PersistenceMode::BOTH) &&
        (event.type == CacheEventType::SET || event.type == CacheEventType::DEL)) {
        
        std::string command;
        if (event.type == CacheEventType::SET) {
            command = format_aof_command("SET", {event.key, event.new_value});
        } else if (event.type == CacheEventType::DEL) {
            command = format_aof_command("DEL", {event.key});
        }
        
        append_aof_command(command);
    }
}

void PersistenceManager::set_rdb_config(const RDBSaveConfig& config) {
    rdb_config_ = config;
}

bool PersistenceManager::save_rdb_internal(const std::string& filename) {
    std::string actual_filename = filename.empty() ? rdb_config_.filename : filename;
    
    LOG_INFO("Saving RDB to: " + actual_filename);
    
    std::ofstream file(actual_filename, std::ios::binary);
    if (!file.is_open()) {
        LOG_ERROR("Failed to open RDB file for writing: " + actual_filename);
        return false;
    }
    
    std::string header = "DCACHE_RDB_v1.0\n";
    file.write(header.c_str(), header.size());
    
    auto keys = cache_->keys();
    for (const auto& key : keys) {
        std::string value;
        if (cache_->get(key, value) == StatusCode::SUCCESS) {
            CacheEntry entry(key, value);
            std::string serialized = serialize_entry_rdb(entry);
            
            uint32_t len = static_cast<uint32_t>(serialized.size());
            file.write(reinterpret_cast<const char*>(&len), sizeof(len));
            file.write(serialized.data(), serialized.size());
        }
    }
    
    file.close();
    
    last_save_time_ = CacheEntry::get_current_timestamp_seconds();
    changes_since_save_ = 0;
    rdb_saves_++;
    
    LOG_INFO("RDB saved successfully: " + actual_filename);
    return true;
}

size_t PersistenceManager::load_rdb_internal(const std::string& filename) {
    std::string actual_filename = filename.empty() ? rdb_config_.filename : filename;
    
    LOG_INFO("Loading RDB from: " + actual_filename);
    
    std::ifstream file(actual_filename, std::ios::binary);
    if (!file.is_open()) {
        LOG_WARNING("RDB file not found: " + actual_filename);
        return 0;
    }
    
    char header[20] = {0};
    file.read(header, 15);
    if (std::string(header).find("DCACHE_RDB") == std::string::npos) {
        LOG_ERROR("Invalid RDB file format");
        file.close();
        return 0;
    }
    
    size_t loaded = 0;
    while (file) {
        uint32_t len;
        file.read(reinterpret_cast<char*>(&len), sizeof(len));
        if (!file || len == 0) break;
        
        std::string data(len, '\0');
        file.read(&data[0], len);
        if (!file) break;
        
        CacheEntry entry;
        if (deserialize_entry_rdb(data, entry)) {
            if (cache_->set(entry.key, entry.value, entry.ttl) == StatusCode::SUCCESS) {
                loaded++;
            }
        }
    }
    
    file.close();
    LOG_INFO("RDB loaded successfully. Entries: " + std::to_string(loaded));
    return loaded;
}

std::string PersistenceManager::serialize_entry_rdb(const CacheEntry& entry) {
    std::stringstream ss;
    
    ss << entry.key.length() << ":" << entry.key << ",";
    ss << entry.value.length() << ":" << entry.value << ",";
    ss << entry.ttl << ",";
    ss << entry.created_at << ",";
    ss << entry.last_accessed << ",";
    ss << entry.access_count << ",";
    ss << entry.size;
    
    return ss.str();
}

bool PersistenceManager::deserialize_entry_rdb(const std::string& data, CacheEntry& entry) {
    std::vector<std::string> parts = split_string(data, ',');
    if (parts.size() < 7) return false;
    
    try {
        // 解析 key
        size_t colon = parts[0].find(':');
        if (colon == std::string::npos) return false;
        entry.key = parts[0].substr(colon + 1);
        
        // 解析 value
        colon = parts[1].find(':');
        if (colon == std::string::npos) return false;
        entry.value = parts[1].substr(colon + 1);
        
        entry.ttl = std::stoll(parts[2]);
        entry.created_at = std::stoll(parts[3]);
        entry.last_accessed = std::stoll(parts[4]);
        entry.access_count = std::stoull(parts[5]);
        entry.size = std::stoull(parts[6]);
        
        return true;
    } catch (...) {
        return false;
    }
}

std::string PersistenceManager::format_aof_command(const std::string& cmd, 
                                                     const std::vector<std::string>& args) {
    std::stringstream ss;
    ss << "*" << (args.size() + 1) << "\r\n";
    ss << "$" << cmd.length() << "\r\n" << cmd << "\r\n";
    
    for (const auto& arg : args) {
        ss << "$" << arg.length() << "\r\n" << arg << "\r\n";
    }
    
    return ss.str();
}

void PersistenceManager::append_aof_command(const std::string& command) {
    if (mode_ != PersistenceMode::AOF && mode_ != PersistenceMode::BOTH) return;
    
    if (!aof_file_.is_open()) {
        aof_file_.open(aof_config_.filename, std::ios::app | std::ios::binary);
        if (!aof_file_.is_open()) {
            LOG_ERROR("Failed to open AOF file: " + aof_config_.filename);
            return;
        }
    }
    
    aof_file_ << command;
    aof_file_size_ += command.size();
    aof_writes_++;
    
    if (aof_config_.sync_policy == AOFSyncConfig::SyncPolicy::ALWAYS) {
        aof_file_.flush();
    }
}

void PersistenceManager::set_aof_config(const AOFSyncConfig& config) {
    aof_config_ = config;
}

size_t PersistenceManager::load_aof(const std::string& filename) {
    std::string actual_filename = filename.empty() ? aof_config_.filename : filename;
    
    LOG_INFO("Loading AOF from: " + actual_filename);
    
    std::ifstream file(actual_filename);
    if (!file.is_open()) {
        LOG_WARNING("AOF file not found: " + actual_filename);
        return 0;
    }
    
    std::string line;
    size_t commands_executed = 0;
    
    while (std::getline(file, line)) {
        if (line.empty() || line[0] != '*') continue;
        
        try {
            size_t argc = std::stoull(line.substr(1));
            std::vector<std::string> args;
            
            for (size_t i = 0; i < argc; ++i) {
                if (!std::getline(file, line)) break;
                if (line.empty() || line[0] != '$') break;
                
                size_t len = std::stoull(line.substr(1));
                if (!std::getline(file, line)) break;
                
                args.push_back(line.substr(0, len));
            }
            
            if (!args.empty()) {
                std::string cmd = args[0];
                std::transform(cmd.begin(), cmd.end(), cmd.begin(), ::toupper);
                
                if (cmd == "SET" && args.size() >= 3) {
                    int64_t ttl = DEFAULT_TTL;
                    if (args.size() >= 5 && args[3] == "EX") {
                        ttl = std::stoll(args[4]);
                    }
                    cache_->set(args[1], args[2], ttl);
                    commands_executed++;
                } else if (cmd == "DEL" && args.size() >= 2) {
                    cache_->del(args[1]);
                    commands_executed++;
                }
            }
        } catch (...) {
            continue;
        }
    }
    
    file.close();
    LOG_INFO("AOF loaded successfully. Commands executed: " + std::to_string(commands_executed));
    return commands_executed;
}

bool PersistenceManager::rewrite_aof_internal() {
    std::string temp_file = aof_config_.filename + ".tmp";
    
    LOG_INFO("Starting AOF rewrite to: " + temp_file);
    
    std::ofstream file(temp_file, std::ios::binary);
    if (!file.is_open()) {
        LOG_ERROR("Failed to open temp AOF file for rewrite");
        return false;
    }
    
    auto keys = cache_->keys();
    for (const auto& key : keys) {
        std::string value;
        if (cache_->get(key, value) == StatusCode::SUCCESS) {
            int64_t ttl = cache_->ttl(key);
            if (ttl > 0) {
                file << format_aof_command("SET", {key, value, "EX", std::to_string(ttl)});
            } else {
                file << format_aof_command("SET", {key, value});
            }
        }
    }
    
    file.close();
    
    std::string old_file = aof_config_.filename + ".old";
    std::rename(aof_config_.filename.c_str(), old_file.c_str());
    std::rename(temp_file.c_str(), aof_config_.filename.c_str());
    std::remove(old_file.c_str());
    
    aof_file_size_ = 0;
    aof_base_size_ = 0;
    aof_rewrites_++;
    
    LOG_INFO("AOF rewrite completed");
    return true;
}

void PersistenceManager::aof_sync_loop() {
    while (running_) {
        std::this_thread::sleep_for(std::chrono::seconds(1));
        
        if (aof_file_.is_open() && aof_config_.sync_policy == AOFSyncConfig::SyncPolicy::EVERYSEC) {
            aof_file_.flush();
        }
        
        check_auto_save_conditions();
        check_auto_rewrite_conditions();
    }
}

void PersistenceManager::check_auto_save_conditions() {
    if (mode_ != PersistenceMode::RDB && mode_ != PersistenceMode::BOTH) return;
    
    int64_t now = CacheEntry::get_current_timestamp_seconds();
    if (now - last_save_time_ >= rdb_config_.interval_seconds &&
        changes_since_save_ >= rdb_config_.min_changes) {
        
        LOG_INFO("Auto-save triggered: " + std::to_string(changes_since_save_) + " changes");
        save_rdb_async();
    }
}

void PersistenceManager::check_auto_rewrite_conditions() {
    if (!aof_config_.auto_rewrite) return;
    
    if (aof_file_size_ > aof_config_.rewrite_min_size &&
        aof_base_size_ > 0 &&
        (aof_file_size_ - aof_base_size_) >= 
        static_cast<size_t>(aof_base_size_ * aof_config_.rewrite_percentage / 100)) {
        
        LOG_INFO("Auto-AOF-rewrite triggered");
        rewrite_aof(true);
    }
}

bool PersistenceManager::save_rdb_sync(const std::string& filename) {
    return save_rdb_internal(filename);
}

void PersistenceManager::save_rdb_async(const std::string& filename) {
    if (rdb_thread_ && rdb_thread_->joinable()) {
        rdb_thread_->join();
    }
    
    rdb_thread_ = std::make_unique<std::thread>([this, filename]() {
        save_rdb_internal(filename);
    });
}

size_t PersistenceManager::load_rdb(const std::string& filename) {
    return load_rdb_internal(filename);
}

bool PersistenceManager::is_rdb_saving() const {
    if (rdb_thread_ && rdb_thread_->joinable()) {
        return true;
    }
    return false;
}

bool PersistenceManager::rewrite_aof(bool async) {
    if (async) {
        if (aof_thread_ && aof_thread_->joinable()) {
            aof_thread_->join();
        }
        aof_thread_ = std::make_unique<std::thread>([this]() {
            rewrite_aof_internal();
        });
        return true;
    } else {
        return rewrite_aof_internal();
    }
}

void PersistenceManager::sync_aof() {
    if (aof_file_.is_open()) {
        aof_file_.flush();
    }
}

void PersistenceManager::set_mode(PersistenceMode mode) {
    mode_ = mode;
}

void PersistenceManager::start() {
    if (running_) return;
    
    running_ = true;
    
    if (mode_ == PersistenceMode::AOF || mode_ == PersistenceMode::BOTH) {
        aof_file_.open(aof_config_.filename, std::ios::app | std::ios::binary);
    }
}

void PersistenceManager::stop() {
    if (!running_) return;
    
    running_ = false;
    
    if (rdb_thread_ && rdb_thread_->joinable()) {
        rdb_thread_->join();
    }
    
    if (aof_thread_ && aof_thread_->joinable()) {
        aof_thread_->join();
    }
    
    if (aof_file_.is_open()) {
        aof_file_.flush();
        aof_file_.close();
    }
}

void PersistenceManager::shutdown_save() {
    if (mode_ == PersistenceMode::RDB || mode_ == PersistenceMode::BOTH) {
        save_rdb_sync();
    }
    
    if (mode_ == PersistenceMode::AOF || mode_ == PersistenceMode::BOTH) {
        sync_aof();
    }
}

std::string PersistenceManager::get_stats() const {
    std::stringstream ss;
    ss << "Persistence Stats:" << std::endl;
    ss << "  Mode: ";
    switch (mode_) {
        case PersistenceMode::RDB: ss << "RDB"; break;
        case PersistenceMode::AOF: ss << "AOF"; break;
        case PersistenceMode::BOTH: ss << "BOTH"; break;
        case PersistenceMode::NONE: ss << "NONE"; break;
    }
    ss << std::endl;
    ss << "  RDB Saves: " << rdb_saves_ << std::endl;
    ss << "  AOF Writes: " << aof_writes_ << std::endl;
    ss << "  AOF Rewrites: " << aof_rewrites_ << std::endl;
    ss << "  Changes Since Last Save: " << changes_since_save_ << std::endl;
    ss << "  Last Save Time: " << last_save_time_ << std::endl;
    return ss.str();
}

void PersistenceManager::add_save_condition(int64_t seconds, size_t changes) {
    rdb_config_.interval_seconds = seconds;
    rdb_config_.min_changes = changes;
}

// ==================== CacheWarmer 实现 ====================

CacheWarmer::CacheWarmer(ThreadSafeCache* cache, PersistenceManager* persistence)
    : cache_(cache), persistence_(persistence) {
}

size_t CacheWarmer::warm_from_rdb(const std::string& filename) {
    if (!cache_) return 0;
    
    LOG_INFO("Warming cache from RDB: " + filename);
    
    if (!persistence_) {
        LOG_ERROR("PersistenceManager is null, cannot load RDB");
        return 0;
    }
    
    size_t loaded = persistence_->load_rdb(filename);
    LOG_INFO("Cache warm completed. Loaded " + std::to_string(loaded) + " entries");
    
    return loaded;
}

size_t CacheWarmer::warm_from_aof(const std::string& filename) {
    if (!cache_) return 0;
    
    LOG_INFO("Warming cache from AOF: " + filename);
    
    if (!persistence_) {
        LOG_ERROR("PersistenceManager is null, cannot load AOF");
        return 0;
    }
    
    size_t loaded = persistence_->load_aof(filename);
    LOG_INFO("Cache warm completed. Loaded " + std::to_string(loaded) + " entries");
    
    return loaded;
}

size_t CacheWarmer::warm_from_map(const std::unordered_map<std::string, std::string>& data,
                                    int64_t ttl) {
    if (!cache_) return 0;
    
    LOG_INFO("Warming cache from map. Entries: " + std::to_string(data.size()));
    
    size_t count = 0;
    for (const auto& pair : data) {
        if (cache_->set(pair.first, pair.second, ttl) == StatusCode::SUCCESS) {
            count++;
        }
    }
    
    LOG_INFO("Cache warm completed. Loaded " + std::to_string(count) + " entries");
    return count;
}

size_t CacheWarmer::warm_from_csv(const std::string& filename, int64_t default_ttl) {
    if (!cache_) return 0;
    
    LOG_INFO("Warming cache from CSV: " + filename);
    
    std::ifstream file(filename);
    if (!file.is_open()) {
        LOG_ERROR("Failed to open CSV file: " + filename);
        return 0;
    }
    
    size_t count = 0;
    std::string line;
    
    while (std::getline(file, line)) {
        if (line.empty() || line[0] == '#') continue;
        
        std::vector<std::string> parts = split_string(line, ',');
        if (parts.size() < 2) continue;
        
        std::string key = trim_string(parts[0]);
        std::string value = trim_string(parts[1]);
        int64_t ttl = default_ttl;
        
        if (parts.size() >= 3) {
            try {
                ttl = std::stoll(trim_string(parts[2]));
            } catch (...) {
                ttl = default_ttl;
            }
        }
        
        if (!key.empty() && cache_->set(key, value, ttl) == StatusCode::SUCCESS) {
            count++;
        }
    }
    
    file.close();
    LOG_INFO("Cache warm completed. Loaded " + std::to_string(count) + " entries");
    return count;
}

size_t CacheWarmer::generate_test_data(size_t count, size_t value_size, int64_t ttl) {
    if (!cache_) return 0;
    
    LOG_INFO("Generating test data. Count: " + std::to_string(count) + 
             ", Value size: " + std::to_string(value_size));
    
    std::string value(value_size, 'x');
    size_t loaded = 0;
    
    for (size_t i = 0; i < count; ++i) {
        std::string key = "test_key_" + std::to_string(i);
        if (cache_->set(key, value + std::to_string(i), ttl) == StatusCode::SUCCESS) {
            loaded++;
        }
    }
    
    LOG_INFO("Test data generation completed. Loaded " + std::to_string(loaded) + " entries");
    return loaded;
}
