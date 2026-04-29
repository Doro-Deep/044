/**
 * @file thread_safe_cache.h
 * @brief 线程安全缓存包装器
 * @author Distributed Cache System
 * @date 2024
 * 
 * 本文件实现了线程安全的缓存包装器：
 * - 使用读写锁（shared_mutex）实现并发安全
 * - 支持多读者单写者模式
 * - 提供细粒度的锁控制
 * - 支持过期清理后台线程
 */

#ifndef DISTRIBUTED_CACHE_THREAD_SAFE_CACHE_H
#define DISTRIBUTED_CACHE_THREAD_SAFE_CACHE_H

#include "cache_interface.h"
#include "lru_cache.h"
#include "lfu_cache.h"
#include <atomic>
#include <thread>
#include <condition_variable>

/**
 * @brief 线程安全缓存包装器
 * 
 * 使用装饰器模式为缓存添加线程安全功能：
 * - 读操作使用共享锁（shared_lock）
 * - 写操作使用独占锁（unique_lock）
 * - 支持后台过期清理线程
 */
class ThreadSafeCache : public CacheInterface, public CacheStatsInterface {
private:
    std::unique_ptr<CacheInterface> cache_;         ///< 底层缓存实现
    CacheStatsInterface* stats_;                      ///< 统计接口指针
    
    mutable std::shared_mutex mutex_;                 ///< 读写锁
    
    // 后台线程相关
    std::unique_ptr<std::thread> cleanup_thread_;     ///< 过期清理线程
    std::atomic<bool> running_;                       ///< 是否运行中
    int64_t cleanup_interval_ms_;                     ///< 清理间隔（毫秒）
    std::condition_variable_any cv_;                  ///< 条件变量
    mutable std::mutex cv_mutex_;                     ///< 条件变量互斥锁
    
    // 统计信息（额外的并发统计）
    std::atomic<size_t> concurrent_reads_;           ///< 当前并发读操作数
    std::atomic<size_t> concurrent_writes_;          ///< 当前并发写操作数
    std::atomic<size_t> total_concurrent_reads_;     ///< 总并发读操作数
    std::atomic<size_t> total_concurrent_writes_;    ///< 总并发写操作数
    
    /**
     * @brief 后台清理线程函数
     */
    void cleanup_loop();
    
public:
    /**
     * @brief 构造函数
     * @param policy 淘汰策略
     * @param max_memory 最大内存
     * @param max_entries 最大条目数
     * @param enable_cleanup_thread 是否启用后台清理线程
     * @param cleanup_interval_ms 清理间隔（毫秒）
     */
    explicit ThreadSafeCache(EvictionPolicy policy = EvictionPolicy::LRU,
                             size_t max_memory = DEFAULT_MAX_MEMORY,
                             size_t max_entries = DEFAULT_MAX_ENTRIES,
                             bool enable_cleanup_thread = true,
                             int64_t cleanup_interval_ms = 1000);
    
    /**
     * @brief 析构函数
     */
    ~ThreadSafeCache() override;
    
    // ==================== 禁止拷贝和移动 ====================
    ThreadSafeCache(const ThreadSafeCache&) = delete;
    ThreadSafeCache& operator=(const ThreadSafeCache&) = delete;
    ThreadSafeCache(ThreadSafeCache&&) = delete;
    ThreadSafeCache& operator=(ThreadSafeCache&&) = delete;
    
    // ==================== 线程控制 ====================
    
    /**
     * @brief 启动后台清理线程
     */
    void start_cleanup_thread();
    
    /**
     * @brief 停止后台清理线程
     */
    void stop_cleanup_thread();
    
    /**
     * @brief 手动触发清理
     */
    void trigger_cleanup();
    
    // ==================== CacheInterface 实现 ====================
    
    StatusCode set(const std::string& key, const std::string& value,
                   int64_t ttl = DEFAULT_TTL) override;
    
    StatusCode get(const std::string& key, std::string& value) override;
    
    StatusCode del(const std::string& key) override;
    
    bool exists(const std::string& key) override;
    
    size_t mset(const std::unordered_map<std::string, std::string>& key_values,
                int64_t ttl = DEFAULT_TTL) override;
    
    size_t mget(const std::vector<std::string>& keys,
                std::unordered_map<std::string, std::string>& values) override;
    
    StatusCode expire(const std::string& key, int64_t ttl) override;
    
    int64_t ttl(const std::string& key) override;
    
    StatusCode persist(const std::string& key) override;
    
    std::vector<std::string> keys(const std::string& pattern = "*") override;
    
    size_t count() override;
    
    void flush() override;
    
    size_t get_used_memory() override;
    
