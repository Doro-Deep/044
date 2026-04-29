# 分布式缓存系统架构设计文档

## 1. 系统概述

本项目是一个完整的分布式缓存系统实现，使用C++语言开发。系统提供了类似Redis的功能，包括键值对存储、缓存过期淘汰、内存管理、并发安全访问、缓存预热、数据持久化、集群节点通信、状态监控等功能。

### 1.1 主要特性

- **键值对存储**：支持SET、GET、DEL、EXISTS等基本操作
- **缓存淘汰策略**：支持LRU（最近最少使用）和LFU（最不经常使用）
- **缓存过期**：支持TTL（Time To Live）过期机制
- **并发安全**：使用读写锁实现多线程安全访问
- **分段缓存**：支持分段锁机制，提高并发性能
- **数据持久化**：支持RDB快照和AOF追加文件两种方式
- **缓存预热**：支持从RDB、AOF、CSV等文件加载数据
- **集群模式**：支持主从复制、节点发现、一致性哈希分片
- **权限管理**：四级权限分级（GUEST/USER/ADMIN/SUPER_ADMIN）
- **状态监控**：支持性能指标收集、慢查询日志、健康检查

### 1.2 技术栈

- **语言**：C++17
- **构建工具**：CMake 3.15+
- **线程库**：C++标准库线程
- **网络**：原生Socket（Windows: Winsock2, Linux: POSIX）

---

## 2. 系统架构

### 2.1 整体架构图

```
                    +------------------+
                    |   客户端应用      |
                    +--------+---------+
                             |
                             v
                    +------------------+
                    |   网络层         |
                    |  (TCPServer)     |
                    +--------+---------+
                             |
                             v
    +--------------+-----------+-------------+
    |              |           |             |
    v              v           v             v
+---------+  +----------+  +---------+  +-----------+
| 命令处理 |  | 权限管理  |  | 监控层  |  | 集群管理  |
|  层     |  |          |  |         |  |          |
+----+----+  +----------+  +---------+  +-----+-----+
     |                                              |
     v                                              v
+----------------+                       +------------------+
|   缓存服务层    |                       |   数据持久化层    |
| (CacheServer)  |                       | (PersistenceMgr) |
+-------+--------+                       +--------+---------+
        |                                         |
        v                                         v
+------------------+                  +----------------------+
|   线程安全缓存    |                  |  RDB快照 | AOF追加   |
| (ThreadSafeCache)|                  +----------------------+
+--------+---------+
         |
         v
+--------+---------+
|   核心缓存层      |
|  LRU | LFU | FIFO |
+------------------+
```

### 2.2 模块划分

| 模块 | 头文件 | 源文件 | 主要功能 |
|------|--------|--------|----------|
| 公共定义 | common.h | - | 常量、枚举、数据结构、工具函数 |
| 缓存接口 | cache_interface.h | - | 接口定义、观察者模式 |
| LRU缓存 | lru_cache.h | lru_cache.cpp | 最近最少使用淘汰策略 |
| LFU缓存 | lfu_cache.h | lfu_cache.cpp | 最不经常使用淘汰策略 |
| 线程安全 | thread_safe_cache.h | thread_safe_cache.cpp | 读写锁、分段锁 |
| 持久化 | persistence.h | persistence.cpp | RDB/AOF持久化、缓存预热 |
| 权限管理 | auth_manager.h | auth_manager.cpp | 用户认证、权限控制 |
| 网络通信 | network.h | network.cpp | TCP服务器/客户端、协议解析 |
| 集群管理 | cluster_manager.h | cluster_manager.cpp | 节点管理、一致性哈希 |
| 监控模块 | monitor.h | monitor.cpp | 性能指标、慢查询、健康检查 |
| 配置管理 | config.h | config.cpp | 配置文件解析、运行时配置 |
| 服务器 | cache_server.h | cache_server.cpp | 命令处理、服务整合 |
| 主程序 | - | main.cpp | 程序入口、参数解析 |

---

## 3. 核心模块详细设计

### 3.1 公共定义模块 (common.h)

#### 3.1.1 主要数据结构

**状态码枚举**
```cpp
enum class StatusCode {
    SUCCESS = 0,           // 操作成功
    KEY_NOT_FOUND = 1,     // 键不存在
    KEY_EXISTS = 2,        // 键已存在
    OUT_OF_MEMORY = 3,     // 内存不足
    EXPIRED = 4,           // 数据已过期
    INVALID_ARGUMENT = 5,  // 无效参数
    PERMISSION_DENIED = 6, // 权限不足
    NETWORK_ERROR = 7,     // 网络错误
    // ...
};
```

