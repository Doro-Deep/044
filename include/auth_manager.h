/**
 * @file auth_manager.h
 * @brief 权限管理模块
 * @author Distributed Cache System
 * @date 2024
 * 
 * 本文件实现了权限管理功能：
 * - 四级权限分级：GUEST, USER, ADMIN, SUPER_ADMIN
 * - 用户认证和会话管理
 * - 访问控制列表（ACL）
 * - 操作权限检查
 */

#ifndef DISTRIBUTED_CACHE_AUTH_MANAGER_H
#define DISTRIBUTED_CACHE_AUTH_MANAGER_H

#include "common.h"

/**
 * @brief 操作类型枚举
 */
enum class OperationType {
    READ,           ///< 读取操作（GET, MGET等）
    WRITE,          ///< 写入操作（SET, MSET等）
    DELETE,         ///< 删除操作（DEL, FLUSH等）
    ADMIN,          ///< 管理操作（CONFIG, SHUTDOWN等）
    MONITOR,        ///< 监控操作（STATS, INFO等）
    PERSISTENCE     ///< 持久化操作（SAVE, BGSAVE等）
};

/**
 * @brief 权限规则结构
 */
struct PermissionRule {
    PermissionLevel level;              ///< 权限级别
    std::unordered_set<std::string> allowed_commands;  ///< 允许的命令（空表示全部允许）
    std::unordered_set<std::string> denied_commands;   ///< 禁止的命令
    std::unordered_set<std::string> key_patterns;       ///< 允许的键模式
    bool read_only;                      ///< 是否只读
    
    PermissionRule() : level(PermissionLevel::GUEST), read_only(false) {}
    
    PermissionRule(PermissionLevel l) : level(l), read_only(false) {
        // 根据级别设置默认权限
        switch (l) {
            case PermissionLevel::GUEST:
                read_only = true;
                allowed_commands.insert("GET");
                allowed_commands.insert("MGET");
                allowed_commands.insert("EXISTS");
                allowed_commands.insert("TTL");
                allowed_commands.insert("KEYS");
                break;
            case PermissionLevel::USER:
                read_only = false;
                // 用户可以执行所有读写操作
                break;
            case PermissionLevel::ADMIN:
                read_only = false;
                // 管理员可以执行所有操作
                break;
            case PermissionLevel::SUPER_ADMIN:
                read_only = false;
                // 超级管理员无限制
                break;
        }
    }
};

/**
 * @brief 用户信息结构
 */
struct UserInfo {
    std::string username;                ///< 用户名
    std::string password_hash;           ///< 密码哈希
    PermissionLevel level;               ///< 权限级别
    std::string session_id;              ///< 当前会话ID
    int64_t session_expiry;              ///< 会话过期时间
    bool is_active;                      ///< 是否激活
    int64_t created_at;                  ///< 创建时间
    int64_t last_login;                  ///< 最后登录时间
    
    // 统计
    size_t total_commands;               ///< 总命令数
    size_t failed_auth_attempts;         ///< 失败认证尝试
    
    UserInfo() 
        : level(PermissionLevel::GUEST),
          session_expiry(0),
          is_active(true),
          created_at(CacheEntry::get_current_timestamp_seconds()),
          last_login(0),
          total_commands(0),
          failed_auth_attempts(0) {}
};

/**
 * @brief 会话信息结构
 */
struct SessionInfo {
    std::string session_id;              ///< 会话ID
    std::string username;                ///< 关联的用户名
    int64_t created_at;                  ///< 创建时间
    int64_t expiry;                      ///< 过期时间
    std::string client_ip;               ///< 客户端IP
    std::string client_info;             ///< 客户端信息
    
    SessionInfo() 
        : created_at(CacheEntry::get_current_timestamp_seconds()),
          expiry(0) {}
};

/**
 * @brief 认证管理器
 * 
 * 管理用户认证、会话和权限控制
 */
class AuthManager {
private:
    std::unordered_map<std::string, UserInfo> users_;     ///< 用户表
    std::unordered_map<std::string, SessionInfo> sessions_; ///< 会话表
    std::unordered_map<PermissionLevel, PermissionRule> rules_;  ///< 权限规则
    
    mutable std::shared_mutex mutex_;                       ///< 读写锁
    
    int64_t session_timeout_;                               ///< 会话超时时间（秒）
    size_t max_failed_attempts_;                            ///< 最大失败尝试次数
    
    // 统计
    std::atomic<size_t> total_logins_;                     ///< 总登录次数
    std::atomic<size_t> failed_logins_;                    ///< 失败登录次数
    std::atomic<size_t> active_sessions_;                  ///< 当前活跃会话数
    
    // 私有方法
    std::string hash_password(const std::string& password, const std::string& salt = "");
    bool verify_password(const std::string& password, const std::string& hash);
    std::string generate_session_id();
    void cleanup_expired_sessions();
    
public:
    /**
     * @brief 构造函数
     */
    AuthManager();
    
    /**
     * @brief 析构函数
     */
    ~AuthManager() = default;
    
    // ==================== 用户管理 ====================
    
    /**
     * @brief 创建用户
     * @param username 用户名
     * @param password 密码
     * @param level 权限级别
     * @return 操作状态码
     */
    StatusCode create_user(const std::string& username, const std::string& password,
                           PermissionLevel level = PermissionLevel::USER);
    
    /**
     * @brief 删除用户
     * @param username 用户名
     * @return 操作状态码
     */
    StatusCode delete_user(const std::string& username);
    
