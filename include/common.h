/**
 * @file common.h
 * @brief 分布式缓存系统公共定义和工具函数
 * @author Distributed Cache System
 * @date 2024
 * 
 * 本文件定义了分布式缓存系统的公共数据类型、常量、枚举和工具函数。
 * 所有模块都应该包含此文件以确保类型一致性。
 */

#ifndef DISTRIBUTED_CACHE_COMMON_H
#define DISTRIBUTED_CACHE_COMMON_H

#include <iostream>
#include <string>
#include <vector>
#include <map>
#include <unordered_map>
#include <set>
#include <unordered_set>
#include <queue>
#include <list>
#include <memory>
#include <mutex>
#include <shared_mutex>
#include <condition_variable>
#include <thread>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <stdexcept>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <algorithm>
#include <functional>
#include <random>
#include <ctime>

// ==================== 系统常量定义 ====================

/**
 * @brief 默认缓存大小（字节）
 * 默认为100MB
 */
constexpr size_t DEFAULT_MAX_MEMORY = 100 * 1024 * 1024;

/**
 * @brief 默认最大条目数
 */
constexpr size_t DEFAULT_MAX_ENTRIES = 10000;

/**
 * @brief 默认过期时间（秒）
 * 0表示永不过期
 */
constexpr int64_t DEFAULT_TTL = 0;

/**
 * @brief 默认端口号
 */
constexpr uint16_t DEFAULT_PORT = 6379;

/**
 * @brief 默认集群心跳间隔（毫秒）
 */
constexpr int64_t DEFAULT_HEARTBEAT_INTERVAL = 3000;

/**
 * @brief 默认数据同步间隔（毫秒）
 */
constexpr int64_t DEFAULT_SYNC_INTERVAL = 5000;

/**
 * @brief 最大键长度（字节）
 */
constexpr size_t MAX_KEY_LENGTH = 256;

/**
 * @brief 最大值长度（字节）
 * 默认1MB
 */
constexpr size_t MAX_VALUE_LENGTH = 1024 * 1024;

// ==================== 状态码定义 ====================

/**
 * @brief 操作状态码枚举
 * 定义所有可能的操作返回状态
 */
enum class StatusCode {
    SUCCESS = 0,                    ///< 操作成功
    KEY_NOT_FOUND = 1,              ///< 键不存在
    KEY_EXISTS = 2,                 ///< 键已存在
    OUT_OF_MEMORY = 3,              ///< 内存不足
    EXPIRED = 4,                    ///< 数据已过期
    INVALID_ARGUMENT = 5,           ///< 无效参数
    PERMISSION_DENIED = 6,          ///< 权限不足
    NETWORK_ERROR = 7,              ///< 网络错误
    TIMEOUT = 8,                    ///< 超时
    SERIALIZATION_ERROR = 9,        ///< 序列化错误
    DESERIALIZATION_ERROR = 10,     ///< 反序列化错误
    FILE_ERROR = 11,                 ///< 文件操作错误
    CLUSTER_ERROR = 12,             ///< 集群错误
    NODE_NOT_FOUND = 13,            ///< 节点不存在
    UNKNOWN_ERROR = 99              ///< 未知错误
};

/**
 * @brief 权限级别枚举
 * 定义不同用户的访问权限级别
 */
enum class PermissionLevel {
    GUEST = 0,       ///< 访客：只读访问
    USER = 1,        ///< 普通用户：读写访问
    ADMIN = 2,       ///< 管理员：完全控制
    SUPER_ADMIN = 3  ///< 超级管理员：系统级权限
};

/**
 * @brief 缓存淘汰策略枚举
 */
enum class EvictionPolicy {
    LRU = 0,      ///< 最近最少使用
    LFU = 1,      ///< 最不经常使用
    FIFO = 2,     ///< 先进先出
    RANDOM = 3,   ///< 随机淘汰
    NONE = 4      ///< 不淘汰（内存满时拒绝写入）
};

/**
 * @brief 持久化模式枚举
 */
enum class PersistenceMode {
    RDB = 0,      ///< 快照模式
    AOF = 1,      ///< 追加文件模式
    BOTH = 2,     ///< 混合模式
    NONE = 3      ///< 不持久化
};

/**
 * @brief 节点状态枚举
 */
enum class NodeStatus {
    OFFLINE = 0,    ///< 离线
    ONLINE = 1,     ///< 在线
    SYNCING = 2,    ///< 同步中
    MAINTENANCE = 3 ///< 维护中
};

