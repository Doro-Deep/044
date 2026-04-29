/**
 * @file monitor.cpp
 * @brief 状态监控实现
 * @author Distributed Cache System
 * @date 2024
 */

#include "monitor.h"
#include <sstream>
#include <iomanip>

MonitorManager::MonitorManager(Statistics* stats)
    : global_stats_(stats),
      slow_log_max_len_(128),
      slow_log_threshold_us_(10000),
      running_(false),
      sample_interval_ms_(1000),
      max_history_samples_(1000),
      start_time_(CacheEntry::get_current_timestamp_seconds()) {
}

MonitorManager::~MonitorManager() {
    stop();
}

void MonitorManager::sampler_loop() {
    while (running_) {
        std::this_thread::sleep_for(std::chrono::milliseconds(sample_interval_ms_));
        
        if (!running_) break;
        
        MetricsSample sample;
        sample.timestamp = CacheEntry::get_current_timestamp_seconds();
        
        if (global_stats_) {
            sample.ops_per_sec = global_stats_->total_commands;
            sample.used_memory = global_stats_->used_memory;
            sample.connected_clients = global_stats_->current_connections;
            sample.hit_rate = global_stats_->get_hit_rate();
        }
        
        {
            std::unique_lock<std::mutex> lock(history_mutex_);
            metrics_history_.push_back(sample);
            
            while (metrics_history_.size() > max_history_samples_) {
                metrics_history_.pop_front();
            }
        }
        
        check_alerts(sample);
    }
}

void MonitorManager::check_alerts(const MetricsSample& sample) {
    for (const auto& pair : alert_thresholds_) {
        const AlertThreshold& threshold = pair.second;
        if (!threshold.enabled) continue;
        
        double value = 0.0;
        
        if (pair.first == "memory_usage") {
            value = sample.used_memory;
        } else if (pair.first == "hit_rate") {
            value = sample.hit_rate;
        } else if (pair.first == "connected_clients") {
            value = sample.connected_clients;
        }
        
        if (value >= threshold.critical_threshold) {
            LOG_ERROR("CRITICAL ALERT: " + pair.first + " = " + std::to_string(value));
        } else if (value >= threshold.warning_threshold) {
            LOG_WARNING("WARNING ALERT: " + pair.first + " = " + std::to_string(value));
        }
    }
}

void MonitorManager::record_command(const std::string& command, int64_t execution_time_us) {
    std::unique_lock<std::shared_mutex> lock(command_stats_mutex_);
    
    std::string upper_cmd = command;
    std::transform(upper_cmd.begin(), upper_cmd.end(), upper_cmd.begin(), ::toupper);
    
    command_stats_[upper_cmd].record(execution_time_us);
    
    if (execution_time_us > slow_log_threshold_us_ && slow_log_threshold_us_ > 0) {
        std::unique_lock<std::mutex> log_lock(slow_log_mutex_);
        SlowLogEntry entry;
        entry.id = slow_log_.size();
        entry.timestamp = CacheEntry::get_current_timestamp_seconds();
        entry.execution_time_us = execution_time_us;
        entry.command = upper_cmd;
        
        slow_log_.push_back(entry);
        
        while (slow_log_.size() > slow_log_max_len_) {
            slow_log_.pop_front();
        }
    }
}

CommandStats MonitorManager::get_command_stats(const std::string& command) {
    std::shared_lock<std::shared_mutex> lock(command_stats_mutex_);
    
    std::string upper_cmd = command;
    std::transform(upper_cmd.begin(), upper_cmd.end(), upper_cmd.begin(), ::toupper);
    
    auto it = command_stats_.find(upper_cmd);
    if (it != command_stats_.end()) {
        return it->second;
    }
    
    return CommandStats();
}

std::unordered_map<std::string, CommandStats> MonitorManager::get_all_command_stats() {
    std::shared_lock<std::shared_mutex> lock(command_stats_mutex_);
    return command_stats_;
}

void MonitorManager::reset_command_stats() {
    std::unique_lock<std::shared_mutex> lock(command_stats_mutex_);
    command_stats_.clear();
}

