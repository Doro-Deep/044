/**
 * @file monitor.h
 * @brief 状态监控模块
 * @author Distributed Cache System
 * @date 2024
 * 
 * 本文件实现了状态监控功能：
 * - 性能指标收集
 * - 健康检查
 * - 慢查询日志
 * - 命令监控
 * - 告警系统
 */

#ifndef DISTRIBUTED_CACHE_MONITOR_H
#define DISTRIBUTED_CACHE_MONITOR_H

#include "common.h"

/**
 * @brief 慢查询条目
 */
struct SlowLogEntry {
    int64_t id;                        ///< 条目ID
    int64_t timestamp;                 ///< 时间戳
    int64_t execution_time_us;         ///< 执行时间（微秒）
    std::string command;               ///< 命令
    std::vector<std::string> args;     ///< 参数
    std::string client_ip;             ///< 客户端IP
    std::string username;              ///< 用户名
    
    SlowLogEntry() 
        : id(0), timestamp(0), execution_time_us(0) {}
};

/**
 * @brief 命令统计
 */
struct CommandStats {
    std::string command;               ///< 命令名
    size_t calls;                      ///< 调用次数
    int64_t total_time_us;             ///< 总时间（微秒）
    int64_t max_time_us;               ///< 最大时间（微秒）
    int64_t min_time_us;               ///< 最小时间（微秒）
    
    CommandStats() 
        : calls(0), total_time_us(0), max_time_us(0), min_time_us(INT64_MAX) {}
    
    /**
     * @brief 记录一次执行
     * @param time_us 执行时间（微秒）
     */
    void record(int64_t time_us) {
        calls++;
        total_time_us += time_us;
        if (time_us > max_time_us) max_time_us = time_us;
        if (time_us < min_time_us) min_time_us = time_us;
    }
    
    /**
     * @brief 获取平均执行时间
     */
    double get_avg_time() const {
        return calls == 0 ? 0.0 : static_cast<double>(total_time_us) / calls;
    }
};

/**
 * @brief 内存统计
 */
struct MemoryStats {
    size_t used_memory;                ///< 已使用内存
    size_t used_memory_rss;            ///< RSS内存
    size_t used_memory_peak;           ///< 内存峰值
    size_t used_memory_peak_rss;       ///< RSS峰值
    size_t total_system_memory;        ///< 系统总内存
    
    double fragmentation_ratio;        ///< 内存碎片率
    
    MemoryStats() 
        : used_memory(0), used_memory_rss(0),
          used_memory_peak(0), used_memory_peak_rss(0),
          total_system_memory(0), fragmentation_ratio(1.0) {}
};

/**
 * @brief 键空间统计
 */
struct KeyspaceStats {
    size_t keys;                       ///< 键数量
    size_t expires;                    ///< 带过期时间的键数量
    size_t avg_ttl;                    ///< 平均TTL
    
    KeyspaceStats() : keys(0), expires(0), avg_ttl(0) {}
};

/**
 * @brief 客户端统计
 */
struct ClientStats {
    size_t connected_clients;          ///< 已连接客户端
    size_t max_clients;                ///< 最大客户端数
    size_t blocked_clients;            ///< 被阻塞的客户端
    
    size_t total_connections_received; ///< 总接收连接数
    size_t total_commands_processed;   ///< 总处理命令数
    
    int64_t instantaneous_ops_per_sec; ///< 每秒操作数
    
    ClientStats() 
        : connected_clients(0), max_clients(0), blocked_clients(0),
          total_connections_received(0), total_commands_processed(0),
          instantaneous_ops_per_sec(0) {}
};

/**
 * @brief 持久化统计
 */
struct PersistenceStats {
    bool rdb_bgsave_in_progress;       ///< RDB后台保存是否进行中
    int64_t rdb_last_save_time;        ///< 上次RDB保存时间
    size_t rdb_changes_since_last_save;///< 上次保存后的变更数
    
    bool aof_enabled;                   ///< AOF是否启用
    bool aof_rewrite_in_progress;      ///< AOF重写是否进行中
    size_t aof_current_size;           ///< 当前AOF文件大小
    size_t aof_base_size;              ///< AOF基准大小
    
    PersistenceStats() 
        : rdb_bgsave_in_progress(false), rdb_last_save_time(0),
          rdb_changes_since_last_save(0), aof_enabled(false),
          aof_rewrite_in_progress(false), aof_current_size(0), aof_base_size(0) {}
};

/**
 * @brief 集群统计
 */
struct ClusterStats {
    bool cluster_enabled;               ///< 集群是否启用
    size_t cluster_known_nodes;         ///< 已知节点数
    size_t cluster_size;                ///< 集群大小（主节点数）
    std::string cluster_state;          ///< 集群状态
    
