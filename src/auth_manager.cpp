/**
 * @file auth_manager.cpp
 * @brief 权限管理实现
 * @author Distributed Cache System
 * @date 2024
 */

#include "auth_manager.h"
#include <sstream>
#include <iomanip>
#include <functional>

std::unordered_map<std::string, OperationType> CommandPermissionMapper::command_map_;

AuthManager::AuthManager()
    : session_timeout_(3600),
      max_failed_attempts_(5),
      total_logins_(0),
      failed_logins_(0),
      active_sessions_(0) {
    
    rules_[PermissionLevel::GUEST] = PermissionRule(PermissionLevel::GUEST);
    rules_[PermissionLevel::USER] = PermissionRule(PermissionLevel::USER);
    rules_[PermissionLevel::ADMIN] = PermissionRule(PermissionLevel::ADMIN);
    rules_[PermissionLevel::SUPER_ADMIN] = PermissionRule(PermissionLevel::SUPER_ADMIN);
}

std::string AuthManager::hash_password(const std::string& password, const std::string& salt) {
    std::string combined = salt + password;
    
    std::hash<std::string> hasher;
    size_t hash = hasher(combined);
    
    std::stringstream ss;
    ss << std::hex << std::setfill('0') << std::setw(16) << hash;
    return ss.str();
}

bool AuthManager::verify_password(const std::string& password, const std::string& hash) {
    std::string computed = hash_password(password);
    return computed == hash;
}

std::string AuthManager::generate_session_id() {
    static std::random_device rd;
    static std::mt19937 gen(rd());
    static std::uniform_int_distribution<> dis(0, 15);
    static const char* hex_chars = "0123456789abcdef";
    
    std::stringstream ss;
    for (int i = 0; i < 32; ++i) {
        ss << hex_chars[dis(gen)];
    }
    return ss.str();
}

void AuthManager::cleanup_expired_sessions() {
    std::unique_lock<std::shared_mutex> lock(mutex_);
    
    int64_t now = CacheEntry::get_current_timestamp_seconds();
    std::vector<std::string> expired_sessions;
    
    for (const auto& pair : sessions_) {
        if (now >= pair.second.expiry) {
            expired_sessions.push_back(pair.first);
        }
    }
    
    for (const auto& session_id : expired_sessions) {
        auto it = sessions_.find(session_id);
        if (it != sessions_.end()) {
            auto user_it = users_.find(it->second.username);
            if (user_it != users_.end()) {
                user_it->second.session_id = "";
            }
            sessions_.erase(it);
            active_sessions_--;
        }
    }
}

StatusCode AuthManager::create_user(const std::string& username, const std::string& password,
                                      PermissionLevel level) {
    std::unique_lock<std::shared_mutex> lock(mutex_);
    
    if (username.empty() || password.empty()) {
        return StatusCode::INVALID_ARGUMENT;
    }
    
    if (users_.find(username) != users_.end()) {
        return StatusCode::KEY_EXISTS;
    }
    
    UserInfo user;
    user.username = username;
    user.password_hash = hash_password(password);
    user.level = level;
    user.is_active = true;
    user.created_at = CacheEntry::get_current_timestamp_seconds();
    
    users_[username] = user;
    
    LOG_INFO("User created: " + username);
    return StatusCode::SUCCESS;
}

StatusCode AuthManager::delete_user(const std::string& username) {
    std::unique_lock<std::shared_mutex> lock(mutex_);
    
    auto it = users_.find(username);
    if (it == users_.end()) {
        return StatusCode::KEY_NOT_FOUND;
    }
    
    if (!it->second.session_id.empty()) {
        sessions_.erase(it->second.session_id);
        active_sessions_--;
    }
    
    users_.erase(it);
    
    LOG_INFO("User deleted: " + username);
    return StatusCode::SUCCESS;
}