void MonitorManager::add_slow_log_entry(const std::string& command,
                                          const std::vector<std::string>& args,
                                          int64_t execution_time_us,
                                          const std::string& client_ip,
                                          const std::string& username) {
    if (slow_log_threshold_us_ <= 0 || execution_time_us < slow_log_threshold_us_) {
        return;
    }
    
    std::unique_lock<std::mutex> lock(slow_log_mutex_);
    
    SlowLogEntry entry;
    entry.id = slow_log_.size();
    entry.timestamp = CacheEntry::get_current_timestamp_seconds();
    entry.execution_time_us = execution_time_us;
    entry.command = command;
    entry.args = args;
    entry.client_ip = client_ip;
    entry.username = username;
    
    slow_log_.push_back(entry);
    
    while (slow_log_.size() > slow_log_max_len_) {
        slow_log_.pop_front();
    }
}

std::vector<SlowLogEntry> MonitorManager::get_slow_log(int64_t count) {
    std::unique_lock<std::mutex> lock(slow_log_mutex_);
    
    std::vector<SlowLogEntry> result;
    
    size_t n = (count < 0 || static_cast<size_t>(count) > slow_log_.size()) 
        ? slow_log_.size() 
        : static_cast<size_t>(count);
    
    auto it = slow_log_.end();
    for (size_t i = 0; i < n; ++i) {
        if (it == slow_log_.begin()) break;
        --it;
        result.push_back(*it);
    }
    
    return result;
}

size_t MonitorManager::get_slow_log_len() {
    std::unique_lock<std::mutex> lock(slow_log_mutex_);
    return slow_log_.size();
}

void MonitorManager::reset_slow_log() {
    std::unique_lock<std::mutex> lock(slow_log_mutex_);
    slow_log_.clear();
}

void MonitorManager::add_monitor_client(const std::string& client_id) {
    std::unique_lock<std::mutex> lock(monitor_clients_mutex_);
    monitor_clients_.push_back(client_id);
}

void MonitorManager::remove_monitor_client(const std::string& client_id) {
    std::unique_lock<std::mutex> lock(monitor_clients_mutex_);
    auto it = std::find(monitor_clients_.begin(), monitor_clients_.end(), client_id);
    if (it != monitor_clients_.end()) {
        monitor_clients_.erase(it);
    }
}

void MonitorManager::broadcast_to_monitors(const std::string& command,
                                             const std::vector<std::string>& args,
                                             const std::string& client_ip,
                                             const std::string& username) {
    std::shared_lock<std::mutex> lock(monitor_clients_mutex_);
}

size_t MonitorManager::get_monitor_client_count() {
    std::shared_lock<std::mutex> lock(monitor_clients_mutex_);
    return monitor_clients_.size();
}

std::string MonitorManager::get_info(const std::string& section) {
    std::stringstream ss;
    
    if (section.empty() || section == "all") {
        ss << get_server_info_str() << "\n";
        ss << get_client_info_str() << "\n";
        ss << get_memory_info_str() << "\n";
        ss << get_persistence_info_str() << "\n";
        ss << get_stats_info_str() << "\n";
        ss << get_cpu_info_str() << "\n";
    } else if (section == "server") {
        ss << get_server_info_str();
    } else if (section == "clients") {
        ss << get_client_info_str();
    } else if (section == "memory") {
        ss << get_memory_info_str();
    } else if (section == "persistence") {
        ss << get_persistence_info_str();
    } else if (section == "stats") {
        ss << get_stats_info_str();
    } else if (section == "cpu") {
        ss << get_cpu_info_str();
    }
    
    return ss.str();
}

std::unordered_map<std::string, std::string> MonitorManager::get_server_info() {
    std::unordered_map<std::string, std::string> info;
    
    info["redis_version"] = "1.0.0";
    info["redis_git_sha1"] = "00000000";
    info["redis_git_dirty"] = "0";
    info["redis_build_id"] = "0000000000000000";
    info["redis_mode"] = "standalone";
    info["os"] = "Windows";
    info["arch_bits"] = "64";
    info["multiplexing_api"] = "winsock";
    info["gcc_version"] = "0.0.0";
    info["process_id"] = std::to_string(GetCurrentProcessId());
    info["run_id"] = generate_unique_id();
    info["tcp_port"] = std::to_string(DEFAULT_PORT);
    info["uptime_in_seconds"] = std::to_string(get_uptime());
    info["uptime_in_days"] = std::to_string(get_uptime() / 86400);
    info["hz"] = "10";
    info["lru_clock"] = std::to_string(get_uptime() % (1 << 24));
    info["config_file"] = "";
    
    return info;
}

std::unordered_map<std::string, std::string> MonitorManager::get_client_info() {
    std::unordered_map<std::string, std::string> info;
    
    if (global_stats_) {
        info["connected_clients"] = std::to_string(global_stats_->current_connections);
        info["client_longest_output_list"] = "0";
        info["client_biggest_input_buf"] = "0";
        info["blocked_clients"] = "0";
    }
    
    return info;
}