    ClusterStats() 
        : cluster_enabled(false), cluster_known_nodes(0),
          cluster_size(0), cluster_state("ok") {}
};

/**
 * @brief CPU统计
 */
struct CPUStats {
    double used_cpu_sys;                ///< 系统CPU使用率
    double used_cpu_user;               ///< 用户CPU使用率
    double used_cpu_sys_children;       ///< 子进程系统CPU
    double used_cpu_user_children;      ///< 子进程用户CPU
    
    CPUStats() 
        : used_cpu_sys(0.0), used_cpu_user(0.0),
          used_cpu_sys_children(0.0), used_cpu_user_children(0.0) {}
};

/**
 * @brief 监控管理器
 * 
 * 管理所有监控数据的收集和报告
 */
class MonitorManager {
private:
    Statistics* global_stats_;           ///< 全局统计指针
    
    // 命令统计
    std::unordered_map<std::string, CommandStats> command_stats_;
    mutable std::shared_mutex command_stats_mutex_;
    
    // 慢查询日志
    std::list<SlowLogEntry> slow_log_;
    size_t slow_log_max_len_;            ///< 慢查询日志最大长度
    int64_t slow_log_threshold_us_;      ///< 慢查询阈值（微秒）
    mutable std::mutex slow_log_mutex_;
    
    // 监控客户端
    std::vector<std::string> monitor_clients_;  ///< 监控模式的客户端ID
    mutable std::mutex monitor_clients_mutex_;
    
    // 性能指标采样
    struct MetricsSample {
        int64_t timestamp;
        size_t ops_per_sec;
        size_t used_memory;
        size_t connected_clients;
        double hit_rate;
    };
    std::deque<MetricsSample> metrics_history_;
    size_t max_history_samples_;
    mutable std::mutex history_mutex_;
    
    // 告警阈值
    struct AlertThreshold {
        std::string metric;
        double warning_threshold;
        double critical_threshold;
        bool enabled;
        
        AlertThreshold() : warning_threshold(0), critical_threshold(0), enabled(false) {}
        AlertThreshold(const std::string& m, double w, double c)
            : metric(m), warning_threshold(w), critical_threshold(c), enabled(true) {}
    };
    std::unordered_map<std::string, AlertThreshold> alert_thresholds_;
    
    // 后台采样线程
    std::unique_ptr<std::thread> sampler_thread_;
    std::atomic<bool> running_;
    int64_t sample_interval_ms_;
    
    int64_t start_time_;                  ///< 启动时间
    
    // 私有方法
    void sampler_loop();
    void check_alerts(const MetricsSample& sample);
    
public:
    /**
     * @brief 构造函数
     * @param stats 全局统计指针
     */
    explicit MonitorManager(Statistics* stats = nullptr);
    
    /**
     * @brief 析构函数
     */
    ~MonitorManager();
    
    // ==================== 命令统计 ====================
    
    /**
     * @brief 记录命令执行
     * @param command 命令名
     * @param execution_time_us 执行时间（微秒）
     */
    void record_command(const std::string& command, int64_t execution_time_us);
    
    /**
     * @brief 获取命令统计
     * @param command 命令名
     * @return 命令统计
     */
    CommandStats get_command_stats(const std::string& command);
    
    /**
     * @brief 获取所有命令统计
     * @return 命令统计映射
     */
    std::unordered_map<std::string, CommandStats> get_all_command_stats();
    
    /**
     * @brief 重置命令统计
     */
    void reset_command_stats();
    
    // ==================== 慢查询日志 ====================
    
    /**
     * @brief 设置慢查询阈值
     * @param us 微秒
     */
    void set_slow_log_threshold(int64_t us) { slow_log_threshold_us_ = us; }
    
    /**
     * @brief 获取慢查询阈值
     */
    int64_t get_slow_log_threshold() const { return slow_log_threshold_us_; }
    
    /**
     * @brief 设置慢查询日志最大长度
     * @param len 长度
     */
    void set_slow_log_max_len(size_t len) { slow_log_max_len_ = len; }
    
    /**
     * @brief 添加慢查询条目
     * @param command 命令
     * @param args 参数
     * @param execution_time_us 执行时间
     * @param client_ip 客户端IP
     * @param username 用户名
     */
    void add_slow_log_entry(const std::string& command,
                             const std::vector<std::string>& args,
                             int64_t execution_time_us,
                             const std::string& client_ip = "",
                             const std::string& username = "");
    
    /**
     * @brief 获取慢查询日志
     * @param count 获取数量（-1表示全部）
     * @return 慢查询条目列表
     */
    std::vector<SlowLogEntry> get_slow_log(int64_t count = -1);
    
    /**
     * @brief 获取慢查询日志长度
     */
    size_t get_slow_log_len();
    