/**
 * @brief 节点类型枚举
 */
enum class NodeType {
    MASTER = 0,   ///< 主节点
    SLAVE = 1,    ///< 从节点
    SENTINEL = 2  ///< 哨兵节点
};

// ==================== 数据结构定义 ====================

/**
 * @brief 缓存条目结构
 * 存储单个键值对及其元数据
 */
struct CacheEntry {
    std::string key;                    ///< 键
    std::string value;                  ///< 值
    int64_t ttl;                        ///< 存活时间（秒），0表示永不过期
    int64_t created_at;                 ///< 创建时间戳（毫秒）
    int64_t last_accessed;              ///< 最后访问时间戳（毫秒）
    size_t access_count;                ///< 访问次数
    size_t size;                        ///< 条目大小（字节）
    
    /**
     * @brief 默认构造函数
     */
    CacheEntry() 
        : ttl(0), created_at(0), last_accessed(0), access_count(0), size(0) {}
    
    /**
     * @brief 构造函数
     * @param k 键
     * @param v 值
     * @param t 存活时间（秒）
     */
    CacheEntry(const std::string& k, const std::string& v, int64_t t = DEFAULT_TTL)
        : key(k), value(v), ttl(t), 
          created_at(get_current_timestamp_ms()),
          last_accessed(created_at),
          access_count(1),
          size(k.size() + v.size()) {}
    
    /**
     * @brief 检查条目是否过期
     * @return true 如果过期
     */
    bool is_expired() const {
        if (ttl <= 0) return false;
        return get_current_timestamp_ms() > (created_at + ttl * 1000);
    }
    
    /**
     * @brief 获取剩余存活时间（秒）
     * @return 剩余秒数，-1表示永不过期，-2表示已过期
     */
    int64_t get_remaining_ttl() const {
        if (ttl <= 0) return -1;
        int64_t remaining = (created_at + ttl * 1000 - get_current_timestamp_ms()) / 1000;
        return remaining > 0 ? remaining : -2;
    }
    
    /**
     * @brief 更新访问时间和次数
     */
    void on_access() {
        last_accessed = get_current_timestamp_ms();
        access_count++;
    }
    
    /**
     * @brief 获取当前时间戳（毫秒）
     * @return 自1970年以来的毫秒数
     */
    static int64_t get_current_timestamp_ms() {
        auto now = std::chrono::system_clock::now();
        auto duration = now.time_since_epoch();
        return std::chrono::duration_cast<std::chrono::milliseconds>(duration).count();
    }
    
    /**
     * @brief 获取当前时间戳（秒）
     * @return 自1970年以来的秒数
     */
    static int64_t get_current_timestamp_seconds() {
        return get_current_timestamp_ms() / 1000;
    }
};

/**
 * @brief 节点信息结构
 */
struct NodeInfo {
    std::string node_id;          ///< 节点唯一标识
    std::string host;             ///< 主机地址
    uint16_t port;                ///< 端口号
    NodeType type;                ///< 节点类型
    NodeStatus status;            ///< 节点状态
    int64_t last_heartbeat;       ///< 最后心跳时间
    size_t used_memory;           ///< 已使用内存
    size_t total_memory;          ///< 总内存
    size_t key_count;             ///< 键数量
    
    NodeInfo() 
        : port(0), type(NodeType::MASTER), status(NodeStatus::OFFLINE),
          last_heartbeat(0), used_memory(0), total_memory(0), key_count(0) {}
};

/**
 * @brief 统计信息结构
 */
struct Statistics {
    // 连接统计
    std::atomic<size_t> total_connections;        ///< 总连接数
    std::atomic<size_t> current_connections;      ///< 当前连接数
    
    // 命令统计
    std::atomic<size_t> total_commands;           ///< 总命令数
    std::atomic<size_t> get_commands;             ///< GET命令数
    std::atomic<size_t> set_commands;             ///< SET命令数
    std::atomic<size_t> del_commands;             ///< DEL命令数
    std::atomic<size_t> expired_keys;             ///< 已过期键数
    std::atomic<size_t> evicted_keys;             ///< 已淘汰键数
    
    // 命中统计
    std::atomic<size_t> keyspace_hits;            ///< 命中次数
    std::atomic<size_t> keyspace_misses;          ///< 未命中次数
    
    // 内存统计
    std::atomic<size_t> used_memory;              ///< 已使用内存
    std::atomic<size_t> peak_memory;              ///< 内存峰值
    
