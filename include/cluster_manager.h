/**
 * @file cluster_manager.h
 * @brief 集群管理模块
 * @author Distributed Cache System
 * @date 2024
 * 
 * 本文件实现了集群管理功能：
 * - 节点发现和注册
 * - 一致性哈希分片
 * - 主从复制
 * - 故障检测和自动故障转移
 * - 数据同步
 */

#ifndef DISTRIBUTED_CACHE_CLUSTER_MANAGER_H
#define DISTRIBUTED_CACHE_CLUSTER_MANAGER_H

#include "common.h"
#include "network.h"

/**
 * @brief 哈希槽范围
 */
struct HashSlotRange {
    uint32_t start;       ///< 起始槽
    uint32_t end;         ///< 结束槽
    std::string node_id;  ///< 所属节点ID
    
    HashSlotRange() : start(0), end(0) {}
    HashSlotRange(uint32_t s, uint32_t e, const std::string& id)
        : start(s), end(e), node_id(id) {}
    
    bool contains(uint32_t slot) const {
        return slot >= start && slot <= end;
    }
};

/**
 * @brief 集群节点信息（扩展）
 */
struct ClusterNode : public NodeInfo {
    std::vector<HashSlotRange> slots;          ///< 负责的哈希槽
    std::string master_id;                      ///< 主节点ID（如果是从节点）
    std::vector<std::string> slave_ids;         ///< 从节点ID列表
    
    std::string ping_sent;                      ///< 最后发送PING时间
    std::string pong_received;                  ///< 最后收到PONG时间
    
    bool is_myself;                              ///< 是否是当前节点
    
    ClusterNode() : master_id(""), is_myself(false) {}
};

/**
 * @brief 一致性哈希环
 */
class ConsistentHashRing {
private:
    static constexpr uint32_t VIRTUAL_NODES = 150;  ///< 每个物理节点的虚拟节点数
    
    struct VirtualNode {
        uint32_t hash;
        std::string node_id;
        
        VirtualNode(uint32_t h, const std::string& id) : hash(h), node_id(id) {}
        
        bool operator<(const VirtualNode& other) const {
            return hash < other.hash;
        }
    };
    
    std::vector<VirtualNode> ring_;              ///< 哈希环
    std::unordered_map<std::string, std::vector<uint32_t>> node_virtual_hashes_;  ///< 节点到虚拟节点哈希的映射
    mutable std::mutex mutex_;                    ///< 互斥锁
    
public:
    ConsistentHashRing() = default;
    ~ConsistentHashRing() = default;
    
    /**
     * @brief 添加节点
     * @param node_id 节点ID
     */
    void add_node(const std::string& node_id);
    
    /**
     * @brief 移除节点
     * @param node_id 节点ID
     */
    void remove_node(const std::string& node_id);
    
    /**
     * @brief 获取键对应的节点
     * @param key 键
     * @return 节点ID
     */
    std::string get_node(const std::string& key);
    
    /**
     * @brief 获取哈希槽
     * @param key 键
     * @return 哈希槽号（0-16383）
     */
    static uint32_t get_slot(const std::string& key);
    
    /**
     * @brief 获取所有节点
     * @return 节点ID列表
     */
    std::vector<std::string> get_all_nodes() const;
    
    /**
     * @brief 检查是否为空
     */
    bool empty() const { return ring_.empty(); }
    
    /**
     * @brief 清空
     */
    void clear();
};

/**
 * @brief 集群管理器
 * 
 * 管理集群中的所有节点和数据分片
 */
class ClusterManager {
private:
    std::string node_id_;                        ///< 当前节点ID
    std::string host_;                           ///< 当前节点地址
    uint16_t port_;                              ///< 当前节点端口
    NodeType type_;                              ///< 当前节点类型
    
    std::unordered_map<std::string, ClusterNode> nodes_;  ///< 所有节点信息
    mutable std::shared_mutex nodes_mutex_;                 ///< 节点列表锁
    
    ConsistentHashRing hash_ring_;              ///< 一致性哈希环
    
    // 后台线程
    std::unique_ptr<std::thread> heartbeat_thread_;   ///< 心跳线程
    std::unique_ptr<std::thread> sync_thread_;        ///< 同步线程
    std::atomic<bool> running_;                        ///< 是否运行中
    