    size_t get_max_memory() override;
    
    void set_max_memory(size_t max_memory) override;
    
    size_t cleanup_expired() override;
    
    void add_observer(CacheObserver* observer) override;
    
    void remove_observer(CacheObserver* observer) override;
    
    void notify_observers(const CacheEvent& event) override;
    
    // ==================== CacheStatsInterface 实现 ====================
    
    size_t get_hits() const override;
    
    size_t get_misses() const override;
    
    double get_hit_rate() const override;
    
    size_t get_evicted_count() const override;
    
    size_t get_expired_count() const override;
    
    size_t get_total_operations() const override;
    
    void reset_stats() override;
    
    std::string to_string() const override;
    
    // ==================== 并发统计 ====================
    
    /**
     * @brief 获取当前并发读操作数
     */
    size_t get_concurrent_reads() const { return concurrent_reads_.load(); }
    
    /**
     * @brief 获取当前并发写操作数
     */
    size_t get_concurrent_writes() const { return concurrent_writes_.load(); }
    
    /**
     * @brief 获取总并发读操作数
     */
    size_t get_total_concurrent_reads() const { return total_concurrent_reads_.load(); }
    
    /**
     * @brief 获取总并发写操作数
     */
    size_t get_total_concurrent_writes() const { return total_concurrent_writes_.load(); }
};

/**
 * @brief 分段锁缓存（更高并发性能）
 * 
 * 将缓存分成多个段（segment），每个段有独立的锁
 * 不同段的操作可以完全并发执行
 */
class ShardedCache : public CacheInterface, public CacheStatsInterface {
private:
    size_t shard_count_;                              ///< 段数量
    std::vector<std::unique_ptr<ThreadSafeCache>> shards_;  ///< 段列表
    
    /**
     * @brief 计算键对应的段索引
     * @param key 键
     * @return 段索引
     */
    size_t get_shard_index(const std::string& key) const {
        uint32_t hash = hash_string(key);
        return hash % shard_count_;
    }
    
public:
    /**
     * @brief 构造函数
     * @param shard_count 段数量（建议为CPU核心数的2-4倍）
     * @param policy 淘汰策略
     * @param max_memory 最大内存（每段）
     * @param max_entries 最大条目数（每段）
     */
    explicit ShardedCache(size_t shard_count = 16,
                          EvictionPolicy policy = EvictionPolicy::LRU,
                          size_t max_memory = DEFAULT_MAX_MEMORY / 16,
                          size_t max_entries = DEFAULT_MAX_ENTRIES / 16);
    
    /**
     * @brief 析构函数
     */
    ~ShardedCache() override = default;
    
    // ==================== CacheInterface 实现 ====================
    
    StatusCode set(const std::string& key, const std::string& value,
                   int64_t ttl = DEFAULT_TTL) override;
    
    StatusCode get(const std::string& key, std::string& value) override;
    
    StatusCode del(const std::string& key) override;
    
    bool exists(const std::string& key) override;
    
    size_t mset(const std::unordered_map<std::string, std::string>& key_values,
                int64_t ttl = DEFAULT_TTL) override;
    
    size_t mget(const std::vector<std::string>& keys,
                std::unordered_map<std::string, std::string>& values) override;
    
    StatusCode expire(const std::string& key, int64_t ttl) override;
    
    int64_t ttl(const std::string& key) override;
    
    StatusCode persist(const std::string& key) override;
    
    std::vector<std::string> keys(const std::string& pattern = "*") override;
    
    size_t count() override;
    
    void flush() override;
    
    size_t get_used_memory() override;
    
    size_t get_max_memory() override;
    
    void set_max_memory(size_t max_memory) override;
    
    size_t cleanup_expired() override;
    
    void add_observer(CacheObserver* observer) override;
    
    void remove_observer(CacheObserver* observer) override;
    
    void notify_observers(const CacheEvent& event) override;
    
    // ==================== CacheStatsInterface 实现 ====================
    
    size_t get_hits() const override;
    
    size_t get_misses() const override;
    
    double get_hit_rate() const override;
    
    size_t get_evicted_count() const override;
    
    size_t get_expired_count() const override;
    
    size_t get_total_operations() const override;
    
    void reset_stats() override;
    
    std::string to_string() const override;
    
    // ==================== 分段统计 ====================
    
    /**
     * @brief 获取段数量
     */
    size_t get_shard_count() const { return shard_count_; }
    
    /**
     * @brief 获取指定段的统计信息
     * @param index 段索引
     * @return 段的统计字符串
     */
    std::string get_shard_stats(size_t index) const;
};

#endif // DISTRIBUTED_CACHE_THREAD_SAFE_CACHE_H
