/**
 * @file lfu_cache.h
 * @brief LFU（最不经常使用）缓存实现
 * @author Distributed Cache System
 * @date 2024
 * 
 * 本文件实现了LFU缓存淘汰策略：
 * - 维护每个条目的访问频率
 * - 当缓存满时，淘汰访问频率最低的条目
 * - 如果频率相同，淘汰最旧的条目（LFU with aging）
 */

#ifndef DISTRIBUTED_CACHE_LFU_CACHE_H
#define DISTRIBUTED_CACHE_LFU_CACHE_H

#include "cache_interface.h"

/**
 * @brief LFU缓存实现类
 * 
 * LFU (Least Frequently Used) 缓存淘汰策略：
 * - 当缓存满时，淘汰访问频率最低的条目
 * - 使用频率桶实现，每个频率对应一个条目列表
 * - 当频率相同时，淘汰最早的条目
 */
class LFUCache : public CacheInterface, public CacheStatsInterface {
private:
    // 频率节点
    struct FreqNode {
        size_t frequency;
        std::list<std::string> keys;  // 该频率下的键列表
        FreqNode* prev;
        FreqNode* next;
        
        FreqNode() : frequency(0), prev(nullptr), next(nullptr) {}
        explicit FreqNode(size_t freq) : frequency(freq), prev(nullptr), next(nullptr) {}
    };
    
    // 键信息
    struct KeyInfo {
        CacheEntry entry;
        FreqNode* freq_node;
        std::list<std::string>::iterator key_iter;
        
        KeyInfo() : freq_node(nullptr) {}
        KeyInfo(const CacheEntry& e, FreqNode* fn, std::list<std::string>::iterator it)
            : entry(e), freq_node(fn), key_iter(it) {}
    };
    
    // 成员变量
    size_t max_memory_;                  ///< 最大内存限制
    size_t used_memory_;                 ///< 已使用内存
    size_t max_entries_;                 ///< 最大条目数
    
    std::unordered_map<std::string, KeyInfo> cache_map_;  ///< 键到信息的映射
    FreqNode* head_;                     ///< 频率链表头（最小频率）
    
    // 统计信息
    size_t hits_;                        ///< 命中次数
    size_t misses_;                      ///< 未命中次数
    size_t evicted_count_;               ///< 已淘汰数量
    size_t expired_count_;               ///< 已过期数量
    size_t total_operations_;            ///< 总操作数
    
    // 观察者列表
    std::vector<CacheObserver*> observers_;
    
    // 私有方法
    FreqNode* get_or_create_freq_node(size_t freq);
    void remove_freq_node_if_empty(FreqNode* node);
    void increment_frequency(const std::string& key);
    void add_new_entry(const std::string& key, const CacheEntry& entry);
    bool evict_if_needed(size_t required_size);
    std::string select_eviction_candidate();
    
public:
    /**
     * @brief 构造函数
     * @param max_memory 最大内存限制（字节）
     * @param max_entries 最大条目数
     */
    explicit LFUCache(size_t max_memory = DEFAULT_MAX_MEMORY,
                      size_t max_entries = DEFAULT_MAX_ENTRIES);
    
    /**
     * @brief 析构函数
     */
    ~LFUCache() override;
    
    // ==================== 禁止拷贝和移动 ====================
    LFUCache(const LFUCache&) = delete;
    LFUCache& operator=(const LFUCache&) = delete;
    LFUCache(LFUCache&&) = delete;
    LFUCache& operator=(LFUCache&&) = delete;
    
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
    
    size_t get_hits() const override { return hits_; }
    
    size_t get_misses() const override { return misses_; }
    
    double get_hit_rate() const override {
        size_t total = hits_ + misses_;
        return total == 0 ? 0.0 : static_cast<double>(hits_) / total;
    }
    
    size_t get_evicted_count() const override { return evicted_count_; }
    
    size_t get_expired_count() const override { return expired_count_; }
    
    size_t get_total_operations() const override { return total_operations_; }
    
    void reset_stats() override;
    
    std::string to_string() const override;
    
    // ==================== 额外方法 ====================
    
    /**
     * @brief 获取指定频率的键数量
     * @param freq 频率
     * @return 该频率的键数量
     */
    size_t get_key_count_by_freq(size_t freq);
    
    /**
     * @brief 获取频率分布
     * @return 频率到键数量的映射
     */
    std::unordered_map<size_t, size_t> get_frequency_distribution();
};

#endif // DISTRIBUTED_CACHE_LFU_CACHE_H