    // 配置
    int64_t heartbeat_interval_ms_;              ///< 心跳间隔
    int64_t node_timeout_ms_;                     ///< 节点超时时间
    int64_t sync_interval_ms_;                    ///< 同步间隔
    
    // 统计
    std::atomic<size_t> total_heartbeats_sent_;  ///< 发送的心跳数
    std::atomic<size_t> total_heartbeats_received_;  ///< 收到的心跳数
    std::atomic<size_t> sync_operations_;         ///< 同步操作数
    std::atomic<size_t> failed_nodes_detected_;   ///< 检测到的故障节点数
    
    // 私有方法
    void heartbeat_loop();
    void sync_loop();
    void check_node_timeouts();
    StatusCode sync_with_node(const std::string& node_id);
    StatusCode replicate_to_slave(const std::string& slave_id, const std::string& key,
                                   const std::string& value, int64_t ttl);
    
public:
    /**
     * @brief 构造函数
     * @param host 节点地址
     * @param port 节点端口
     * @param type 节点类型
     */
    ClusterManager(const std::string& host = "127.0.0.1",
                   uint16_t port = DEFAULT_PORT,
                   NodeType type = NodeType::MASTER);
    
    /**
     * @brief 析构函数
     */
    ~ClusterManager();
    
    // ==================== 节点管理 ====================
    
    /**
     * @brief 获取当前节点ID
     */
    std::string get_node_id() const { return node_id_; }
    
    /**
     * @brief 添加节点到集群
     * @param node_id 节点ID
     * @param host 节点地址
     * @param port 节点端口
     * @param type 节点类型
     * @return 操作状态码
     */
    StatusCode add_node(const std::string& node_id, const std::string& host,
                        uint16_t port, NodeType type = NodeType::MASTER);
    
    /**
     * @brief 从集群移除节点
     * @param node_id 节点ID
     * @return 操作状态码
     */
    StatusCode remove_node(const std::string& node_id);
    
    /**
     * @brief 与另一个节点握手（加入集群）
     * @param host 目标节点地址
     * @param port 目标节点端口
     * @return 操作状态码
     */
    StatusCode cluster_meet(const std::string& host, uint16_t port);
    
    /**
     * @brief 获取节点信息
     * @param node_id 节点ID
     * @param node 输出节点信息
     * @return 操作状态码
     */
    StatusCode get_node_info(const std::string& node_id, ClusterNode& node);
    
    /**
     * @brief 获取所有节点ID
     * @return 节点ID列表
     */
    std::vector<std::string> get_all_node_ids();
    
    /**
     * @brief 获取在线节点
     * @return 在线节点ID列表
     */
    std::vector<std::string> get_online_nodes();
    
    // ==================== 主从复制 ====================
    
    /**
     * @brief 设置主节点（将当前节点设为从节点）
     * @param master_id 主节点ID
     * @return 操作状态码
     */
    StatusCode replicate_to(const std::string& master_id);
    
    /**
     * @brief 添加从节点
     * @param slave_id 从节点ID
     * @return 操作状态码
     */
    StatusCode add_slave(const std::string& slave_id);
    
    /**
     * @brief 移除从节点
     * @param slave_id 从节点ID
     * @return 操作状态码
     */
    StatusCode remove_slave(const std::string& slave_id);
    
    /**
     * @brief 获取主节点ID
     * @return 主节点ID，如果是主节点则返回空
     */
    std::string get_master_id() const;
    
    /**
     * @brief 获取从节点ID列表
     * @return 从节点ID列表
     */
    std::vector<std::string> get_slave_ids();
    
    // ==================== 数据分片 ====================
    
    /**
     * @brief 获取键对应的节点
     * @param key 键
     * @return 节点ID
     */
    std::string get_node_for_key(const std::string& key);
    
    /**
     * @brief 检查键是否由当前节点负责
     * @param key 键
     * @return true 如果是
     */
    bool is_key_local(const std::string& key);
    
    /**
     * @brief 分配哈希槽给节点
     * @param node_id 节点ID
     * @param start 起始槽
     * @param end 结束槽
     * @return 操作状态码
     */
    StatusCode assign_slots(const std::string& node_id, uint32_t start, uint32_t end);
    
