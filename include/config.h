/**
 * @file config.h
 * @brief 配置管理模块
 * @author Distributed Cache System
 * @date 2024
 * 
 * 本文件实现了配置管理功能：
 * - 配置文件解析
 * - 运行时配置修改
 * - 配置持久化
 */

#ifndef DISTRIBUTED_CACHE_CONFIG_H
#define DISTRIBUTED_CACHE_CONFIG_H

#include "common.h"

/**
 * @brief 服务器配置结构
 */
struct ServerConfig {
    // 网络配置
    std::string bind_address;              ///< 绑定地址
    uint16_t port;                          ///< 端口
    size_t max_clients;                     ///< 最大客户端数
    int64_t timeout;                        ///< 客户端超时时间（秒）
    int64_t tcp_keepalive;                  ///< TCP keepalive
    
    // 通用配置
    std::string daemonize;                  ///< 是否以守护进程运行
    std::string pidfile;                    ///< PID文件路径
    std::string logfile;                    ///< 日志文件路径
    std::string loglevel;                   ///< 日志级别
    
    // 内存配置
    size_t maxmemory;                       ///< 最大内存
    std::string maxmemory_policy;           ///< 内存淘汰策略
    size_t maxmemory_samples;                ///< 内存淘汰采样数
    
    // 持久化配置
    std::string rdb_filename;               ///< RDB文件名
    std::string rdb_compression;            ///< RDB压缩
    std::string rdb_checksum;               ///< RDB校验和
    std::string save_conditions;             ///< 自动保存条件
    
    std::string appendonly;                  ///< 是否启用AOF
    std::string appendfilename;              ///< AOF文件名
    std::string appendfsync;                 ///< AOF同步策略
    std::string no_appendfsync_on_rewrite;   ///< 重写时是否禁止同步
    std::string auto_aof_rewrite_percentage;  ///< 自动重写百分比
    size_t auto_aof_rewrite_min_size;        ///< 自动重写最小大小
    
    // 复制配置
    std::string replicaof;                   ///< 主节点地址
    std::string masterauth;                  ///< 主节点认证
    std::string replica_serve_stale_data;     ///< 从节点是否提供过期数据
    std::string replica_read_only;           ///< 从节点是否只读
    int64_t repl_ping_slave_period;          ///< 从节点ping周期
    int64_t repl_timeout;                    ///< 复制超时
    std::string repl_disable_tcp_nodelay;     ///< 是否禁用TCP_NODELAY
    size_t repl_backlog_size;                 ///< 复制积压大小
    int64_t repl_backlog_ttl;                ///< 复制积压TTL
    
    // 安全配置
    std::string requirepass;                 ///< 密码
    std::string rename_commands;              ///< 命令重命名
    
    // 客户端配置
    size_t maxclients;                        ///< 最大客户端数
    
    // 集群配置
    std::string cluster_enabled;              ///< 是否启用集群
    std::string cluster_config_file;           ///< 集群配置文件
    int64_t cluster_node_timeout;             ///< 集群节点超时
    std::string cluster_replica_no_failover;   ///< 从节点是否不故障转移
    size_t cluster_migration_barrier;          ///< 集群迁移屏障
    
    // 慢查询配置
    int64_t slowlog_log_slower_than;          ///< 慢查询阈值（微秒）
    size_t slowlog_max_len;                    ///< 慢查询最大长度
    
    // 延迟监控配置
    std::string latency_monitor_threshold;     ///< 延迟监控阈值
    
    // 其他配置
    std::string databases;                     ///< 数据库数量
    std::string hash_max_ziplist_entries;      ///< 哈希最大压缩列表条目
    size_t hash_max_ziplist_value;             ///< 哈希最大压缩列表值
    
    ServerConfig()
        : port(DEFAULT_PORT),
          max_clients(10000),
          timeout(0),
          tcp_keepalive(0),
          maxmemory(DEFAULT_MAX_MEMORY),
          maxmemory_samples(5),
          auto_aof_rewrite_min_size(64 * 1024 * 1024),
          repl_ping_slave_period(10),
          repl_timeout(60),
          repl_backlog_size(1 * 1024 * 1024),
          repl_backlog_ttl(3600),
          maxclients(10000),
          cluster_node_timeout(15000),
          cluster_migration_barrier(1),
          slowlog_log_slower_than(10000),
          slowlog_max_len(128),
          hash_max_ziplist_entries(512),
          hash_max_ziplist_value(64) {}
};

/**
 * @brief 配置管理器
 * 
 * 管理服务器配置的加载、解析和保存
 */
class ConfigManager {
private:
    ServerConfig config_;                     ///< 当前配置
    std::string config_file_;                  ///< 配置文件路径
    std::unordered_map<std::string, std::string> config_map_;  ///< 配置键值对
    
    mutable std::shared_mutex mutex_;          ///< 读写锁
    
    // 私有方法
    bool parse_config_file(const std::string& filename);
    bool parse_line(const std::string& line);
    std::string trim_comment(const std::string& line);
    void apply_config();
    
public:
    /**
     * @brief 构造函数
     */
    ConfigManager() = default;
    
    /**
     * @brief 析构函数
     */
    ~ConfigManager() = default;
    
    // ==================== 配置加载 ====================
    
