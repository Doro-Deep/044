/**
 * @file cache_interface.h
 * @brief 分布式缓存系统接口定义
 * @author Distributed Cache System
 * @date 2024
 * 
 * 本文件定义了分布式缓存系统的核心接口，包括：
 * - CacheInterface: 缓存操作接口
 * - CacheObserver: 缓存事件观察者接口
 * - CacheStats: 缓存统计信息接口
 */

#ifndef DISTRIBUTED_CACHE_INTERFACE_H
#define DISTRIBUTED_CACHE_INTERFACE_H

#include "common.h"

/**
 * @brief 缓存事件类型
 */
enum class CacheEventType {
    SET,          ///< 设置键值对
    GET,          ///< 获取键值对
    DEL,          ///< 删除键值对
    EXPIRE,       ///< 键过期
    EVICT,        ///< 键淘汰
    FLUSH,        ///< 清空缓存
    PERSIST,      ///< 持久化事件
    RESTORE       ///< 恢复事件
};

/**
 * @brief 缓存事件结构
 */
struct CacheEvent {
    CacheEventType type;           ///< 事件类型
    std::string key;               ///< 相关键
    std::string old_value;         ///< 旧值（如果有）
    std::string new_value;         ///< 新值（如果有）
    int64_t timestamp;             ///< 时间戳
    
    CacheEvent() : type(CacheEventType::SET), timestamp(0) {}
    
    CacheEvent(CacheEventType t, const std::string& k = "",
               const std::string& old_val = "", const std::string& new_val = "")
        : type(t), key(k), old_value(old_val), new_value(new_val),
          timestamp(CacheEntry::get_current_timestamp_ms()) {}
};

/**
 * @brief 缓存事件观察者接口
 * 
 * 实现此接口以接收缓存事件通知
 */
class CacheObserver {
public:
    virtual ~CacheObserver() = default;
    
    /**
     * @brief 当缓存事件发生时被调用
     * @param event 缓存事件
     */
    virtual void on_cache_event(const CacheEvent& event) = 0;
    
    /**
     * @brief 获取观察者名称
     * @return 观察者名称
     */
    virtual std::string get_name() const = 0;
};

/**
 * @brief 缓存接口抽象类
 * 
 * 定义了缓存系统的核心操作接口
 */
class CacheInterface {
public:
    virtual ~CacheInterface() = default;
    
    // ==================== 基本操作 ====================
    
    /**
     * @brief 设置键值对
     * @param key 键
     * @param value 值
     * @param ttl 存活时间（秒），0表示永不过期
     * @return 操作状态码
     */
    virtual StatusCode set(const std::string& key, const std::string& value, 
                           int64_t ttl = DEFAULT_TTL) = 0;
    
    /**
     * @brief 获取值
     * @param key 键
     * @param value 输出参数，用于存储获取的值
     * @return 操作状态码
     */
    virtual StatusCode get(const std::string& key, std::string& value) = 0;
    
    /**
     * @brief 删除键值对
     * @param key 键
     * @return 操作状态码
     */
    virtual StatusCode del(const std::string& key) = 0;
    
    /**
     * @brief 检查键是否存在
     * @param key 键
     * @return true 如果存在
     */
    virtual bool exists(const std::string& key) = 0;
    
    // ==================== 批量操作 ====================
    
    /**
     * @brief 批量设置键值对
     * @param key_values 键值对映射
     * @param ttl 存活时间
     * @return 成功设置的数量
     */
    virtual size_t mset(const std::unordered_map<std::string, std::string>& key_values,
                        int64_t ttl = DEFAULT_TTL) = 0;
    
    /**
     * @brief 批量获取值
     * @param keys 键列表
     * @param values 输出参数，存储键值对映射
     * @return 成功获取的数量
     */
    virtual size_t mget(const std::vector<std::string>& keys,
                        std::unordered_map<std::string, std::string>& values) = 0;
    