    // 时间统计
    int64_t start_time;                            ///< 启动时间
    std::atomic<int64_t> uptime;                  ///< 运行时间
    
    Statistics() 
        : total_connections(0), current_connections(0),
          total_commands(0), get_commands(0), set_commands(0), del_commands(0),
          expired_keys(0), evicted_keys(0),
          keyspace_hits(0), keyspace_misses(0),
          used_memory(0), peak_memory(0),
          start_time(CacheEntry::get_current_timestamp_seconds()),
          uptime(0) {}
    
    /**
     * @brief 获取命中率
     * @return 命中率（0.0 - 1.0）
     */
    double get_hit_rate() const {
        size_t total = keyspace_hits + keyspace_misses;
        if (total == 0) return 0.0;
        return static_cast<double>(keyspace_hits) / total;
    }
    
    /**
     * @brief 更新运行时间
     */
    void update_uptime() {
        uptime = CacheEntry::get_current_timestamp_seconds() - start_time;
    }
};

// ==================== 工具函数 ====================

/**
 * @brief 将状态码转换为字符串
 * @param code 状态码
 * @return 状态码字符串表示
 */
inline std::string status_to_string(StatusCode code) {
    switch (code) {
        case StatusCode::SUCCESS: return "SUCCESS";
        case StatusCode::KEY_NOT_FOUND: return "KEY_NOT_FOUND";
        case StatusCode::KEY_EXISTS: return "KEY_EXISTS";
        case StatusCode::OUT_OF_MEMORY: return "OUT_OF_MEMORY";
        case StatusCode::EXPIRED: return "EXPIRED";
        case StatusCode::INVALID_ARGUMENT: return "INVALID_ARGUMENT";
        case StatusCode::PERMISSION_DENIED: return "PERMISSION_DENIED";
        case StatusCode::NETWORK_ERROR: return "NETWORK_ERROR";
        case StatusCode::TIMEOUT: return "TIMEOUT";
        case StatusCode::SERIALIZATION_ERROR: return "SERIALIZATION_ERROR";
        case StatusCode::DESERIALIZATION_ERROR: return "DESERIALIZATION_ERROR";
        case StatusCode::FILE_ERROR: return "FILE_ERROR";
        case StatusCode::CLUSTER_ERROR: return "CLUSTER_ERROR";
        case StatusCode::NODE_NOT_FOUND: return "NODE_NOT_FOUND";
        default: return "UNKNOWN_ERROR";
    }
}

/**
 * @brief 生成唯一ID
 * @return 唯一ID字符串
 */
inline std::string generate_unique_id() {
    static std::atomic<uint64_t> counter(0);
    uint64_t timestamp = CacheEntry::get_current_timestamp_ms();
    uint64_t cnt = counter++;
    
    std::stringstream ss;
    ss << std::hex << timestamp << "-" << std::hex << cnt;
    return ss.str();
}

/**
 * @brief 计算字符串哈希值（用于一致性哈希）
 * @param str 输入字符串
 * @return 32位哈希值
 */
inline uint32_t hash_string(const std::string& str) {
    uint32_t hash = 5381;
    for (char c : str) {
        hash = ((hash << 5) + hash) + static_cast<uint32_t>(c);
    }
    return hash;
}

/**
 * @brief 字符串分割
 * @param s 输入字符串
 * @param delimiter 分隔符
 * @return 分割后的字符串列表
 */
inline std::vector<std::string> split_string(const std::string& s, char delimiter) {
    std::vector<std::string> tokens;
    std::string token;
    std::istringstream tokenStream(s);
    while (std::getline(tokenStream, token, delimiter)) {
        tokens.push_back(token);
    }
    return tokens;
}

/**
 * @brief 字符串修剪
 * @param s 输入字符串
 * @return 修剪后的字符串
 */
inline std::string trim_string(const std::string& s) {
    auto start = s.begin();
    while (start != s.end() && std::isspace(*start)) {
        start++;
    }
    
    auto end = s.end();
    do {
        end--;
    } while (std::distance(start, end) > 0 && std::isspace(*end));
    
    return std::string(start, end + 1);
}

/**
 * @brief Base64编码
 * @param input 输入数据
 * @return Base64编码字符串
 */