std::unordered_map<std::string, std::string> MonitorManager::get_memory_info() {
    std::unordered_map<std::string, std::string> info;
    
    if (global_stats_) {
        info["used_memory"] = std::to_string(global_stats_->used_memory);
        info["used_memory_human"] = format_memory_size(global_stats_->used_memory);
        info["used_memory_rss"] = std::to_string(global_stats_->used_memory);
        info["used_memory_peak"] = std::to_string(global_stats_->peak_memory);
        info["used_memory_peak_human"] = format_memory_size(global_stats_->peak_memory);
    }
    info["total_system_memory"] = "0";
    info["total_system_memory_human"] = "0B";
    info["used_memory_lua"] = "0";
    info["used_memory_lua_human"] = "0B";
    info["maxmemory"] = std::to_string(DEFAULT_MAX_MEMORY);
    info["maxmemory_human"] = format_memory_size(DEFAULT_MAX_MEMORY);
    info["maxmemory_policy"] = "allkeys-lru";
    info["mem_fragmentation_ratio"] = "1.00";
    info["mem_allocator"] = "jemalloc";
    
    return info;
}

std::unordered_map<std::string, std::string> MonitorManager::get_persistence_info() {
    std::unordered_map<std::string, std::string> info;
    
    info["loading"] = "0";
    info["rdb_changes_since_last_save"] = "0";
    info["rdb_bgsave_in_progress"] = "0";
    info["rdb_last_save_time"] = std::to_string(CacheEntry::get_current_timestamp_seconds());
    info["rdb_last_bgsave_status"] = "ok";
    info["rdb_last_bgsave_time_sec"] = "0";
    info["rdb_current_bgsave_time_sec"] = "-1";
    info["aof_enabled"] = "0";
    info["aof_rewrite_in_progress"] = "0";
    info["aof_rewrite_scheduled"] = "0";
    info["aof_last_rewrite_time_sec"] = "0";
    info["aof_current_rewrite_time_sec"] = "-1";
    info["aof_last_bgrewrite_status"] = "ok";
    info["aof_last_write_status"] = "ok";
    
    return info;
}

std::unordered_map<std::string, std::string> MonitorManager::get_stats_info() {
    std::unordered_map<std::string, std::string> info;
    
    if (global_stats_) {
        info["total_connections_received"] = std::to_string(global_stats_->total_connections);
        info["total_commands_processed"] = std::to_string(global_stats_->total_commands);
        info["instantaneous_ops_per_sec"] = "0";
        info["total_net_input_bytes"] = "0";
        info["total_net_output_bytes"] = "0";
        info["instantaneous_input_kbps"] = "0.00";
        info["instantaneous_output_kbps"] = "0.00";
        info["rejected_connections"] = "0";
        info["sync_full"] = "0";
        info["sync_partial_ok"] = "0";
        info["sync_partial_err"] = "0";
        info["expired_keys"] = std::to_string(global_stats_->expired_keys);
        info["evicted_keys"] = std::to_string(global_stats_->evicted_keys);
        info["keyspace_hits"] = std::to_string(global_stats_->keyspace_hits);
        info["keyspace_misses"] = std::to_string(global_stats_->keyspace_misses);
        info["pubsub_channels"] = "0";
        info["pubsub_patterns"] = "0";
        info["latest_fork_usec"] = "0";
        info["migrate_cached_sockets"] = "0";
        info["slave_expires_tracked_keys"] = "0";
        info["active_defrag_hits"] = "0";
        info["active_defrag_misses"] = "0";
        info["active_defrag_key_hits"] = "0";
        info["active_defrag_key_misses"] = "0";
    }
    
    return info;
}

std::unordered_map<std::string, std::string> MonitorManager::get_cpu_info() {
    std::unordered_map<std::string, std::string> info;
    
    info["used_cpu_sys"] = "0.00";
    info["used_cpu_user"] = "0.00";
    info["used_cpu_sys_children"] = "0.00";
    info["used_cpu_user_children"] = "0.00";
    
    return info;
}

std::vector<MonitorManager::MetricsSample> MonitorManager::get_metrics_history(size_t samples) {
    std::unique_lock<std::mutex> lock(history_mutex_);
    
    std::vector<MetricsSample> result;
    
    size_t n = std::min(samples, metrics_history_.size());
    auto it = metrics_history_.end();
    for (size_t i = 0; i < n; ++i) {
        if (it == metrics_history_.begin()) break;
        --it;
        result.push_back(*it);
    }
    
    return result;
}

