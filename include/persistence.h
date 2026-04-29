/**
 * @file persistence.h
 * @brief 数据持久化模块
 * @author Distributed Cache System
 * @date 2024
 * 
 * 本文件实现了数据持久化功能：
 * - RDB（Redis Database）快照持久化
 * - AOF（Append Only File）追加文件持久化
 * - 混合持久化模式
 * - 支持自动定时保存和手动保存
 */

#ifndef DISTRIBUTED_CACHE_PERSISTENCE_H
#define DISTRIBUTED_CACHE_PERSISTENCE_H

#include "cache_interface.h"
#include "thread_safe_cache.h"
#include <atomic>
#include <thread>
#include <condition_variable>

/**
 * @brief RDB持久化配置
 */
struct RDBSaveConfig {
    int64_t interval_seconds;     ///< 保存间隔（秒）
    size_t min_changes;           ///< 最小变更数
    std::string filename;          ///< 文件名
    
    RDBSaveConfig() 
        : interval_seconds(300), min_changes(100), filename("dump.rdb") {}
};

/**
 * @brief AOF持久化配置
 */
struct AOFSyncConfig {
    enum class SyncPolicy {
        ALWAYS,    ///< 每次写入都同步
        EVERYSEC,  ///< 每秒同步一次
        NO         ///< 由操作系统决定
    };
    
    std::string filename;          ///< 文件名
    SyncPolicy sync_policy;        ///< 同步策略
    bool auto_rewrite;             ///< 是否自动重写
    size_t rewrite_min_size;       ///< 触发重写的最小大小
    double rewrite_percentage;     ///< 触发重写的增长百分比
    
    AOFSyncConfig() 
        : filename("appendonly.aof"),
          sync_policy(SyncPolicy::EVERYSEC),
          auto_rewrite(true),
          rewrite_min_size(64 * 1024 * 1024),
          rewrite_percentage(100.0) {}
};

/**
 * @brief 持久化管理器
 * 
 * 管理RDB和AOF两种持久化方式
 */
class PersistenceManager : public CacheObserver {
private:
    ThreadSafeCache* cache_;                ///< 缓存指针
    
    PersistenceMode mode_;                   ///< 持久化模式
    
    // RDB相关
    RDBSaveConfig rdb_config_;               ///< RDB配置
    std::atomic<size_t> changes_since_save_; ///< 上次保存后的变更数
    int64_t last_save_time_;                  ///< 上次保存时间
    
    // AOF相关
    AOFSyncConfig aof_config_;                ///< AOF配置
    std::ofstream aof_file_;                  ///< AOF文件流
    size_t aof_file_size_;                    ///< AOF文件大小
    size_t aof_base_size_;                    ///< 重写基准大小
    
    // 后台线程
    std::unique_ptr<std::thread> rdb_thread_; ///< RDB后台保存线程
    std::unique_ptr<std::thread> aof_thread_; ///< AOF后台同步线程
    std::atomic<bool> running_;               ///< 是否运行中
    std::condition_variable_any cv_;          ///< 条件变量
    
    // 统计
    std::atomic<size_t> rdb_saves_;           ///< RDB保存次数
    std::atomic<size_t> aof_writes_;          ///< AOF写入次数
    std::atomic<size_t> aof_rewrites_;        ///< AOF重写次数
    
    // 私有方法
    bool save_rdb_internal(const std::string& filename);
    size_t load_rdb_internal(const std::string& filename);
    void append_aof_command(const std::string& command);
    void aof_sync_loop();
    bool rewrite_aof_internal();
    void check_auto_save_conditions();
    void check_auto_rewrite_conditions();
    
    // RDB序列化/反序列化
    std::string serialize_entry_rdb(const CacheEntry& entry);
    bool deserialize_entry_rdb(const std::string& data, CacheEntry& entry);
    
    // AOF命令格式
    std::string format_aof_command(const std::string& cmd, const std::vector<std::string>& args);
    
public:
    /**
     * @brief 构造函数
     * @param cache 缓存指针
     * @param mode 持久化模式
     */
    PersistenceManager(ThreadSafeCache* cache, PersistenceMode mode = PersistenceMode::RDB);
    
    /**
     * @brief 析构函数
     */
    ~PersistenceManager() override;
    
    // ==================== CacheObserver 实现 ====================
    
    void on_cache_event(const CacheEvent& event) override;
    std::string get_name() const override { return "PersistenceManager"; }
    
    // ==================== RDB持久化 ====================
    
    /**
     * @brief 设置RDB配置
     * @param config RDB配置
     */
    void set_rdb_config(const RDBSaveConfig& config);
    