inline std::string base64_encode(const std::string& input) {
    static const std::string chars = 
        "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
        "abcdefghijklmnopqrstuvwxyz"
        "0123456789+/";
    
    std::string encoded;
    int i = 0;
    unsigned char array3[3];
    unsigned char array4[4];
    
    const unsigned char* bytes = reinterpret_cast<const unsigned char*>(input.data());
    size_t len = input.length();
    
    while (len--) {
        array3[i++] = *(bytes++);
        if (i == 3) {
            array4[0] = (array3[0] & 0xfc) >> 2;
            array4[1] = ((array3[0] & 0x03) << 4) + ((array3[1] & 0xf0) >> 4);
            array4[2] = ((array3[1] & 0x0f) << 2) + ((array3[2] & 0xc0) >> 6);
            array4[3] = array3[2] & 0x3f;
            
            for (i = 0; i < 4; i++) {
                encoded += chars[array4[i]];
            }
            i = 0;
        }
    }
    
    if (i) {
        for (int j = i; j < 3; j++) {
            array3[j] = '\0';
        }
        
        array4[0] = (array3[0] & 0xfc) >> 2;
        array4[1] = ((array3[0] & 0x03) << 4) + ((array3[1] & 0xf0) >> 4);
        array4[2] = ((array3[1] & 0x0f) << 2) + ((array3[2] & 0xc0) >> 6);
        
        for (int j = 0; j < i + 1; j++) {
            encoded += chars[array4[j]];
        }
        
        while (i++ < 3) {
            encoded += '=';
        }
    }
    
    return encoded;
}

/**
 * @brief 日志级别枚举
 */
enum class LogLevel {
    DEBUG = 0,
    INFO = 1,
    WARNING = 2,
    ERROR = 3,
    FATAL = 4
};

/**
 * @brief 简单日志器（单例模式）
 */
class Logger {
private:
    std::ofstream log_file;
    std::mutex mutex;
    LogLevel min_level;
    bool console_output;
    
    Logger() : min_level(LogLevel::INFO), console_output(true) {}
    
    std::string level_to_string(LogLevel level) {
        switch (level) {
            case LogLevel::DEBUG: return "DEBUG";
            case LogLevel::INFO: return "INFO";
            case LogLevel::WARNING: return "WARNING";
            case LogLevel::ERROR: return "ERROR";
            case LogLevel::FATAL: return "FATAL";
            default: return "UNKNOWN";
        }
    }
    
public:
    static Logger& get_instance() {
        static Logger instance;
        return instance;
    }
    
    void set_log_file(const std::string& filename) {
        std::lock_guard<std::mutex> lock(mutex);
        if (log_file.is_open()) {
            log_file.close();
        }
        log_file.open(filename, std::ios::app);
    }
    
    void set_min_level(LogLevel level) {
        std::lock_guard<std::mutex> lock(mutex);
        min_level = level;
    }
    
    void set_console_output(bool enabled) {
        std::lock_guard<std::mutex> lock(mutex);
        console_output = enabled;
    }
    
    void log(LogLevel level, const std::string& message, 
             const std::string& file = "", int line = 0) {
        if (level < min_level) return;
        
        std::lock_guard<std::mutex> lock(mutex);
        
        auto now = std::chrono::system_clock::now();
        std::time_t now_time = std::chrono::system_clock::to_time_t(now);
        
        std::stringstream ss;
        ss << "[" << std::put_time(std::localtime(&now_time), "%Y-%m-%d %H:%M:%S") << "] ";
        ss << "[" << level_to_string(level) << "] ";
        if (!file.empty()) {
            ss << "[" << file << ":" << line << "] ";
        }
        ss << message << std::endl;
        
        std::string log_entry = ss.str();
        
        if (console_output) {
            std::cout << log_entry;
        }
        
        if (log_file.is_open()) {
            log_file << log_entry;
            log_file.flush();
        }
    }
};

// 日志宏定义
#define LOG_DEBUG(msg) Logger::get_instance().log(LogLevel::DEBUG, msg, __FILE__, __LINE__)
#define LOG_INFO(msg) Logger::get_instance().log(LogLevel::INFO, msg, __FILE__, __LINE__)
#define LOG_WARNING(msg) Logger::get_instance().log(LogLevel::WARNING, msg, __FILE__, __LINE__)
#define LOG_ERROR(msg) Logger::get_instance().log(LogLevel::ERROR, msg, __FILE__, __LINE__)
#define LOG_FATAL(msg) Logger::get_instance().log(LogLevel::FATAL, msg, __FILE__, __LINE__)

#endif // DISTRIBUTED_CACHE_COMMON_H
