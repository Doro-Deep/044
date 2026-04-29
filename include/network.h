/**
 * @file network.h
 * @brief 网络通信模块
 * @author Distributed Cache System
 * @date 2024
 * 
 * 本文件实现了网络通信功能：
 * - TCP服务器和客户端
 * - 协议解析和序列化
 * - 连接管理
 * - 异步网络I/O
 */

#ifndef DISTRIBUTED_CACHE_NETWORK_H
#define DISTRIBUTED_CACHE_NETWORK_H

#include "common.h"

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
using SocketType = SOCKET;
constexpr SocketType INVALID_SOCKET_VALUE = INVALID_SOCKET;
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
using SocketType = int;
constexpr SocketType INVALID_SOCKET_VALUE = -1;
#endif

/**
 * @brief 协议命令枚举
 */
enum class ProtocolCommand {
    // 基本操作
    PING = 0,
    SET,
    GET,
    DEL,
    EXISTS,
    MSET,
    MGET,
    
    // TTL操作
    EXPIRE,
    TTL,
    PERSIST,
    
    // 统计操作
    KEYS,
    DBSIZE,
    FLUSHDB,
    FLUSHALL,
    INFO,
    
    // 权限操作
    AUTH,
    LOGIN,
    LOGOUT,
    WHOAMI,
    
    // 集群操作
    CLUSTER_INFO,
    CLUSTER_NODES,
    CLUSTER_MEET,
    CLUSTER_FORGET,
    CLUSTER_REPLICATE,
    
    // 持久化操作
    SAVE,
    BGSAVE,
    LASTSAVE,
    BGREWRITEAOF,
    
    // 配置操作
    CONFIG_GET,
    CONFIG_SET,
    CONFIG_REWRITE,
    
    // 监控操作
    MONITOR,
    CLIENT_LIST,
    CLIENT_KILL,
    
    // 同步操作
    SYNC,
    PSYNC,
    
    // 其他
    QUIT,
    SHUTDOWN,
    UNKNOWN
};

/**
 * @brief 协议响应结构
 */
struct ProtocolResponse {
    enum class Type {
        SIMPLE_STRING,  // +OK\r\n
        ERROR,          // -ERR message\r\n
        INTEGER,        // :123\r\n
        BULK_STRING,    // $5\r\nhello\r\n, $-1\r\n (null)
        ARRAY,          // *2\r\n$5\r\nhello\r\n$5\r\nworld\r\n
        NIL             // 空值
    };
    
    Type type;
    std::string simple_string;
    std::string error_message;
    int64_t integer_value;
    std::string bulk_string;
    std::vector<ProtocolResponse> array_items;
    bool is_null;
    
    ProtocolResponse() 
        : type(Type::NIL), integer_value(0), is_null(false) {}
    
    // 工厂方法
    static ProtocolResponse simple_string(const std::string& s) {
        ProtocolResponse r;
        r.type = Type::SIMPLE_STRING;
        r.simple_string = s;
        return r;
    }
    
    static ProtocolResponse error(const std::string& msg) {
        ProtocolResponse r;
        r.type = Type::ERROR;
        r.error_message = msg;
        return r;
    }
    
    static ProtocolResponse integer(int64_t v) {
        ProtocolResponse r;
        r.type = Type::INTEGER;
        r.integer_value = v;
        return r;
    }
    
    static ProtocolResponse bulk_string(const std::string& s) {
        ProtocolResponse r;
        r.type = Type::BULK_STRING;
        r.bulk_string = s;
        r.is_null = false;
        return r;
    }
    
    static ProtocolResponse null_bulk_string() {
        ProtocolResponse r;
        r.type = Type::BULK_STRING;
        r.is_null = true;
        return r;
    }
    
    static ProtocolResponse array(const std::vector<ProtocolResponse>& items) {
        ProtocolResponse r;
        r.type = Type::ARRAY;
        r.array_items = items;
        return r;
    }
    
    static ProtocolResponse null_array() {
        ProtocolResponse r;
        r.type = Type::ARRAY;
        r.is_null = true;
        return r;
    }
};

/**
 * @brief 协议解析器
 * 
 * 实现类Redis协议的解析和序列化
 */
class ProtocolParser {
public:
    /**
     * @brief 解析请求
     * @param data 原始数据
     * @param command 输出命令
     * @param args 输出参数
     * @return 解析的字节数，0表示数据不完整
     */
    static size_t parse_request(const std::string& data,
                                 std::string& command,
                                 std::vector<std::string>& args);
    
    /**
     * @brief 序列化响应
     * @param response 响应结构
     * @return 序列化后的字符串
     */
    static std::string serialize_response(const ProtocolResponse& response);
    
    /**
     * @brief 解析简单字符串命令（空格分隔）
     * @param line 命令行
     * @param command 输出命令
     * @param args 输出参数
     * @return true 如果成功
     */
    static bool parse_simple_command(const std::string& line,
                                      std::string& command,
                                      std::vector<std::string>& args);
    
    /**
     * @brief 将命令转换为枚举
     * @param cmd 命令字符串
     * @return 命令枚举
     */
    static ProtocolCommand string_to_command(const std::string& cmd);
    
    /**
     * @brief 将枚举转换为字符串
     * @param cmd 命令枚举
     * @return 命令字符串
     */
    static std::string command_to_string(ProtocolCommand cmd);
};

/**
 * @brief 客户端连接信息
 */
struct ClientConnection {
    SocketType socket;                    ///< 套接字
    std::string client_id;                ///< 客户端ID
    std::string host;                      ///< 客户端地址
    uint16_t port;                         ///< 客户端端口
    
