/**
 * @file cache_server.h
 * @brief 缓存服务器主类
 * @author Distributed Cache System
 * @date 2024
 * 
 * 本文件实现了缓存服务器的核心功能：
 * - 整合所有模块
 * - 命令处理
 * - 连接管理
 * - 事件循环
 */

#ifndef DISTRIBUTED_CACHE_SERVER_H
#define DISTRIBUTED_CACHE_SERVER_H

#include "common.h"
#include "cache_interface.h"
#include "thread_safe_cache.h"
#include "persistence.h"
#include "auth_manager.h"
#include "network.h"
#include "cluster_manager.h"
#include "monitor.h"
#include "config.h"

/**
 * @brief 命令执行上下文
 */
struct CommandContext {
    std::shared_ptr<ClientConnection> client;      ///< 客户端连接
    std::string command;                            ///< 命令
    std::vector<std::string> args;                  ///< 参数
    ProtocolResponse response;                       ///< 响应
    
    CommandContext() {}
    CommandContext(std::shared_ptr<ClientConnection> c,
                   const std::string& cmd,
                   const std::vector<std::string>& a)
        : client(c), command(cmd), args(a) {}
};

/**
 * @brief 命令处理函数类型
 */
using CommandHandler = std::function<ProtocolResponse(CommandContext&)>;

/**
 * @brief 缓存服务器主类
 * 
 * 整合所有模块，提供完整的缓存服务
 */
class CacheServer {
private:
    // 核心组件
    std::unique_ptr<ThreadSafeCache> cache_;              ///< 缓存
    std::unique_ptr<PersistenceManager> persistence_;      ///< 持久化管理器
    std::unique_ptr<AuthManager> auth_;                    ///< 认证管理器
    std::unique_ptr<ClusterManager> cluster_;              ///< 集群管理器
    std::unique_ptr<MonitorManager> monitor_;              ///< 监控管理器
    std::unique_ptr<ConfigManager> config_;                ///< 配置管理器
    std::unique_ptr<TCPServer> server_;                     ///< TCP服务器
    std::unique_ptr<CacheWarmer> warmer_;                  ///< 缓存预热器
    
    // 全局统计
    Statistics stats_;                                       ///< 全局统计
    
    // 命令处理器
    std::unordered_map<std::string, CommandHandler> command_handlers_;
    std::unordered_map<std::string, OperationType> command_operation_types_;
    
    // 运行状态
    std::atomic<bool> running_;                             ///< 是否运行中
    std::atomic<bool> shutting_down_;                       ///< 是否正在关闭
    
    // 配置
    ServerConfig server_config_;                            ///< 服务器配置
    std::string config_file_;                                ///< 配置文件路径
    
    // 工作线程
    std::vector<std::unique_ptr<std::thread>> worker_threads_;
    size_t worker_thread_count_;
    
    // 任务队列
    struct Task {
        std::shared_ptr<ClientConnection> client;
        std::string data;
    };
    std::queue<Task> task_queue_;
    std::mutex task_mutex_;
    std::condition_variable task_cv_;
    
    // 私有方法
    void register_command_handlers();
    void worker_thread_loop();
    void process_command(CommandContext& ctx);
    bool check_permission(CommandContext& ctx);
    void update_stats_after_command(const std::string& command, bool success);
    
    // 命令处理方法
    ProtocolResponse handle_ping(CommandContext& ctx);
    ProtocolResponse handle_set(CommandContext& ctx);
    ProtocolResponse handle_get(CommandContext& ctx);
    ProtocolResponse handle_del(CommandContext& ctx);
    ProtocolResponse handle_exists(CommandContext& ctx);
    ProtocolResponse handle_mset(CommandContext& ctx);
    ProtocolResponse handle_mget(CommandContext& ctx);
    ProtocolResponse handle_expire(CommandContext& ctx);
    ProtocolResponse handle_ttl(CommandContext& ctx);
    ProtocolResponse handle_persist(CommandContext& ctx);
    ProtocolResponse handle_keys(CommandContext& ctx);
    ProtocolResponse handle_dbsize(CommandContext& ctx);
    ProtocolResponse handle_flushdb(CommandContext& ctx);
    ProtocolResponse_handle_flushall(CommandContext& ctx);
    ProtocolResponse handle_info(CommandContext& ctx);
    ProtocolResponse handle_auth(CommandContext& ctx);
    ProtocolResponse handle_login(CommandContext& ctx);
    ProtocolResponse handle_logout(CommandContext& ctx);
    ProtocolResponse handle_whoami(CommandContext& ctx);
    ProtocolResponse handle_cluster_info(CommandContext& ctx);
    ProtocolResponse handle_cluster_nodes(CommandContext& ctx);
    ProtocolResponse handle_cluster_meet(CommandContext& ctx);
    ProtocolResponse handle_cluster_forget(CommandContext& ctx);
    ProtocolResponse handle_cluster_replicate(CommandContext& ctx);
    ProtocolResponse handle_save(CommandContext& ctx);
    ProtocolResponse handle_bgsave(CommandContext& ctx);
    ProtocolResponse handle_lastsave(CommandContext& ctx);
    ProtocolResponse_handle_bgrewriteaof(CommandContext& ctx);
    ProtocolResponse handle_config_get(CommandContext& ctx);
    ProtocolResponse handle_config_set(CommandContext& ctx);
    ProtocolResponse_handle_config_rewrite(CommandContext& ctx);
    ProtocolResponse handle_monitor(CommandContext& ctx);
    ProtocolResponse handle_client_list(CommandContext& ctx);
    ProtocolResponse handle_client_kill(CommandContext& ctx);
    ProtocolResponse handle_sync(CommandContext& ctx);
    ProtocolResponse handle_psync(CommandContext& ctx);
    ProtocolResponse handle_quit(CommandContext& ctx);
    ProtocolResponse handle_shutdown(CommandContext& ctx);
    ProtocolResponse handle_slowlog(CommandContext& ctx);
    ProtocolResponse handle_time(CommandContext& ctx);
    ProtocolResponse handle_echo(CommandContext& ctx);
    ProtocolResponse handle_select(CommandContext& ctx);
    
public:
    /**
     * @brief 构造函数
     */
    CacheServer();
    