StatusCode AuthManager::change_password(const std::string& username, 
                                          const std::string& old_password,
                                          const std::string& new_password) {
    std::unique_lock<std::shared_mutex> lock(mutex_);
    
    auto it = users_.find(username);
    if (it == users_.end()) {
        return StatusCode::KEY_NOT_FOUND;
    }
    
    if (!verify_password(old_password, it->second.password_hash)) {
        it->second.failed_auth_attempts++;
        if (it->second.failed_auth_attempts >= max_failed_attempts_) {
            it->second.is_active = false;
            LOG_WARNING("User locked due to too many failed attempts: " + username);
        }
        return StatusCode::PERMISSION_DENIED;
    }
    
    it->second.password_hash = hash_password(new_password);
    it->second.failed_auth_attempts = 0;
    
    LOG_INFO("Password changed for user: " + username);
    return StatusCode::SUCCESS;
}

StatusCode AuthManager::change_permission_level(const std::string& username, 
                                                  PermissionLevel new_level) {
    std::unique_lock<std::shared_mutex> lock(mutex_);
    
    auto it = users_.find(username);
    if (it == users_.end()) {
        return StatusCode::KEY_NOT_FOUND;
    }
    
    it->second.level = new_level;
    
    LOG_INFO("Permission level changed for user: " + username);
    return StatusCode::SUCCESS;
}

StatusCode AuthManager::set_user_active(const std::string& username, bool active) {
    std::unique_lock<std::shared_mutex> lock(mutex_);
    
    auto it = users_.find(username);
    if (it == users_.end()) {
        return StatusCode::KEY_NOT_FOUND;
    }
    
    it->second.is_active = active;
    
    if (!active && !it->second.session_id.empty()) {
        sessions_.erase(it->second.session_id);
        it->second.session_id = "";
        active_sessions_--;
    }
    
    LOG_INFO(std::string("User ") + (active ? "activated" : "deactivated") + ": " + username);
    return StatusCode::SUCCESS;
}

StatusCode AuthManager::get_user_info(const std::string& username, UserInfo& user_info) {
    std::shared_lock<std::shared_mutex> lock(mutex_);
    
    auto it = users_.find(username);
    if (it == users_.end()) {
        return StatusCode::KEY_NOT_FOUND;
    }
    
    user_info = it->second;
    return StatusCode::SUCCESS;
}

std::vector<std::string> AuthManager::list_users() {
    std::shared_lock<std::shared_mutex> lock(mutex_);
    
    std::vector<std::string> result;
    for (const auto& pair : users_) {
        result.push_back(pair.first);
    }
    return result;
}

std::string AuthManager::login(const std::string& username, const std::string& password,
                                const std::string& client_ip,
                                const std::string& client_info) {
    std::unique_lock<std::shared_mutex> lock(mutex_);
    
    total_logins_++;
    
    auto it = users_.find(username);
    if (it == users_.end()) {
        failed_logins_++;
        LOG_WARNING("Login failed: user not found - " + username);
        return "";
    }
    
    if (!it->second.is_active) {
        failed_logins_++;
        LOG_WARNING("Login failed: user is inactive - " + username);
        return "";
    }
    
    if (!verify_password(password, it->second.password_hash)) {
        it->second.failed_auth_attempts++;
        failed_logins_++;
        
        if (it->second.failed_auth_attempts >= max_failed_attempts_) {
            it->second.is_active = false;
            LOG_WARNING("User locked due to too many failed attempts: " + username);
        }
        
        LOG_WARNING("Login failed: invalid password - " + username);
        return "";
    }
    
    if (!it->second.session_id.empty()) {
        sessions_.erase(it->second.session_id);
        active_sessions_--;
    }
    
    std::string session_id = generate_session_id();
    
    SessionInfo session;
    session.session_id = session_id;
    session.username = username;
    session.created_at = CacheEntry::get_current_timestamp_seconds();
    session.expiry = session.created_at + session_timeout_;
    session.client_ip = client_ip;
    session.client_info = client_info;
    
    sessions_[session_id] = session;
    
    it->second.session_id = session_id;
    it->second.last_login = CacheEntry::get_current_timestamp_seconds();
    it->second.failed_auth_attempts = 0;
    
    active_sessions_++;
    
    LOG_INFO("User logged in: " + username + " from " + client_ip);
    return session_id;
}