    /**
     * @brief 获取当前节点负责的槽
     * @return 槽范围列表
     */
    std::vector<HashSlotRange> get_my_slots();
    
    /**
     * @brief 自动分配槽（初始化集群时使用）
     * @return 操作状态码
     */
    StatusCode auto_assign_slots();
    
    // ==================== 数据同步 ====================
    
    /**
     * @brief 同步数据到从节点
     * @param key 键
     * @param value 值
     * @param ttl TTL
     * @return 同步的从节点数量
     */
    size_t sync_to_slaves(const std::string& key, const std::string& value, int64_t ttl);
    
    /**
     * @brief 从主节点同步所有数据
     * @return 操作状态码
     */
    StatusCode full_sync_from_master();
    
    /**
     * @brief 部分同步
     * @param offset 偏移量
     * @return 操作状态码
     */
    StatusCode partial_sync(int64_t offset);
    
    // ==================== 集群状态 ====================
    
    /**
     * @brief 更新节点状态
     * @param node_id 节点ID
     * @param status 新状态
     */
    void update_node_status(const std::string& node_id, NodeStatus status);
    
    /**
     * @brief 更新节点心跳
     * @param node_id 节点ID
     */
    void update_node_heartbeat(const std::string& node_id);
    
    /**
     * @brief 获取集群状态
     * @return 集群状态字符串
     */
    std::string get_cluster_status();
    
    /**
     * @brief 获取集群信息
     * @return 集群信息映射
     */
    std::unordered_map<std::string, std::string> get_cluster_info();
    
    // ==================== 线程控制 ====================
    
    /**
     * @brief 启动集群管理器
     */
    void start();
    
    /**
     * @brief 停止集群管理器
     */
    void stop();
    
    /**
     * @brief 检查是否正在运行
     */
    bool is_running() const { return running_; }
    
    // ==================== 配置 ====================
    
    /**
     * @brief 设置心跳间隔
     * @param ms 毫秒
     */
    void set_heartbeat_interval(int64_t ms) { heartbeat_interval_ms_ = ms; }
    
    /**
     * @brief 设置节点超时时间
     * @param ms 毫秒
     */
    void set_node_timeout(int64_t ms) { node_timeout_ms_ = ms; }
    
    /**
     * @brief 设置同步间隔
     * @param ms 毫秒
     */
    void set_sync_interval(int64_t ms) { sync_interval_ms_ = ms; }
    
    // ==================== 统计 ====================
    
    /**
     * @brief 获取统计信息
     * @return 统计信息字符串
     */
    std::string get_stats() const;
};

/**
 * @brief 迁移管理器
 * 
 * 管理节点间的数据迁移
 */
class MigrationManager {
private:
    ClusterManager* cluster_manager_;           ///< 集群管理器指针
    
    std::atomic<bool> migrating_;                ///< 是否正在迁移
    std::string source_node_id_;                 ///< 源节点
    std::string target_node_id_;                 ///< 目标节点
    std::vector<HashSlotRange> migrating_slots_; ///< 正在迁移的槽
    
    size_t migrated_keys_;                        ///< 已迁移的键数
    size_t total_keys_to_migrate_;               ///< 总键数
    
public:
    MigrationManager(ClusterManager* cm);
    ~MigrationManager() = default;
    
    /**
     * @brief 开始迁移槽
     * @param source 源节点ID
     * @param target 目标节点ID
     * @param slots 要迁移的槽
     * @return 操作状态码
     */
    StatusCode start_migration(const std::string& source, const std::string& target,
                                const std::vector<HashSlotRange>& slots);
    
    /**
     * @brief 执行迁移
     * @return 迁移的键数
     */
    size_t execute_migration();
    
    /**
     * @brief 取消迁移
     */
    void cancel_migration();
    
    /**
     * @brief 检查是否正在迁移
     */
    bool is_migrating() const { return migrating_; }
    
    /**
     * @brief 获取迁移进度
     * @return 进度百分比（0.0 - 100.0）
     */
    double get_progress() const;
};

#endif // DISTRIBUTED_CACHE_CLUSTER_MANAGER_H