void MonitorManager::set_alert_threshold(const std::string& metric,
                                          double warning_threshold,
                                          double critical_threshold) {
    AlertThreshold threshold(metric, warning_threshold, critical_threshold);
    alert_thresholds_[metric] = threshold;
}

AlertThreshold MonitorManager::get_alert_threshold(const std::string& metric) {
    auto it = alert_thresholds_.find(metric);
    if (it != alert_thresholds_.end()) {
        return it->second;
    }
    return AlertThreshold();
}

std::unordered_map<std::string, std::string> MonitorManager::check_health() {
    std::unordered_map<std::string, std::string> health;
    
    health["status"] = "healthy";
    health["uptime_seconds"] = std::to_string(get_uptime());
    
    if (global_stats_) {
        double hit_rate = global_stats_->get_hit_rate();
        health["hit_rate"] = std::to_string(hit_rate);
        
        if (hit_rate < 0.5) {
            health["status"] = "warning";
            health["warning"] = "Low cache hit rate";
        }
    }
    
    health["timestamp"] = std::to_string(CacheEntry::get_current_timestamp_seconds());
    
    return health;
}

void MonitorManager::start() {
    if (running_) return;
    
    running_ = true;
    sampler_thread_ = std::make_unique<std::thread>(&MonitorManager::sampler_loop, this);
    
    LOG_INFO("Monitor manager started");
}

void MonitorManager::stop() {
    if (!running_) return;
    
    running_ = false;
    
    if (sampler_thread_ && sampler_thread_->joinable()) {
        sampler_thread_->join();
    }
    
    LOG_INFO("Monitor manager stopped");
}

std::string MonitorManager::format_uptime() const {
    int64_t uptime = get_uptime();
    int64_t days = uptime / 86400;
    int64_t hours = (uptime % 86400) / 3600;
    int64_t minutes = ((uptime % 86400) % 3600) / 60;
    int64_t seconds = uptime % 60;
    
    std::stringstream ss;
    if (days > 0) ss << days << " days, ";
    if (hours > 0) ss << hours << " hours, ";
    if (minutes > 0) ss << minutes << " minutes, ";
    ss << seconds << " seconds";
    
    return ss.str();
}

std::string MonitorManager::format_memory_size(size_t bytes) {
    const char* units[] = {"B", "KB", "MB", "GB", "TB"};
    int unit = 0;
    double size = static_cast<double>(bytes);
    
    while (size >= 1024.0 && unit < 4) {
        size /= 1024.0;
        unit++;
    }
    
    std::stringstream ss;
    ss << std::fixed << std::setprecision(2) << size << units[unit];
    return ss.str();
}

std::string MonitorManager::get_server_info_str() {
    std::stringstream ss;
    ss << "# Server\n";
    auto info = get_server_info();
    for (const auto& pair : info) {
        ss << pair.first << ":" << pair.second << "\n";
    }
    return ss.str();
}

std::string MonitorManager::get_client_info_str() {
    std::stringstream ss;
    ss << "# Clients\n";
    auto info = get_client_info();
    for (const auto& pair : info) {
        ss << pair.first << ":" << pair.second << "\n";
    }
    return ss.str();
}

std::string MonitorManager::get_memory_info_str() {
    std::stringstream ss;
    ss << "# Memory\n";
    auto info = get_memory_info();
    for (const auto& pair : info) {
        ss << pair.first << ":" << pair.second << "\n";
    }
    return ss.str();
}

std::string MonitorManager::get_persistence_info_str() {
    std::stringstream ss;
    ss << "# Persistence\n";
    auto info = get_persistence_info();
    for (const auto& pair : info) {
        ss << pair.first << ":" << pair.second << "\n";
    }
    return ss.str();
}

std::string MonitorManager::get_stats_info_str() {
    std::stringstream ss;
    ss << "# Stats\n";
    auto info = get_stats_info();
    for (const auto& pair : info) {
        ss << pair.first << ":" << pair.second << "\n";
    }
    return ss.str();
}

std::string MonitorManager::get_cpu_info_str() {
    std::stringstream ss;
    ss << "# CPU\n";
    auto info = get_cpu_info();
    for (const auto& pair : info) {
        ss << pair.first << ":" << pair.second << "\n";
    }
    return ss.str();
}
