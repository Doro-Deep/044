/**
 * @file lru_cache.h
 * @brief LRU（最近最少使用）缓存实现
 * @author Distributed Cache System
 * @date 2024
 * 
 * 本文件实现了LRU缓存淘汰策略：
 * - 使用双向链表维护访问顺序
 * - 使用哈希表实现O(1)时间复杂度的访问
 * - 当缓存满时，淘汰最久未使用的条目
 */

#ifndef DISTRIBUTED_CACHE_LRU_CACHE_H
#define DISTRIBUTED_CACHE_LRU_CACHE_H

#include "cache_interface.h"

/**
 * @brief LRU缓存实现类
 * 
 * LRU (Least Recently Used) 缓存淘汰策略：
 * - 当缓存满时，淘汰最久未使用的条目
 * - 使用双向链表 + 哈希表实现O(1)时间复杂度的操作
 */
class LRUCache : public CacheInterface, public CacheStatsInterface {
private:
    // 双向链表节点
    struct ListNode {
        std::string key;
        CacheEntry entry;
        ListNode* prev;
        ListNode* next;
        
        ListNode() : prev(nullptr), next(nullptr) {}
        ListNode(const std::string& k, const CacheEntry& e) 
            : key(k), entry(e), prev(nullptr), next(nullptr) {}
    };
    
    // 成员变量
    size_t max_memory_;                  ///< 最大内存限制
    size_t used_memory_;                 ///< 已使用内存
    size_t max_entries_;                 ///< 最大条目数
    
    std::unordered_map<std::string, ListNode*> cache_map_;  ///< 哈希表
    ListNode* head_;                     ///< 链表头（最近使用）
    ListNode* tail_;                     ///< 链表尾（最久未使用）
    
    // 统计信息
    size_t hits_;                        ///< 命中次数
    size_t misses_;                      ///< 未命中次数
    size_t evicted_count_;               ///< 已淘汰数量
    size_t expired_count_;               ///< 已过期数量
    size_t total_operations_;            ///< 总操作数
    
    // 观察者列表
    std::vector<CacheObserver*> observers_;
    
    // 私有方法
    void move_to_head(ListNode* node);
    void remove_node(ListNode* node);
    void add_to_head(ListNode* node);
    ListNode* remove_tail();
    bool evict_if_needed(size_t required_size);
    bool is_full(size_t additional_size = 0) const;
    
public:
    /**
     * @brief 构造函数
     * @param max_memory 最大内存限制（字节）
     * @param max_entries 最大条目数
     */
    explicit LRUCache(size_t max_memory = DEFAULT_MAX_MEMORY,
                      size_t max_entries = DEFAULT_MAX_ENTRIES);
    
    /**
     * @brief 析构函数
     */
    ~LRUCache() override;
    
    // ==================== 禁止拷贝和移动 ====================
    LRUCache(const LRUCache&) = delete;
    LRUCache& operator=(const LRUCache&) = delete;
    LRUCache(LRUCache&&) = delete;
    LRUCache& operator=(LRUCache&&) = delete;
    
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
     * @brief 调试输出缓存状态
     */
    void debug_dump() const;
    
    /**
     * @brief 获取最近访问的键列表
     * @param count 获取数量
     * @return 键列表（从最近到最久）
     */
    std::vector<std::string> get_recent_keys(size_t count);
};

#endif // DISTRIBUTED_CACHE_LRU_CACHE_H