**权限级别枚举**
```cpp
enum class PermissionLevel {
    GUEST = 0,       // 访客：只读访问
    USER = 1,        // 普通用户：读写访问
    ADMIN = 2,       // 管理员：完全控制
    SUPER_ADMIN = 3  // 超级管理员：系统级权限
};
```

**缓存条目结构**
```cpp
struct CacheEntry {
    std::string key;                    // 键
    std::string value;                  // 值
    int64_t ttl;                        // 存活时间（秒）
    int64_t created_at;                 // 创建时间戳（毫秒）
    int64_t last_accessed;              // 最后访问时间戳（毫秒）
    size_t access_count;                // 访问次数
    size_t size;                        // 条目大小（字节）
    
    bool is_expired() const;            // 检查是否过期
    int64_t get_remaining_ttl() const;  // 获取剩余存活时间
    void on_access();                    // 更新访问时间
};
```

#### 3.1.2 工具函数

- `hash_string()`：字符串哈希函数（用于一致性哈希）
- `generate_unique_id()`：生成唯一ID
- `split_string()`：字符串分割
- `trim_string()`：字符串修剪
- `base64_encode()`：Base64编码
- 日志宏：`LOG_DEBUG`, `LOG_INFO`, `LOG_WARNING`, `LOG_ERROR`, `LOG_FATAL`

---

### 3.2 缓存接口模块 (cache_interface.h)

#### 3.2.1 接口设计

**CacheInterface 抽象类**
```cpp
class CacheInterface {
public:
    // 基本操作
    virtual StatusCode set(const std::string& key, const std::string& value, 
                           int64_t ttl = DEFAULT_TTL) = 0;
    virtual StatusCode get(const std::string& key, std::string& value) = 0;
    virtual StatusCode del(const std::string& key) = 0;
    virtual bool exists(const std::string& key) = 0;
    
    // 批量操作
    virtual size_t mset(const std::unordered_map<std::string, std::string>& key_values,
                        int64_t ttl = DEFAULT_TTL) = 0;
    virtual size_t mget(const std::vector<std::string>& keys,
                        std::unordered_map<std::string, std::string>& values) = 0;
    
    // TTL操作
    virtual StatusCode expire(const std::string& key, int64_t ttl) = 0;
    virtual int64_t ttl(const std::string& key) = 0;
    virtual StatusCode persist(const std::string& key) = 0;
    
    // 统计操作
    virtual std::vector<std::string> keys(const std::string& pattern = "*") = 0;
    virtual size_t count() = 0;
    virtual void flush() = 0;
    
    // 内存管理
    virtual size_t get_used_memory() = 0;
    virtual size_t get_max_memory() = 0;
    virtual void set_max_memory(size_t max_memory) = 0;
    virtual size_t cleanup_expired() = 0;
    
    // 观察者模式
    virtual void add_observer(CacheObserver* observer) = 0;
    virtual void remove_observer(CacheObserver* observer) = 0;
    virtual void notify_observers(const CacheEvent& event) = 0;
};
```

#### 3.2.2 观察者模式

系统使用观察者模式实现事件通知机制，主要用于：

- 持久化监听：监听SET/DEL事件，写入AOF文件
- 集群同步：监听写操作，同步到从节点
- 统计更新：更新操作统计

**CacheEvent 事件结构**
```cpp
enum class CacheEventType {
    SET,          // 设置键值对
    GET,          // 获取键值对
    DEL,          // 删除键值对
    EXPIRE,       // 键过期
    EVICT,        // 键淘汰
    FLUSH,        // 清空缓存
    PERSIST,      // 持久化事件
    RESTORE       // 恢复事件
};

struct CacheEvent {
    CacheEventType type;           // 事件类型
    std::string key;               // 相关键
    std::string old_value;         // 旧值
    std::string new_value;         // 新值
    int64_t timestamp;             // 时间戳
};
```

---

### 3.3 LRU缓存模块 (lru_cache.h/cpp)

#### 3.3.1 实现原理

LRU (Least Recently Used) 最近最少使用淘汰策略：

- 使用**双向链表**维护访问顺序
- 使用**哈希表**实现O(1)时间复杂度的访问
- 当缓存满时，淘汰**链表尾部**（最久未使用）的条目

#### 3.3.2 数据结构