StatusCode AuthManager::logout(const std::string& session_id) {
    std::unique_lock<std::shared_mutex> lock(mutex_);
    
    auto it = sessions_.find(session_id);
    if (it == sessions_.end()) {
        return StatusCode::KEY_NOT_FOUND;
    }
    
    std::string username = it->second.username;
    auto user_it = users_.find(username);
    if (user_it != users_.end()) {
        user_it->second.session_id = "";
    }
    
    sessions_.erase(it);
    active_sessions_--;
    
    LOG_INFO("User logged out: " + username);
    return StatusCode::SUCCESS;
}

bool AuthManager::validate_session(const std::string& session_id) {
    cleanup_expired_sessions();
    
    std::shared_lock<std::shared_mutex> lock(mutex_);
    
    auto it = sessions_.find(session_id);
    if (it == sessions_.end()) {
        return false;
    }
    
    auto user_it = users_.find(it->second.username);
    if (user_it == users_.end() || !user_it->second.is_active) {
        return false;
    }
    
    int64_t now = CacheEntry::get_current_timestamp_seconds();
    if (now >= it->second.expiry) {
        return false;
    }
    
    return true;
}

std::string AuthManager::get_username_by_session(const std::string& session_id) {
    std::shared_lock<std::shared_mutex> lock(mutex_);
    
    auto it = sessions_.find(session_id);
    if (it == sessions_.end()) {
        return "";
    }
    
    return it->second.username;
}

StatusCode AuthManager::refresh_session(const std::string& session_id) {
    std::unique_lock<std::shared_mutex> lock(mutex_);
    
    auto it = sessions_.find(session_id);
    if (it == sessions_.end()) {
        return StatusCode::KEY_NOT_FOUND;
    }
    
    int64_t now = CacheEntry::get_current_timestamp_seconds();
    if (now >= it->second.expiry) {
        return StatusCode::EXPIRED;
    }
    
    it->second.expiry = now + session_timeout_;
    return StatusCode::SUCCESS;
}

bool AuthManager::check_permission(const std::string& session_id, const std::string& command,
                                     const std::string& key) {
    PermissionLevel level = get_permission_level(session_id);
    
    auto rule_it = rules_.find(level);
    if (rule_it == rules_.end()) {
        return false;
    }
    
    const PermissionRule& rule = rule_it->second;
    
    if (rule.read_only) {
        OperationType op_type = CommandPermissionMapper::get_operation_type(command);
        if (op_type != OperationType::READ && op_type != OperationType::MONITOR) {
            return false;
        }
    }
    
    if (!rule.allowed_commands.empty()) {
        std::string upper_cmd = command;
        std::transform(upper_cmd.begin(), upper_cmd.end(), upper_cmd.begin(), ::toupper);
        
        if (rule.allowed_commands.find(upper_cmd) == rule.allowed_commands.end()) {
            return false;
        }
    }
    
    if (!rule.denied_commands.empty()) {
        std::string upper_cmd = command;
        std::transform(upper_cmd.begin(), upper_cmd.end(), upper_cmd.begin(), ::toupper);
        
        if (rule.denied_commands.find(upper_cmd) != rule.denied_commands.end()) {
            return false;
        }
    }
    
    return true;
}

PermissionLevel AuthManager::get_permission_level(const std::string& session_id) {
    if (session_id.empty()) {
        return PermissionLevel::GUEST;
    }
    
    std::shared_lock<std::shared_mutex> lock(mutex_);
    
    auto it = sessions_.find(session_id);
    if (it == sessions_.end()) {
        return PermissionLevel::GUEST;
    }
    
    auto user_it = users_.find(it->second.username);
    if (user_it == users_.end()) {
        return PermissionLevel::GUEST;
    }
    
    return user_it->second.level;
}

bool AuthManager::has_minimum_permission(const std::string& session_id, PermissionLevel required_level) {
    PermissionLevel current_level = get_permission_level(session_id);
    return static_cast<int>(current_level) >= static_cast<int>(required_level);
}