    /**
     * @brief 获取RDB配置
     * @return RDB配置
     */
    RDBSaveConfig get_rdb_config() const { return rdb_config_; }
    
    /**
     * @brief 手动执行RDB保存（同步）
     * @param filename 文件名（可选）
     * @return true 如果成功
     */
    bool save_rdb_sync(const std::string& filename = "");
    
    /**
     * @brief 异步执行RDB保存
     * @param filename 文件名（可选）
     */
    void save_rdb_async(const std::string& filename = "");
    
    /**
     * @brief 从RDB文件加载数据
     * @param filename 文件名（可选）
     * @return 加载的条目数（0表示失败或无数据）
     */
    size_t load_rdb(const std::string& filename = "");
    
    /**
     * @brief 检查是否正在进行RDB保存
     * @return true 如果正在保存
     */
    bool is_rdb_saving() const;
    
    // ==================== AOF持久化 ====================
    
    /**
     * @brief 设置AOF配置
     * @param config AOF配置
     */
    void set_aof_config(const AOFSyncConfig& config);
    
    /**
     * @brief 获取AOF配置
     * @return AOF配置
     */
    AOFSyncConfig get_aof_config() const { return aof_config_; }
    
    /**
     * @brief 从AOF文件加载数据
     * @param filename 文件名（可选）
     * @return 执行的命令数（0表示失败或无数据）
     */
    size_t load_aof(const std::string& filename = "");
    
    /**
     * @brief 触发AOF重写
     * @param async 是否异步执行
     * @return true 如果成功（同步模式）
     */
    bool rewrite_aof(bool async = true);
    
    /**
     * @brief 手动执行AOF同步
     */
    void sync_aof();
    
    // ==================== 通用方法 ====================
    
    /**
     * @brief 设置持久化模式
     * @param mode 持久化模式
     */
    void set_mode(PersistenceMode mode);
    
    /**
     * @brief 获取持久化模式
     * @return 持久化模式
     */
    PersistenceMode get_mode() const { return mode_; }
    
    /**
     * @brief 启动后台持久化线程
     */
    void start();
    
    /**
     * @brief 停止后台持久化线程
     */
    void stop();
    
    /**
     * @brief 执行关闭前的持久化
     */
    void shutdown_save();
    
    /**
     * @brief 获取持久化统计信息
     * @return 统计信息字符串
     */
    std::string get_stats() const;
    
    // ==================== 自动保存条件 ====================
    
    /**
     * @brief 添加自动保存条件
     * @param seconds 时间间隔（秒）
     * @param changes 变更数量
     */
    void add_save_condition(int64_t seconds, size_t changes);
};

/**
 * @brief 缓存预热器
 * 
 * 用于系统启动时从持久化文件或其他数据源加载预热数据
 */
class CacheWarmer {
private:
    ThreadSafeCache* cache_;                ///< 缓存指针
    PersistenceManager* persistence_;        ///< 持久化管理器指针
    
public:
    /**
     * @brief 构造函数
     * @param cache 缓存指针
     * @param persistence 持久化管理器指针（可选）
     */
    CacheWarmer(ThreadSafeCache* cache, PersistenceManager* persistence = nullptr);
    
    /**
     * @brief 从RDB文件预热
     * @param filename RDB文件名
     * @return 加载的条目数量
     */
    size_t warm_from_rdb(const std::string& filename);
    
    /**
     * @brief 从AOF文件预热
     * @param filename AOF文件名
     * @return 执行的命令数量
     */
    size_t warm_from_aof(const std::string& filename);
    
    /**
     * @brief 从键值对映射预热
     * @param data 键值对映射
     * @param ttl 存活时间
     * @return 加载的条目数量
     */
    size_t warm_from_map(const std::unordered_map<std::string, std::string>& data,
                         int64_t ttl = DEFAULT_TTL);
    
    /**
     * @brief 从CSV文件预热
     * 格式：key,value[,ttl]
     * @param filename CSV文件名
     * @param default_ttl 默认TTL
     * @return 加载的条目数量
     */
    size_t warm_from_csv(const std::string& filename, int64_t default_ttl = DEFAULT_TTL);
    
    /**
     * @brief 生成预热数据（用于测试）
     * @param count 数据量
     * @param value_size 值大小（字节）
     * @param ttl 存活时间
     * @return 生成的条目数量
     */
    size_t generate_test_data(size_t count, size_t value_size = 100, int64_t ttl = DEFAULT_TTL);
    
    /**
     * @brief 获取预热进度（如果有后台预热任务）
     * @return 进度百分比（0.0 - 100.0）
     */
    double get_progress() const { return 100.0; }
};

#endif // DISTRIBUTED_CACHE_PERSISTENCE_H