```cpp
class LRUCache {
private:
    // 双向链表节点
    struct ListNode {
        std::string key;
        CacheEntry entry;
        ListNode* prev;
        ListNode* next;
    };
    
    size_t max_memory_;                  // 最大内存限制
    size_t used_memory_;                 // 已使用内存
    size_t max_entries_;                 // 最大条目数
    
    std::unordered_map<std::string, ListNode*> cache_map_;  // 哈希表
    ListNode* head_;                     // 链表头（最近使用）
    ListNode* tail_;                     // 链表尾（最久未使用）
    
    // 统计信息
    size_t hits_;                        // 命中次数
    size_t misses_;                      // 未命中次数
    size_t evicted_count_;               // 已淘汰数量
    size_t expired_count_;               // 已过期数量
    size_t total_operations_;            // 总操作数
    
    // 观察者列表
    std::vector<CacheObserver*> observers_;
    
    // 核心操作
    void move_to_head(ListNode* node);   // 移动到头部（最近使用）
    void remove_node(ListNode* node);    // 移除节点
    void add_to_head(ListNode* node);    // 添加到头部
    ListNode* remove_tail();              // 移除尾部（淘汰）
    bool evict_if_needed(size_t required_size);  // 淘汰检查
};
```

#### 3.3.3 操作流程

**SET操作流程**
```
1. 检查键是否已存在
   ├── 存在：更新值，移动到链表头部
   └── 不存在：
       ├── 检查是否需要淘汰
       │   └── 需要淘汰：移除链表尾部节点
       ├── 创建新节点
       ├── 添加到链表头部
       └── 插入哈希表
2. 通知观察者
```

**GET操作流程**
```
1. 从哈希表查找键
   └── 不存在：返回KEY_NOT_FOUND
2. 检查是否过期
   └── 过期：移除节点，返回EXPIRED
3. 移动节点到链表头部
4. 通知观察者
5. 返回SUCCESS
```

---

### 3.4 LFU缓存模块 (lfu_cache.h/cpp)

#### 3.4.1 实现原理

LFU (Least Frequently Used) 最不经常使用淘汰策略：

- 维护每个条目的**访问频率**
- 使用**频率桶**（Frequency Bucket）结构
- 每个频率对应一个条目列表
- 当缓存满时，淘汰**频率最低**的条目
- 如果频率相同，淘汰**最早**的条目

#### 3.4.2 数据结构

```cpp
class LFUCache {
private:
    // 频率节点
    struct FreqNode {
        size_t frequency;
        std::list<std::string> keys;  // 该频率下的键列表
        FreqNode* prev;
        FreqNode* next;
    };
    
    // 键信息
    struct KeyInfo {
        CacheEntry entry;
        FreqNode* freq_node;
        std::list<std::string>::iterator key_iter;
    };
    
    size_t max_memory_;                  // 最大内存限制
    size_t used_memory_;                 // 已使用内存
    size_t max_entries_;                 // 最大条目数
    
    std::unordered_map<std::string, KeyInfo> cache_map_;  // 键到信息的映射
    FreqNode* head_;                     // 频率链表头（最小频率）
    
    // 统计信息（同LRU）
    // ...
    
    // 核心操作
    FreqNode* get_or_create_freq_node(size_t freq);  // 获取或创建频率节点
    void remove_freq_node_if_empty(FreqNode* node);  // 移除空频率节点
    void increment_frequency(const std::string& key); // 增加访问频率
    void add_new_entry(const std::string& key, const CacheEntry& entry);  // 添加新条目
    std::string select_eviction_candidate();  // 选择淘汰候选
};
```

#### 3.4.3 操作流程

**GET操作（访问频率递增）**
```
1. 从缓存映射查找键
2. 获取当前频率节点
3. 从当前频率节点的列表中移除键
4. 如果频率节点为空，删除该节点
5. 获取或创建频率+1的节点
6. 将键添加到新频率节点的列表
7. 更新键的频率节点引用
```

**淘汰策略**
```
1. 找到频率最低的节点（链表头）
2. 从该频率节点的列表中选择最早的条目
3. 移除该条目
4. 如果频率节点为空，删除该节点
```

---

### 3.5 线程安全模块 (thread_safe_cache.h/cpp)

#### 3.5.1 实现原理

使用**装饰器模式**为缓存添加线程安全功能：

- **读写锁**（shared_mutex）：支持多读者单写者
- **共享锁**（shared_lock）：读操作使用
- **独占锁**（unique_lock）：写操作使用
- **后台线程**：定期清理过期条目

#### 3.5.2 数据结构

```cpp
class ThreadSafeCache {
private:
    std::unique_ptr<CacheInterface> cache_;         // 底层缓存实现
    CacheStatsInterface* stats_;                      // 统计接口指针
    
    mutable std::shared_mutex mutex_;                 // 读写锁
    
    // 后台线程相关
    std::unique_ptr<std::thread> cleanup_thread_;     // 过期清理线程
    std::atomic<bool> running_;                       // 是否运行中
    int64_t cleanup_interval_ms_;                     // 清理间隔
    std::condition_variable_any cv_;                  // 条件变量
    
    // 并发统计
    std::atomic<size_t> concurrent_reads_;           // 当前并发读
    std::atomic<size_t> concurrent_writes_;          // 当前并发写
    std::atomic<size_t> total_concurrent_reads_;     // 总并发读
    std::atomic<size_t> total_concurrent_writes_;    // 总并发写
    
    void cleanup_loop();  // 后台清理循环
};
```