    std::string username;                  ///< 用户名
    std::string session_id;                ///< 会话ID
    PermissionLevel permission_level;      ///< 权限级别
    
    std::string read_buffer;               ///< 读缓冲区
    std::string write_buffer;              ///< 写缓冲区
    
    int64_t connected_at;                  ///< 连接时间
    int64_t last_activity;                 ///< 最后活动时间
    size_t commands_processed;             ///< 处理的命令数
    
    bool is_authenticated;                 ///< 是否已认证
    bool is_monitor;                       ///< 是否在监控模式
    bool is_blocked;                       ///< 是否被阻塞
    
    ClientConnection() 
        : socket(INVALID_SOCKET_VALUE),
          port(0),
          permission_level(PermissionLevel::GUEST),
          connected_at(CacheEntry::get_current_timestamp_seconds()),
          last_activity(connected_at),
          commands_processed(0),
          is_authenticated(false),
          is_monitor(false),
          is_blocked(false) {}
};

/**
 * @brief TCP服务器
 * 
 * 实现TCP服务器功能，监听客户端连接
 */
class TCPServer {
private:
    SocketType server_socket_;             ///< 服务器套接字
    std::string host_;                      ///< 监听地址
    uint16_t port_;                         ///< 监听端口
    
    std::atomic<bool> running_;             ///< 是否运行中
    std::unique_ptr<std::thread> accept_thread_;  ///< 接受连接线程
    
    std::unordered_map<std::string, std::shared_ptr<ClientConnection>> clients_;  ///< 客户端连接
    mutable std::shared_mutex clients_mutex_;        ///< 客户端列表锁
    
    size_t max_connections_;               ///< 最大连接数
    
    // 统计
    std::atomic<size_t> total_connections_; ///< 总连接数
    std::atomic<size_t> rejected_connections_; ///< 拒绝的连接数
    
    /**
     * @brief 接受连接循环
     */
    void accept_loop();
    
    /**
     * @brief 初始化Windows套接字
     */
    bool init_winsock();
    
    /**
     * @brief 清理Windows套接字
     */
    void cleanup_winsock();
    
public:
    /**
     * @brief 构造函数
     * @param host 监听地址
     * @param port 监听端口
     * @param max_connections 最大连接数
     */
    TCPServer(const std::string& host = "0.0.0.0", 
              uint16_t port = DEFAULT_PORT,
              size_t max_connections = 1000);
    
    /**
     * @brief 析构函数
     */
    ~TCPServer();
    
    /**
     * @brief 启动服务器
     * @return true 如果成功
     */
    bool start();
    
    /**
     * @brief 停止服务器
     */
    void stop();
    
    /**
     * @brief 检查是否正在运行
     * @return true 如果正在运行
     */
    bool is_running() const { return running_; }
    
    /**
     * @brief 获取监听地址
     */
    std::string get_host() const { return host_; }
    
    /**
     * @brief 获取监听端口
     */
    uint16_t get_port() const { return port_; }
    
    /**
     * @brief 添加客户端连接
     * @param client 客户端连接
     */
    void add_client(const std::shared_ptr<ClientConnection>& client);
    
    /**
     * @brief 移除客户端连接
     * @param client_id 客户端ID
     */
    void remove_client(const std::string& client_id);
    
    /**
     * @brief 获取客户端连接
     * @param client_id 客户端ID
     * @return 客户端连接指针
     */
    std::shared_ptr<ClientConnection> get_client(const std::string& client_id);
    
    /**
     * @brief 获取当前连接数
     */
    size_t get_current_connections() const;
    
    /**
     * @brief 获取统计信息
     */
    std::string get_stats() const;
};

/**
 * @brief TCP客户端
 * 
 * 实现TCP客户端功能，用于集群节点间通信
 */
class TCPClient {
private:
    SocketType socket_;                    ///< 套接字
    std::string host_;                      ///< 服务器地址
    uint16_t port_;                         ///< 服务器端口
    
    std::string read_buffer_;               ///< 读缓冲区
    
    /**
     * @brief 初始化Windows套接字
     */
    bool init_winsock();
    
    /**
     * @brief 清理Windows套接字
     */
    void cleanup_winsock();
    
public:
    /**
     * @brief 构造函数
     */
    TCPClient();
    
    /**
     * @brief 析构函数
     */
    ~TCPClient();
    
    /**
     * @brief 连接到服务器
     * @param host 服务器地址
     * @param port 服务器端口
     * @param timeout_ms 超时时间（毫秒）
     * @return true 如果成功
     */
    bool connect(const std::string& host, uint16_t port, int timeout_ms = 5000);
    
    /**
     * @brief 断开连接
     */
    void disconnect();
    
    /**
     * @brief 检查是否已连接
     */
    bool is_connected() const;
    
    /**
     * @brief 发送数据
     * @param data 数据
     * @return 发送的字节数
     */
    ssize_t send(const std::string& data);
    
    /**
     * @brief 接收数据
     * @param buffer 缓冲区
     * @param size 缓冲区大小
     * @return 接收的字节数
     */
    ssize_t receive(char* buffer, size_t size);
    
    /**
     * @brief 发送命令并接收响应
     * @param command 命令
     * @param args 参数
     * @return 响应
     */
    ProtocolResponse execute_command(const std::string& command,
                                      const std::vector<std::string>& args = {});
    
    /**
     * @brief 获取套接字
     */
    SocketType get_socket() const { return socket_; }
};

#endif // DISTRIBUTED_CACHE_NETWORK_H