    /**
     * @brief 析构函数
     */
    ~CacheServer();
    
    // ==================== 初始化 ====================
    
    /**
     * @brief 初始化服务器
     * @param config_file 配置文件路径（可选）
     * @return true 如果成功
     */
    bool initialize(const std::string& config_file = "");
    
    /**
     * @brief 从配置初始化
     * @param config 服务器配置
     * @return true 如果成功
     */
    bool initialize_from_config(const ServerConfig& config);
    
    // ==================== 启动/停止 ====================
    
    /**
     * @brief 启动服务器
     */
    void start();
    
    /**
     * @brief 停止服务器
     */
    void stop();
    
    /**
     * @brief 优雅关闭
     * @param save 是否保存数据
     */
    void shutdown(bool save = true);
    
    /**
     * @brief 检查是否正在运行
     */
    bool is_running() const { return running_; }
    
    // ==================== 组件访问 ====================
    
    /**
     * @brief 获取缓存指针
     */
    ThreadSafeCache* get_cache() { return cache_.get(); }
    
    /**
     * @brief 获取持久化管理器指针
     */
    PersistenceManager* get_persistence() { return persistence_.get(); }
    
    /**
     * @brief 获取认证管理器指针
     */
    AuthManager* get_auth() { return auth_.get(); }
    
    /**
     * @brief 获取集群管理器指针
     */
    ClusterManager* get_cluster() { return cluster_.get(); }
    
    /**
     * @brief 获取监控管理器指针
     */
    MonitorManager* get_monitor() { return monitor_.get(); }
    
    /**
     * @brief 获取配置管理器指针
     */
    ConfigManager* get_config() { return config_.get(); }
    
    /**
     * @brief 获取全局统计
     */
    Statistics& get_stats() { return stats_; }
    
    // ==================== 配置访问 ====================
    
    /**
     * @brief 获取服务器配置
     */
    ServerConfig get_server_config() const { return server_config_; }
    
    /**
     * @brief 设置服务器配置
     */
    void set_server_config(const ServerConfig& config) { server_config_ = config; }
    
    // ==================== 命令执行 ====================
    
    /**
     * @brief 执行命令
     * @param command 命令
     * @param args 参数
     * @param client 客户端连接（可选）
     * @return 响应
     */
    ProtocolResponse execute_command(const std::string& command,
                                      const std::vector<std::string>& args,
                                      std::shared_ptr<ClientConnection> client = nullptr);
    
    /**
     * @brief 执行原始命令字符串
     * @param raw_command 原始命令字符串
     * @return 响应字符串
     */
    std::string execute_raw_command(const std::string& raw_command);
    
    // ==================== 数据操作（直接API）==================
    
    /**
     * @brief 设置键值对（直接API）
     */
    StatusCode set(const std::string& key, const std::string& value, int64_t ttl = DEFAULT_TTL);
    
    /**
     * @brief 获取值（直接API）
     */
    StatusCode get(const std::string& key, std::string& value);
    
    /**
     * @brief 删除键（直接API）
     */
    StatusCode del(const std::string& key);
    
    /**
     * @brief 检查键是否存在（直接API）
     */
    bool exists(const std::string& key);
    
    /**
     * @brief 获取所有键（直接API）
     */
    std::vector<std::string> keys(const std::string& pattern = "*");
    
    /**
     * @brief 清空缓存（直接API）
     */
    void flush();
    
    // ==================== 持久化 ====================
    
    /**
     * @brief 执行RDB保存
     */
    bool save_rdb(bool async = false);
    
    /**
     * @brief 从RDB加载
     */
    bool load_rdb(const std::string& filename = "");
    
    /**
     * @brief 从AOF加载
     */
    bool load_aof(const std::string& filename = "");
    
    // ==================== 集群 ====================
    
    /**
     * @brief 启用集群模式
     */
    void enable_cluster();
    
    /**
     * @brief 加入集群
     */
    StatusCode join_cluster(const std::string& host, uint16_t port);
    
    // ==================== 预热 ====================
    
    /**
     * @brief 从RDB预热
     */
    size_t warm_from_rdb(const std::string& filename);
    
    /**
     * @brief 从CSV预热
     */
    size_t warm_from_csv(const std::string& filename, int64_t default_ttl = DEFAULT_TTL);
    
    /**
     * @brief 生成测试数据
     */
    size_t generate_test_data(size_t count, size_t value_size = 100, int64_t ttl = DEFAULT_TTL);
    
    // ==================== 统计信息 ====================
    
    /**
     * @brief 获取统计信息字符串
     */
    std::string get_stats_string();
    
    /**
     * @brief 获取信息字符串
     */
    std::string get_info_string(const std::string& section = "");
};

/**
 * @brief 单例服务器实例
 */
class ServerSingleton {
private:
    static std::unique_ptr<CacheServer> instance_;
    static std::once_flag init_flag_;
    
public:
    /**
     * @brief 获取服务器实例
     */
    static CacheServer& get_instance() {
        std::call_once(init_flag_, []() {
            instance_ = std::make_unique<CacheServer>();
        });
        return *instance_;
    }
    
    /**
     * @brief 销毁实例
     */
    static void destroy() {
        instance_.reset();
    }
};

#endif // DISTRIBUTED_CACHE_SERVER_H