#### 3.5.3 分段缓存 (ShardedCache)

为进一步提高并发性能，实现了分段缓存：

- 将缓存分成多个**段**（Segment）
- 每个段有独立的锁
- 不同段的操作可以完全并发执行
- 使用**一致性哈希**决定键属于哪个段

```cpp
class ShardedCache {
private:
    size_t shard_count_;                              // 段数量
    std::vector<std::unique_ptr<ThreadSafeCache>> shards_;  // 段列表
    
    // 计算键对应的段索引
    size_t get_shard_index(const std::string& key) const {
        uint32_t hash = hash_string(key);
        return hash % shard_count_;
    }
};
```

#### 3.5.4 锁策略对比

| 策略 | 读并发 | 写并发 | 实现复杂度 | 适用场景 |
|------|--------|--------|------------|----------|
| 读写锁 | 高（多读者） | 低（单写者） | 低 | 读多写少 |
| 分段锁 | 高 | 中（不同段可并发） | 中 | 通用场景 |
| 细粒度锁 | 高 | 高 | 高 | 写密集场景 |

---

### 3.6 持久化模块 (persistence.h/cpp)

#### 3.6.1 持久化模式

系统支持两种持久化模式：

| 模式 | 说明 | 优点 | 缺点 |
|------|------|------|------|
| **RDB** | 快照模式：定时保存全量数据 | 恢复快、文件小 | 可能丢失最近数据 |
| **AOF** | 追加模式：记录每条写命令 | 数据安全、不易丢失 | 文件大、恢复慢 |
| **BOTH** | 混合模式：同时使用 | 安全+快速 | 实现复杂 |
| **NONE** | 不持久化 | 性能最高 | 数据易失 |

#### 3.6.2 RDB持久化

**RDB文件格式**
```
+----------------+
|  魔数头        |  "DCACHE_RDB_v1.0\n"
+----------------+
|  条目1长度     |  4字节
+----------------+
|  条目1数据     |  key:value:ttl:...
+----------------+
|  条目2长度     |  4字节
+----------------+
|  条目2数据     |  ...
+----------------+
|     ...        |
+----------------+
```

**RDB操作流程**
```
保存流程：
1. 遍历所有缓存条目
2. 序列化每个条目
3. 写入文件（长度前缀 + 数据）
4. 更新保存时间戳

加载流程：
1. 验证文件魔数
2. 循环读取：
   ├── 读取条目长度
   ├── 读取条目数据
   ├── 反序列化
   └── 插入缓存
```

#### 3.6.3 AOF持久化

**AOF同步策略**
```cpp
enum class SyncPolicy {
    ALWAYS,    // 每次写入都同步（最安全，最慢）
    EVERYSEC,  // 每秒同步一次（默认，平衡）
    NO         // 由操作系统决定（最快，最不安全）
};
```

**AOF重写（BGREWRITEAOF）**

AOF文件会不断增长，需要定期重写：

```
重写流程：
1. 遍历当前缓存所有有效条目
2. 为每个条目生成SET命令
3. 写入临时文件
4. 替换原AOF文件
```

#### 3.6.4 缓存预热

支持从多种数据源预热缓存：

```cpp
class CacheWarmer {
public:
    // 从RDB文件预热
    size_t warm_from_rdb(const std::string& filename);
    
    // 从AOF文件预热
    size_t warm_from_aof(const std::string& filename);
    
    // 从键值对映射预热
    size_t warm_from_map(const std::unordered_map<std::string, std::string>& data,
                         int64_t ttl = DEFAULT_TTL);
    
    // 从CSV文件预热
    // 格式：key,value[,ttl]
    size_t warm_from_csv(const std::string& filename, int64_t default_ttl = DEFAULT_TTL);
    
    // 生成测试数据
    size_t generate_test_data(size_t count, size_t value_size = 100, int64_t ttl = DEFAULT_TTL);
};
```

---

### 3.7 权限管理模块 (auth_manager.h/cpp)

#### 3.7.1 权限分级

系统实现四级权限管理：

| 级别 | 值 | 权限说明 | 允许操作 |
|------|---|----------|----------|
| **GUEST** | 0 | 访客 | 只读操作（GET, EXISTS, TTL, KEYS） |
| **USER** | 1 | 普通用户 | 读写操作（SET, DEL, 批量操作） |
| **ADMIN** | 2 | 管理员 | 管理操作（CONFIG, SHUTDOWN, 持久化） |
| **SUPER_ADMIN** | 3 | 超级管理员 | 所有系统级权限 |