    /**
     * @brief 从文件加载配置
     * @param filename 配置文件路径
     * @return true 如果成功
     */
    bool load_from_file(const std::string& filename);
    
    /**
     * @brief 从命令行参数加载配置
     * @param argc 参数数量
     * @param argv 参数数组
     * @return true 如果成功
     */
    bool load_from_args(int argc, char* argv[]);
    
    /**
     * @brief 从字符串加载配置
     * @param config_str 配置字符串
     * @return true 如果成功
     */
    bool load_from_string(const std::string& config_str);
    
    // ==================== 配置保存 ====================
    
    /**
     * @brief 保存配置到文件
     * @param filename 文件路径（可选，使用加载时的路径）
     * @return true 如果成功
     */
    bool save_to_file(const std::string& filename = "");
    
    /**
     * @brief 生成配置字符串
     * @return 配置字符串
     */
    std::string to_string() const;
    
    // ==================== 配置获取 ====================
    
    /**
     * @brief 获取配置值
     * @param key 配置键
     * @param default_value 默认值
     * @return 配置值
     */
    std::string get(const std::string& key, const std::string& default_value = "") const;
    
    /**
     * @brief 获取整数配置值
     * @param key 配置键
     * @param default_value 默认值
     * @return 整数配置值
     */
    int64_t get_int(const std::string& key, int64_t default_value = 0) const;
    
    /**
     * @brief 获取大小配置值
     * @param key 配置键
     * @param default_value 默认值
     * @return 大小配置值
     */
    size_t get_size(const std::string& key, size_t default_value = 0) const;
    
    /**
     * @brief 获取布尔配置值
     * @param key 配置键
     * @param default_value 默认值
     * @return 布尔配置值
     */
    bool get_bool(const std::string& key, bool default_value = false) const;
    
    /**
     * @brief 获取服务器配置结构
     * @return 服务器配置结构
     */
    ServerConfig get_server_config() const;
    
    /**
     * @brief 获取所有配置键
     * @param pattern 匹配模式
     * @return 配置键列表
     */
    std::vector<std::string> get_keys(const std::string& pattern = "*") const;
    
    // ==================== 配置设置 ====================
    
    /**
     * @brief 设置配置值
     * @param key 配置键
     * @param value 配置值
     * @return true 如果成功
     */
    bool set(const std::string& key, const std::string& value);
    
    /**
     * @brief 设置整数配置值
     * @param key 配置键
     * @param value 配置值
     * @return true 如果成功
     */
    bool set_int(const std::string& key, int64_t value);
    
    /**
     * @brief 设置大小配置值
     * @param key 配置键
     * @param value 配置值
     * @return true 如果成功
     */
    bool set_size(const std::string& key, size_t value);
    
    /**
     * @brief 设置布尔配置值
     * @param key 配置键
     * @param value 配置值
     * @return true 如果成功
     */
    bool set_bool(const std::string& key, bool value);
    
    // ==================== 配置验证 ====================
    
    /**
     * @brief 验证配置
     * @param errors 输出错误列表
     * @return true 如果配置有效
     */
    bool validate(std::vector<std::string>& errors) const;
    
    /**
     * @brief 检查配置键是否存在
     * @param key 配置键
     * @return true 如果存在
     */
    bool has_key(const std::string& key) const;
    
    // ==================== 配置文件路径 ====================
    
    /**
     * @brief 获取配置文件路径
     */
    std::string get_config_file() const { return config_file_; }
    
    /**
     * @brief 设置配置文件路径
     */
    void set_config_file(const std::string& path) { config_file_ = path; }
    
    // ==================== 辅助方法 ====================
    
    /**
     * @brief 解析大小字符串（如 "100mb", "1gb"）
     * @param str 大小字符串
     * @return 字节数
     */
    static size_t parse_size_string(const std::string& str);
    
    /**
     * @brief 格式化大小为可读字符串
     * @param bytes 字节数
     * @return 可读字符串
     */
    static std::string format_size(size_t bytes);
    
    /**
     * @brief 解析时间字符串（如 "10s", "5m", "2h"）
     * @param str 时间字符串
     * @param default_unit 默认单位（秒）
     * @return 秒数
     */
    static int64_t parse_time_string(const std::string& str, const std::string& default_unit = "s");
};

/**
 * @brief 运行时配置
 * 
 * 存储运行时可修改的配置
 */
class RuntimeConfig {
private:
    std::unordered_map<std::string, std::string> config_;
    mutable std::shared_mutex mutex_;
    
public:
    RuntimeConfig() = default;
    ~RuntimeConfig() = default;
    
    /**
     * @brief 获取配置值
     */
    std::string get(const std::string& key, const std::string& default_value = "") const {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        auto it = config_.find(key);
        return it != config_.end() ? it->second : default_value;
    }
    
    /**
     * @brief 设置配置值
     */
    void set(const std::string& key, const std::string& value) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        config_[key] = value;
    }
    
    /**
     * @brief 检查键是否存在
     */
    bool has(const std::string& key) const {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        return config_.find(key) != config_.end();
    }
    
    /**
     * @brief 获取所有配置键
     */
    std::vector<std::string> get_keys() const {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        std::vector<std::string> keys;
        for (const auto& pair : config_) {
            keys.push_back(pair.first);
        }
        return keys;
    }
};

#endif // DISTRIBUTED_CACHE_CONFIG_H