bool AuthManager::can_perform_operation(const std::string& session_id, OperationType op_type) {
    PermissionLevel level = get_permission_level(session_id);
    
    switch (op_type) {
        case OperationType::READ:
            return static_cast<int>(level) >= static_cast<int>(PermissionLevel::GUEST);
        case OperationType::WRITE:
        case OperationType::DELETE:
            return static_cast<int>(level) >= static_cast<int>(PermissionLevel::USER);
        case OperationType::ADMIN:
        case OperationType::PERSISTENCE:
            return static_cast<int>(level) >= static_cast<int>(PermissionLevel::ADMIN);
        case OperationType::MONITOR:
            return static_cast<int>(level) >= static_cast<int>(PermissionLevel::USER);
        default:
            return false;
    }
}

void AuthManager::set_permission_rule(PermissionLevel level, const PermissionRule& rule) {
    std::unique_lock<std::shared_mutex> lock(mutex_);
    rules_[level] = rule;
}

PermissionRule AuthManager::get_permission_rule(PermissionLevel level) {
    std::shared_lock<std::shared_mutex> lock(mutex_);
    auto it = rules_.find(level);
    if (it != rules_.end()) {
        return it->second;
    }
    return PermissionRule();
}

std::string AuthManager::get_stats() const {
    std::stringstream ss;
    ss << "Auth Stats:" << std::endl;
    ss << "  Total Users: " << users_.size() << std::endl;
    ss << "  Active Sessions: " << active_sessions_.load() << std::endl;
    ss << "  Total Logins: " << total_logins_.load() << std::endl;
    ss << "  Failed Logins: " << failed_logins_.load() << std::endl;
    ss << "  Session Timeout: " << session_timeout_ << " seconds" << std::endl;
    return ss.str();
}

void AuthManager::create_default_admin() {
    create_user("admin", "admin123", PermissionLevel::ADMIN);
}

void AuthManager::create_default_guest() {
    create_user("guest", "guest", PermissionLevel::GUEST);
}

void CommandPermissionMapper::initialize() {
    command_map_["GET"] = OperationType::READ;
    command_map_["MGET"] = OperationType::READ;
    command_map_["EXISTS"] = OperationType::READ;
    command_map_["TTL"] = OperationType::READ;
    command_map_["KEYS"] = OperationType::READ;
    command_map_["DBSIZE"] = OperationType::READ;
    command_map_["INFO"] = OperationType::MONITOR;
    command_map_["TIME"] = OperationType::READ;
    command_map_["ECHO"] = OperationType::READ;
    command_map_["PING"] = OperationType::READ;
    
    command_map_["SET"] = OperationType::WRITE;
    command_map_["MSET"] = OperationType::WRITE;
    command_map_["EXPIRE"] = OperationType::WRITE;
    command_map_["PERSIST"] = OperationType::WRITE;
    command_map_["SELECT"] = OperationType::WRITE;
    
    command_map_["DEL"] = OperationType::DELETE;
    command_map_["FLUSHDB"] = OperationType::DELETE;
    command_map_["FLUSHALL"] = OperationType::DELETE;
    
    command_map_["SAVE"] = OperationType::PERSISTENCE;
    command_map_["BGSAVE"] = OperationType::PERSISTENCE;
    command_map_["BGREWRITEAOF"] = OperationType::PERSISTENCE;
    command_map_["LASTSAVE"] = OperationType::PERSISTENCE;
    
    command_map_["CONFIG"] = OperationType::ADMIN;
    command_map_["SHUTDOWN"] = OperationType::ADMIN;
    command_map_["CLIENT"] = OperationType::ADMIN;
    command_map_["MONITOR"] = OperationType::ADMIN;
    command_map_["SLOWLOG"] = OperationType::ADMIN;
    
    command_map_["CLUSTER"] = OperationType::ADMIN;
    command_map_["SYNC"] = OperationType::ADMIN;
    command_map_["PSYNC"] = OperationType::ADMIN;
    
    command_map_["AUTH"] = OperationType::READ;
    command_map_["LOGIN"] = OperationType::READ;
    command_map_["LOGOUT"] = OperationType::READ;
    command_map_["WHOAMI"] = OperationType::READ;
    
    command_map_["QUIT"] = OperationType::READ;
}