#### 3.7.2 操作类型映射

```cpp
enum class OperationType {
    READ,           // 读取操作
    WRITE,          // 写入操作
    DELETE,         // 删除操作
    ADMIN,          // 管理操作
    MONITOR,        // 监控操作
    PERSISTENCE     // 持久化操作
};
```

**命令-权限映射表**
| 命令 | 操作类型 | 最低权限 |
|------|----------|----------|
| GET, MGET, EXISTS, TTL, KEYS | READ | GUEST |
| SET, MSET, EXPIRE, PERSIST | WRITE | USER |
| DEL, FLUSHDB, FLUSHALL | DELETE | USER |
| CONFIG, SHUTDOWN, CLIENT | ADMIN | ADMIN |
| SAVE, BGSAVE, BGREWRITEAOF | PERSISTENCE | ADMIN |
| INFO, TIME, ECHO | MONITOR | USER |

#### 3.7.3 会话管理

```cpp
struct SessionInfo {
    std::string session_id;              // 会话ID
    std::string username;                // 关联的用户名
    int64_t created_at;                  // 创建时间
    int64_t expiry;                      // 过期时间
    std::string client_ip;               // 客户端IP
    std::string client_info;             // 客户端信息
};
```

**会话流程**
```
登录流程：
1. 验证用户名密码
2. 生成唯一会话ID
3. 设置过期时间
4. 返回会话ID

验证流程：
1. 检查会话是否存在
2. 检查是否过期
3. 检查用户是否激活
4. 刷新会话过期时间

登出流程：
1. 清除会话
2. 清除用户关联
```

#### 3.7.4 默认用户

系统默认创建两个用户：

| 用户名 | 密码 | 权限级别 | 说明 |
|--------|------|----------|------|
| admin | admin123 | ADMIN | 管理员用户 |
| guest | guest | GUEST | 只读访客 |

---

### 3.8 网络通信模块 (network.h/cpp)

#### 3.8.1 协议设计

系统使用类似Redis的RESP协议：

| 类型 | 前缀 | 示例 |
|------|------|------|
| 简单字符串 | + | `+OK\r\n` |
| 错误 | - | `-ERR message\r\n` |
| 整数 | : | `:100\r\n` |
| 批量字符串 | $ | `$5\r\nhello\r\n` |
| 空值 | $ | `$-1\r\n` |
| 数组 | * | `*2\r\n$5\r\nhello\r\n$5\r\nworld\r\n` |

#### 3.8.2 TCP服务器

```cpp
class TCPServer {
private:
    SocketType server_socket_;             // 服务器套接字
    std::string host_;                      // 监听地址
    uint16_t port_;                         // 监听端口
    
    std::atomic<bool> running_;             // 是否运行中
    std::unique_ptr<std::thread> accept_thread_;  // 接受连接线程
    
    std::unordered_map<std::string, std::shared_ptr<ClientConnection>> clients_;
    mutable std::shared_mutex clients_mutex_;
    
    size_t max_connections_;               // 最大连接数
    
    void accept_loop();  // 接受连接循环
};
```

#### 3.8.3 客户端连接

```cpp
struct ClientConnection {
    SocketType socket;                    // 套接字
    std::string client_id;                // 客户端ID
    std::string host;                      // 客户端地址
    uint16_t port;                         // 客户端端口
    
    std::string username;                  // 用户名
    std::string session_id;                // 会话ID
    PermissionLevel permission_level;      // 权限级别
    
    std::string read_buffer;               // 读缓冲区
    std::string write_buffer;              // 写缓冲区
    
    int64_t connected_at;                  // 连接时间
    int64_t last_activity;                 // 最后活动时间
    size_t commands_processed;             // 处理的命令数
    
    bool is_authenticated;                 // 是否已认证
    bool is_monitor;                       // 是否在监控模式
};
```

---

### 3.9 集群管理模块 (cluster_manager.h/cpp)

#### 3.9.1 集群架构

```
                    +------------------+
                    |   客户端         |
                    +--------+---------+
                             |
                             v
                    +------------------+
                    |  一致性哈希路由   |
                    +--------+---------+
                             |
            +----------------+----------------+
            |                |                |
            v                v                v
    +--------------+  +--------------+  +--------------+
    |   Master A   |  |   Master B   |  |   Master C   |
    |  (Slot 0-5461)|  | (Slot 5462-10922)|  |(Slot 10923-16383)|
    +------+-------+  +------+-------+  +------+-------+
           |                 |                 |
           v                 v                 v
    +--------------+  +--------------+  +--------------+
    |   Slave A1   |  |   Slave B1   |  |   Slave C1   |
    +--------------+  +--------------+  +--------------+
```