    /**
     * @brief 重置慢查询日志
     */
    void reset_slow_log();
    
    // ==================== 监控模式 ====================
    
    /**
     * @brief 添加监控客户端
     * @param client_id 客户端ID
     */
    void add_monitor_client(const std::string& client_id);
    
    /**
     * @brief 移除监控客户端
     * @param client_id 客户端ID
     */
    void remove_monitor_client(const std::string& client_id);
    
    /**
     * @brief 广播命令到监控客户端
     * @param command 命令
     * @param args 参数
     * @param client_ip 客户端IP
     * @param username 用户名
     */
    void broadcast_to_monitors(const std::string& command,
                                const std::vector<std::string>& args,
                                const std::string& client_ip = "",
                                const std::string& username = "");
    
    /**
     * @brief 获取监控客户端数量
     */
    size_t get_monitor_client_count();
    
    // ==================== 信息获取 ====================
    
    /**
     * @brief 获取服务器信息
     * @param section 可选的部分（server, clients, memory, persistence, stats, replication, cpu, cluster, keyspace）
     * @return 信息字符串
     */
    std::string get_info(const std::string& section = "");
    
    /**
     * @brief 获取服务器信息
     * @return 服务器信息映射
     */
    std::unordered_map<std::string, std::string> get_server_info();
    
    /**
     * @brief 获取客户端信息
     * @return 客户端信息映射
     */
    std::unordered_map<std::string, std::string> get_client_info();
    
    /**
     * @brief 获取内存信息
     * @return 内存信息映射
     */
    std::unordered_map<std::string, std::string> get_memory_info();
    
    /**
     * @brief 获取持久化信息
     * @return 持久化信息映射
     */
    std::unordered_map<std::string, std::string> get_persistence_info();
    
    /**
     * @brief 获取统计信息
     * @return 统计信息映射
     */
    std::unordered_map<std::string, std::string> get_stats_info();
    
    /**
     * @brief 获取CPU信息
     * @return CPU信息映射
     */
    std::unordered_map<std::string, std::string> get_cpu_info();
    
    // ==================== 历史数据 ====================
    
    /**
     * @brief 获取指标历史
     * @param samples 样本数
     * @return 指标样本列表
     */
    std::vector<MetricsSample> get_metrics_history(size_t samples = 100);
    
    /**
     * @brief 设置历史样本最大数量
     * @param max 最大数量
     */
    void set_max_history_samples(size_t max) { max_history_samples_ = max; }
    
    // ==================== 告警系统 ====================
    
    /**
     * @brief 设置告警阈值
     * @param metric 指标名
     * @param warning_threshold 警告阈值
     * @param critical_threshold 严重阈值
     */
    void set_alert_threshold(const std::string& metric,
                              double warning_threshold,
                              double critical_threshold);
    
    /**
     * @brief 获取告警阈值
     * @param metric 指标名
     * @return 阈值
     */
    AlertThreshold get_alert_threshold(const std::string& metric);
    
    /**
     * @brief 检查健康状态
     * @return 健康状态映射
     */
    std::unordered_map<std::string, std::string> check_health();
    
    // ==================== 线程控制 ====================
    
    /**
     * @brief 启动采样线程
     */
    void start();
    
    /**
     * @brief 停止采样线程
     */
    void stop();
    
    /**
     * @brief 检查是否正在运行
     */
    bool is_running() const { return running_; }
    
    // ==================== 运行时间 ====================
    
    /**
     * @brief 获取运行时间（秒）
     */
    int64_t get_uptime() const {
        return CacheEntry::get_current_timestamp_seconds() - start_time_;
    }
    
    /**
     * @brief 格式化运行时间
     */
    std::string format_uptime() const;
};

/**
 * @brief 命令执行计时器
 * 
 * RAII风格的计时器，用于测量命令执行时间
 */
class CommandTimer {
private:
    std::chrono::high_resolution_clock::time_point start_;
    std::string command_;
    MonitorManager* monitor_;
    
public:
    CommandTimer(const std::string& cmd, MonitorManager* monitor)
        : command_(cmd), monitor_(monitor) {
        start_ = std::chrono::high_resolution_clock::now();
    }
    
    ~CommandTimer() {
        if (monitor_) {
            auto end = std::chrono::high_resolution_clock::now();
            auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start_);
            monitor_->record_command(command_, duration.count());
        }
    }
    
    /**
     * @brief 获取已用时间（微秒）
     */
    int64_t elapsed_us() const {
        auto now = std::chrono::high_resolution_clock::now();
        return std::chrono::duration_cast<std::chrono::microseconds>(now - start_).count();
    }
};

#endif // DISTRIBUTED_CACHE_MONITOR_H