    // ==================== TTL操作 ====================
    
    /**
     * @brief 设置过期时间
     * @param key 键
     * @param ttl 存活时间（秒）
     * @return 操作状态码
     */
    virtual StatusCode expire(const std::string& key, int64_t ttl) = 0;
    
    /**
     * @brief 获取剩余存活时间
     * @param key 键
     * @return 剩余秒数，-1表示永不过期，-2表示键不存在或已过期
     */
    virtual int64_t ttl(const std::string& key) = 0;
    
    /**
     * @brief 移除过期时间（使键永不过期）
     * @param key 键
     * @return 操作状态码
     */
    virtual StatusCode persist(const std::string& key) = 0;
    
    // ==================== 统计操作 ====================
    
    /**
     * @brief 获取所有键
     * @param pattern 匹配模式（可选）
     * @return 键列表
     */
    virtual std::vector<std::string> keys(const std::string& pattern = "*") = 0;
    
    /**
     * @brief 获取键的数量
     * @return 键总数
     */
    virtual size_t count() = 0;
    
    /**
     * @brief 清空缓存
     */
    virtual void flush() = 0;
    
    // ==================== 内存管理 ====================
    
    /**
     * @brief 获取已使用内存
     * @return 已使用字节数
     */
    virtual size_t get_used_memory() = 0;
    
    /**
     * @brief 获取最大内存限制
     * @return 最大内存字节数
     */
    virtual size_t get_max_memory() = 0;
    
    /**
     * @brief 设置最大内存限制
     * @param max_memory 最大内存字节数
     */
    virtual void set_max_memory(size_t max_memory) = 0;
    
    /**
     * @brief 手动触发过期清理
     * @return 清理的过期键数量
     */
    virtual size_t cleanup_expired() = 0;
    
    // ==================== 观察者模式 ====================
    
    /**
     * @brief 注册观察者
     * @param observer 观察者指针
     */
    virtual void add_observer(CacheObserver* observer) = 0;
    
    /**
     * @brief 注销观察者
     * @param observer 观察者指针
     */
    virtual void remove_observer(CacheObserver* observer) = 0;
    
    /**
     * @brief 通知所有观察者
     * @param event 缓存事件
     */
    virtual void notify_observers(const CacheEvent& event) = 0;
};

/**
 * @brief 缓存统计接口
 * 
 * 提供缓存性能统计和监控信息
 */
class CacheStatsInterface {
public:
    virtual ~CacheStatsInterface() = default;
    
    /**
     * @brief 获取命中次数
     */
    virtual size_t get_hits() const = 0;
    
    /**
     * @brief 获取未命中次数
     */
    virtual size_t get_misses() const = 0;
    
    /**
     * @brief 获取命中率
     */
    virtual double get_hit_rate() const = 0;
    
    /**
     * @brief 获取已淘汰键数
     */
    virtual size_t get_evicted_count() const = 0;
    
    /**
     * @brief 获取已过期键数
     */
    virtual size_t get_expired_count() const = 0;
    
    /**
     * @brief 获取总操作数
     */
    virtual size_t get_total_operations() const = 0;
    
    /**
     * @brief 重置统计数据
     */
    virtual void reset_stats() = 0;
    
    /**
     * @brief 获取统计信息字符串
     */
    virtual std::string to_string() const = 0;
};

/**
 * @brief 可序列化接口
 * 
 * 实现此接口以支持数据持久化
 */
class Serializable {
public:
    virtual ~Serializable() = default;
    
    /**
     * @brief 序列化为字符串
     * @return 序列化后的字符串
     */
    virtual std::string serialize() const = 0;
    
    /**
     * @brief 从字符串反序列化
     * @param data 序列化数据
     * @return true 如果成功
     */
    virtual bool deserialize(const std::string& data) = 0;
};

#endif // DISTRIBUTED_CACHE_INTERFACE_H