#### 3.9.2 一致性哈希

系统使用一致性哈希实现数据分片：

- 哈希槽总数：16384
- 每个Master节点负责一部分哈希槽
- 使用虚拟节点提高分布均匀性

```cpp
class ConsistentHashRing {
private:
    static constexpr uint32_t VIRTUAL_NODES = 150;  // 每个物理节点的虚拟节点数
    
    struct VirtualNode {
        uint32_t hash;
        std::string node_id;
    };
    
    std::vector<VirtualNode> ring_;              // 哈希环
    std::unordered_map<std::string, std::vector<uint32_t>> node_virtual_hashes_;
    
public:
    // 添加节点
    void add_node(const std::string& node_id);
    
    // 移除节点
    void remove_node(const std::string& node_id);
    
    // 获取键对应的节点
    std::string get_node(const std::string& key);
    
    // 计算哈希槽
    static uint32_t get_slot(const std::string& key);
};
```

**哈希槽计算**
```cpp
uint32_t ConsistentHashRing::get_slot(const std::string& key) {
    uint32_t hash = hash_string(key);
    return hash % 16384;
}
```

#### 3.9.3 节点状态

```cpp
enum class NodeStatus {
    OFFLINE = 0,    // 离线
    ONLINE = 1,     // 在线
    SYNCING = 2,    // 同步中
    MAINTENANCE = 3 // 维护中
};

enum class NodeType {
    MASTER = 0,   // 主节点
    SLAVE = 1,    // 从节点
    SENTINEL = 2  // 哨兵节点
};
```

#### 3.9.4 主从复制

**复制流程**
```
1. Slave向Master发送SYNC命令
2. Master执行BGSAVE生成RDB文件
3. Master将RDB文件发送给Slave
4. Slave加载RDB文件
5. Master将缓冲区的写命令发送给Slave
6. Slave执行这些命令，完成同步
```

**部分重同步（PSYNC）**

支持断线后部分重同步，避免全量复制：

- Master维护复制积压缓冲区
- Slave保存复制偏移量
- 断线重连时，只需要同步偏移量之后的数据

---

### 3.10 监控模块 (monitor.h/cpp)

#### 3.10.1 统计信息

```cpp
struct Statistics {
    // 连接统计
    std::atomic<size_t> total_connections;        // 总连接数
    std::atomic<size_t> current_connections;      // 当前连接数
    
    // 命令统计
    std::atomic<size_t> total_commands;           // 总命令数
    std::atomic<size_t> get_commands;             // GET命令数
    std::atomic<size_t> set_commands;             // SET命令数
    std::atomic<size_t> del_commands;             // DEL命令数
    std::atomic<size_t> expired_keys;             // 已过期键数
    std::atomic<size_t> evicted_keys;             // 已淘汰键数
    
    // 命中统计
    std::atomic<size_t> keyspace_hits;            // 命中次数
    std::atomic<size_t> keyspace_misses;          // 未命中次数
    
    // 内存统计
    std::atomic<size_t> used_memory;              // 已使用内存
    std::atomic<size_t> peak_memory;              // 内存峰值
};
```

#### 3.10.2 慢查询日志

```cpp
struct SlowLogEntry {
    int64_t id;                        ///< 条目ID
    int64_t timestamp;                 ///< 时间戳
    int64_t execution_time_us;         ///< 执行时间（微秒）
    std::string command;               ///< 命令
    std::vector<std::string> args;     ///< 参数
    std::string client_ip;             ///< 客户端IP
    std::string username;              ///< 用户名
};
```

**慢查询配置**
```cpp
// 慢查询阈值（微秒），超过此值的命令会被记录
int64_t slow_log_threshold_us_ = 10000;  // 默认10ms

// 慢查询日志最大长度
size_t slow_log_max_len_ = 128;
```

#### 3.10.3 INFO命令

INFO命令返回服务器信息，支持以下section：

| Section | 内容 |
|---------|------|
| server | 服务器信息（版本、运行时间等） |
| clients | 客户端连接信息 |
| memory | 内存使用信息 |
| persistence | 持久化信息 |
| stats | 统计信息 |
| replication | 复制信息 |
| cpu | CPU使用信息 |
| cluster | 集群信息 |
| keyspace | 键空间信息 |

#### 3.10.4 健康检查

```cpp
std::unordered_map<std::string, std::string> check_health();
```

**健康检查项**
- 服务器状态
- 运行时间
- 缓存命中率
- 内存使用
- 连接数

---

## 4. 数据流设计

### 4.1 命令处理流程