    /**
     * @brief 修改密码
     * @param username 用户名
     * @param old_password 旧密码
     * @param new_password 新密码
     * @return 操作状态码
     */
    StatusCode change_password(const std::string& username, 
                               const std::string& old_password,
                               const std::string& new_password);
    
    /**
     * @brief 修改用户权限级别
     * @param username 用户名
     * @param new_level 新权限级别
     * @return 操作状态码
     */
    StatusCode change_permission_level(const std::string& username, 
                                        PermissionLevel new_level);
    
    /**
     * @brief 启用/禁用用户
     * @param username 用户名
     * @param active 是否启用
     * @return 操作状态码
     */
    StatusCode set_user_active(const std::string& username, bool active);
    
    /**
     * @brief 获取用户信息
     * @param username 用户名
     * @param user_info 输出参数，用户信息
     * @return 操作状态码
     */
    StatusCode get_user_info(const std::string& username, UserInfo& user_info);
    
    /**
     * @brief 获取所有用户列表
     * @return 用户名列表
     */
    std::vector<std::string> list_users();
    
    // ==================== 认证管理 ====================
    
    /**
     * @brief 用户登录
     * @param username 用户名
     * @param password 密码
     * @param client_ip 客户端IP
     * @param client_info 客户端信息
     * @return 会话ID，如果失败则为空字符串
     */
    std::string login(const std::string& username, const std::string& password,
                      const std::string& client_ip = "",
                      const std::string& client_info = "");
    
    /**
     * @brief 用户登出
     * @param session_id 会话ID
     * @return 操作状态码
     */
    StatusCode logout(const std::string& session_id);
    
    /**
     * @brief 验证会话
     * @param session_id 会话ID
     * @return true 如果会话有效
     */
    bool validate_session(const std::string& session_id);
    
    /**
     * @brief 根据会话ID获取用户名
     * @param session_id 会话ID
     * @return 用户名，如果会话无效则为空
     */
    std::string get_username_by_session(const std::string& session_id);
    
    /**
     * @brief 刷新会话过期时间
     * @param session_id 会话ID
     * @return 操作状态码
     */
    StatusCode refresh_session(const std::string& session_id);
    
    // ==================== 权限检查 ====================
    
    /**
     * @brief 检查是否有权限执行命令
     * @param session_id 会话ID
     * @param command 命令名
     * @param key 相关键（可选）
     * @return true 如果有权限
     */
    bool check_permission(const std::string& session_id, const std::string& command,
                          const std::string& key = "");
    
    /**
     * @brief 获取会话对应的权限级别
     * @param session_id 会话ID
     * @return 权限级别
     */
    PermissionLevel get_permission_level(const std::string& session_id);
    
    /**
     * @brief 检查是否有至少指定级别的权限
     * @param session_id 会话ID
     * @param required_level 需要的级别
     * @return true 如果有权限
     */
    bool has_minimum_permission(const std::string& session_id, PermissionLevel required_level);
    
    /**
     * @brief 检查是否可以执行指定操作类型
     * @param session_id 会话ID
     * @param op_type 操作类型
     * @return true 如果可以执行
     */
    bool can_perform_operation(const std::string& session_id, OperationType op_type);
    
    // ==================== 权限规则管理 ====================
    
    /**
     * @brief 设置权限规则
     * @param level 权限级别
     * @param rule 规则
     */
    void set_permission_rule(PermissionLevel level, const PermissionRule& rule);
    
    /**
     * @brief 获取权限规则
     * @param level 权限级别
     * @return 规则
     */
    PermissionRule get_permission_rule(PermissionLevel level);
    
    // ==================== 配置管理 ====================
    
    /**
     * @brief 设置会话超时时间
     * @param seconds 超时时间（秒）
     */
    void set_session_timeout(int64_t seconds) { session_timeout_ = seconds; }
    
    /**
     * @brief 获取会话超时时间
     * @return 超时时间（秒）
     */
    int64_t get_session_timeout() const { return session_timeout_; }
    
    /**
     * @brief 设置最大失败登录尝试次数
     * @param max_attempts 最大尝试次数
     */
    void set_max_failed_attempts(size_t max_attempts) { max_failed_attempts_ = max_attempts; }
    
    // ==================== 统计信息 ====================
    
    /**
     * @brief 获取认证统计信息
     * @return 统计信息字符串
     */
    std::string get_stats() const;
    
    /**
     * @brief 获取活跃会话数
     * @return 活跃会话数
     */
    size_t get_active_session_count() {
        cleanup_expired_sessions();
        return active_sessions_.load();
    }
    
    // ==================== 默认用户 ====================
    
    /**
     * @brief 创建默认管理员用户
     * 用户名: admin, 密码: admin123
     */
    void create_default_admin();
    
    /**
     * @brief 创建默认访客用户
     * 用户名: guest, 密码: guest (只读权限)
     */
    void create_default_guest();
};

/**
 * @brief 命令权限映射
 * 将命令名映射到操作类型
 */
class CommandPermissionMapper {
private:
    static std::unordered_map<std::string, OperationType> command_map_;
    
public:
    /**
     * @brief 获取命令对应的操作类型
     * @param command 命令名
     * @return 操作类型
     */
    static OperationType get_operation_type(const std::string& command) {
        std::string upper_cmd = command;
        std::transform(upper_cmd.begin(), upper_cmd.end(), upper_cmd.begin(), ::toupper);
        
        auto it = command_map_.find(upper_cmd);
        if (it != command_map_.end()) {
            return it->second;
        }
        return OperationType::READ;  // 默认视为读取操作
    }
    
    /**
     * @brief 初始化命令映射
     */
    static void initialize();
};

#endif // DISTRIBUTED_CACHE_AUTH_MANAGER_H