```
客户端连接
    |
    v
+-----------+
| 接收数据   |
+-----+-----+
      |
      v
+-----------+
| 协议解析   | --> RESP协议解析器
+-----+-----+
      |
      v
+-----------+
| 权限检查   | --> AuthManager
+-----+-----+
      |
      v
+-----------+
| 命令执行   | --> CacheServer命令处理器
+-----+-----+
      |
      v
+-----------+
| 响应序列化 | --> RESP协议序列化
+-----+-----+
      |
      v
  发送响应
```

### 4.2 数据写入流程（集群模式）

```
客户端写入
    |
    v
+--------------+
| 一致性哈希   | --> 计算键对应的哈希槽
+--------------+
    |
    v
+--------------+
| 路由到Master  | --> 找到负责该槽的Master节点
+--------------+
    |
    v
+--------------+
| Master写入   | --> 写入Master缓存
+--------------+
    |
    +-------------------+
    |                   |
    v                   v
+--------------+  +--------------+
| 写入AOF日志   |  | 同步到Slave  |
+--------------+  +--------------+
    |                   |
    v                   v
  (可选)fsync      (可选)等待确认
```

### 4.3 过期键清理策略

系统采用三种策略清理过期键：

| 策略 | 触发时机 | 说明 |
|------|----------|------|
| **惰性删除** | 访问键时 | 访问时检查是否过期，过期则删除 |
| **定期删除** | 定时任务 | 定期抽样检查，删除过期键 |
| **主动删除** | 内存不足时 | 内存满时，触发淘汰策略 |

**定期删除流程**
```
1. 从过期字典中随机选择20个键
2. 检查这些键是否过期
3. 删除过期的键
4. 如果过期键占比超过25%，重复步骤1
5. 限制执行时间，避免阻塞
```

---

## 5. 关键算法

### 5.1 LRU淘汰算法

```
伪代码：
function LRU_Evict():
    if 缓存未满:
        return SUCCESS
    
    // 淘汰链表尾部节点（最久未使用）
    victim = tail
    remove_from_list(victim)
    remove_from_map(victim.key)
    free(victim)
    
    return SUCCESS

function LRU_Get(key):
    if key not in map:
        return KEY_NOT_FOUND
    
    node = map[key]
    
    if node.expired():
        remove_from_list(node)
        remove_from_map(key)
        free(node)
        return EXPIRED
    
    // 移动到链表头部（最近使用）
    move_to_head(node)
    
    return node.value

function LRU_Set(key, value):
    if key in map:
        node = map[key]
        node.value = value
        move_to_head(node)
        return SUCCESS
    
    if 缓存满:
        LRU_Evict()
    
    // 创建新节点，添加到头部
    node = create_node(key, value)
    add_to_head(node)
    add_to_map(key, node)
    
    return SUCCESS
```

### 5.2 LFU淘汰算法

```
伪代码：
function LFU_Evict():
    if 缓存未满:
        return SUCCESS
    
    // 找到频率最低的节点
    min_freq_node = head  // 频率链表头
    
    // 从该频率的列表中选择最早的条目
    victim_key = min_freq_node.keys.front()
    
    // 移除该条目
    remove_from_freq_list(victim_key)
    remove_from_map(victim_key)
    
    // 如果频率节点为空，删除该节点
    if min_freq_node.keys.empty():
        remove_freq_node(min_freq_node)
    
    return SUCCESS

function LFU_Get(key):
    if key not in map:
        return KEY_NOT_FOUND
    
    info = map[key]
    
    if info.entry.expired():
        // 移除过期条目
        remove_from_freq_list(key)
        remove_from_map(key)
        return EXPIRED
    
    // 增加访问频率
    increment_frequency(key)
    
    return info.entry.value

function increment_frequency(key):
    info = map[key]
    old_freq = info.freq_node.frequency
    
    // 从旧频率节点移除
    old_freq_node.keys.erase(info.key_iter)
    
    // 如果旧频率节点为空，删除
    if old_freq_node.keys.empty():
        remove_freq_node(old_freq_node)
    
    // 获取或创建频率+1的节点
    new_freq_node = get_or_create_freq_node(old_freq + 1)
    
    // 添加到新频率节点
    new_freq_node.keys.push_back(key)
    info.freq_node = new_freq_node
    info.key_iter = --new_freq_node.keys.end()
```

### 5.3 一致性哈希算法

```
伪代码：
function ConsistentHash_AddNode(node_id):
    for i from 0 to VIRTUAL_NODES-1:
        virtual_node_id = node_id + "#" + i
        hash = hash_string(virtual_node_id)
        insert_into_ring(hash, node_id)
    
    sort_ring_by_hash()

function ConsistentHash_RemoveNode(node_id):
    for each virtual_node in ring:
        if virtual_node.node_id == node_id:
            remove_from_ring(virtual_node)

function ConsistentHash_GetNode(key):
    if ring.empty():
        return null
    
    hash = hash_string(key)
    
    // 找到第一个哈希值 >= key哈希的虚拟节点
    virtual_node = lower_bound(ring, hash)
    
    if virtual_node == ring.end():
        // 环绕到开头
        virtual_node = ring.begin()
    
    return virtual_node.node_id
```

---

## 6. 类图关系

### 6.1 核心类继承关系

```
+------------------+
|  CacheInterface  | <-- 抽象接口
+------------------+
        ^
        |
+------------------+     +------------------+
|    LRUCache      |     |    LFUCache      |
+------------------+     +------------------+
        |
        v
+------------------+
| ThreadSafeCache  | <-- 装饰器模式
+------------------+
        |
        v
+------------------+
|  ShardedCache    | <-- 分段缓存
+------------------+
```

### 6.2 观察者模式

```
+------------------+         +------------------+
|  CacheObserver   | <------ | PersistenceMgr |
+------------------+         +------------------+
        ^
        |
+------------------+
| CacheInterface   |
|  - add_observer()|
|  - remove_observer()|
|  - notify_observers()|
+------------------+
```

### 6.3 服务器整合类

```
+------------------+
|   CacheServer    | <-- 主服务器类
+------------------+
|  - cache_        |-----> ThreadSafeCache
|  - persistence_  |-----> PersistenceManager
|  - auth_         |-----> AuthManager
|  - cluster_      |-----> ClusterManager
|  - monitor_      |-----> MonitorManager
|  - config_       |-----> ConfigManager
|  - server_       |-----> TCPServer
+------------------+
```

---

## 7. 设计模式使用

| 设计模式 | 应用场景 | 实现位置 |
|----------|----------|----------|
| **抽象工厂** | 创建不同淘汰策略的缓存 | CacheInterface实现 |
| **装饰器模式** | 为缓存添加线程安全功能 | ThreadSafeCache |
| **观察者模式** | 事件通知（持久化、集群同步） | CacheObserver |
| **单例模式** | 日志器、服务器实例 | Logger, ServerSingleton |
| **模板方法** | 不同淘汰策略的统一接口 | CacheInterface |
| **RAII** | 命令计时器、锁管理 | CommandTimer, scoped_lock |
| **工厂方法** | 创建不同类型的响应 | ProtocolResponse |

---

## 8. 性能优化点

### 8.1 内存优化

1. **对象池**：避免频繁内存分配释放
2. **字符串优化**：使用移动语义、引用计数
3. **内存预分配**：减少动态扩容

### 8.2 并发优化

1. **读写锁**：读多写少场景优化
2. **分段锁**：减少锁竞争
3. **无锁数据结构**：高并发场景优化
4. **线程局部存储**：减少同步开销

### 8.3 网络优化

1. **非阻塞IO**：提高网络吞吐量
2. **连接池**：减少连接建立开销
3. **批量处理**：减少系统调用次数
4. **零拷贝**：减少数据复制

### 8.4 持久化优化

1. **写时复制**：RDB快照时不阻塞写操作
2. **AOF重写**：减少AOF文件大小
3. **批量同步**：减少磁盘IO次数
4. **异步持久化**：不阻塞主流程

---

## 9. 扩展点设计

### 9.1 可扩展模块

| 模块 | 扩展方式 | 说明 |
|------|----------|------|
| **缓存淘汰策略** | 实现CacheInterface | 可添加FIFO、Random等策略 |
| **持久化方式** | 实现CacheObserver | 可添加新的持久化引擎 |
| **网络协议** | 实现协议解析器 | 可支持多种协议 |
| **存储引擎** | 实现底层存储 | 可切换不同存储后端 |

### 9.2 配置项

关键配置项参考`ServerConfig`结构，包括：

- 网络配置（端口、绑定地址、最大连接数）
- 内存配置（最大内存、淘汰策略）
- 持久化配置（RDB/AOF模式、同步策略）
- 复制配置（主从关系、超时时间）
- 集群配置（节点超时、槽分配）
- 安全配置（密码、命令重命名）

---

## 10. 总结

本分布式缓存系统架构设计遵循以下原则：

1. **模块化设计**：各模块职责明确，接口清晰
2. **层次化架构**：从底层存储到上层应用，层次分明
3. **可扩展性**：支持多种淘汰策略、持久化方式
4. **高性能**：读写锁、分段锁、无锁结构优化
5. **高可用**：主从复制、故障检测、自动恢复
6. **可观测性**：完善的监控、统计、日志机制

系统设计参考了Redis的架构思想，同时进行了适合C++语言特性的优化，适合作为学习分布式缓存系统原理的教学项目。
