/**
 * @file test_auth.cpp
 * @brief 权限管理测试
 * @author Distributed Cache System
 * @date 2024
 */

#include "auth_manager.h"
#include <iostream>
#include <cassert>
#include <thread>
#include <chrono>

void test_create_user() {
    std::cout << "=== 测试创建用户 ===" << std::endl;
    
    AuthManager auth;
    
    StatusCode status = auth.create_user("testuser", "password123", PermissionLevel::USER);
    assert(status == StatusCode::SUCCESS);
    
    status = auth.create_user("testuser", "anotherpass", PermissionLevel::USER);
    assert(status == StatusCode::KEY_EXISTS);
    
    status = auth.create_user("", "password", PermissionLevel::USER);
    assert(status == StatusCode::INVALID_ARGUMENT);
    
    std::cout << "PASS: 创建用户测试" << std::endl;
}

void test_login_logout() {
    std::cout << "=== 测试登录登出 ===" << std::endl;
    
    AuthManager auth;
    auth.create_user("user1", "pass1", PermissionLevel::USER);
    
    std::string session = auth.login("user1", "pass1");
    assert(!session.empty());
    
    bool valid = auth.validate_session(session);
    assert(valid == true);
    
    std::string invalid_session = auth.login("user1", "wrongpass");
    assert(invalid_session.empty());
    
    invalid_session = auth.login("nonexistent", "pass");
    assert(invalid_session.empty());
    
    StatusCode status = auth.logout(session);
    assert(status == StatusCode::SUCCESS);
    
    valid = auth.validate_session(session);
    assert(valid == false);
    
    std::cout << "PASS: 登录登出测试" << std::endl;
}

void test_permission_levels() {
    std::cout << "=== 测试权限级别 ===" << std::endl;
    
    AuthManager auth;
    auth.create_user("admin", "adminpass", PermissionLevel::ADMIN);
    auth.create_user("user", "userpass", PermissionLevel::USER);
    auth.create_user("guest", "guestpass", PermissionLevel::GUEST);
    
    std::string admin_session = auth.login("admin", "adminpass");
    std::string user_session = auth.login("user", "userpass");
    std::string guest_session = auth.login("guest", "guestpass");
    
    assert(auth.has_minimum_permission(admin_session, PermissionLevel::GUEST) == true);
    assert(auth.has_minimum_permission(admin_session, PermissionLevel::USER) == true);
    assert(auth.has_minimum_permission(admin_session, PermissionLevel::ADMIN) == true);
    assert(auth.has_minimum_permission(admin_session, PermissionLevel::SUPER_ADMIN) == false);
    
    assert(auth.has_minimum_permission(user_session, PermissionLevel::GUEST) == true);
    assert(auth.has_minimum_permission(user_session, PermissionLevel::USER) == true);
    assert(auth.has_minimum_permission(user_session, PermissionLevel::ADMIN) == false);
    
    assert(auth.has_minimum_permission(guest_session, PermissionLevel::GUEST) == true);
    assert(auth.has_minimum_permission(guest_session, PermissionLevel::USER) == false);
    
    assert(auth.has_minimum_permission("", PermissionLevel::GUEST) == false);
    
    std::cout << "PASS: 权限级别测试" << std::endl;
}

void test_operation_permissions() {
    std::cout << "=== 测试操作权限 ===" << std::endl;
    
    AuthManager auth;
    auth.create_user("admin", "adminpass", PermissionLevel::ADMIN);
    auth.create_user("user", "userpass", PermissionLevel::USER);
    auth.create_user("guest", "guestpass", PermissionLevel::GUEST);
    
    std::string admin_session = auth.login("admin", "adminpass");
    std::string user_session = auth.login("user", "userpass");
    std::string guest_session = auth.login("guest", "guestpass");
    
    assert(auth.can_perform_operation(admin_session, OperationType::READ) == true);
    assert(auth.can_perform_operation(admin_session, OperationType::WRITE) == true);
    assert(auth.can_perform_operation(admin_session, OperationType::DELETE) == true);
    assert(auth.can_perform_operation(admin_session, OperationType::ADMIN) == true);
    assert(auth.can_perform_operation(admin_session, OperationType::MONITOR) == true);
    assert(auth.can_perform_operation(admin_session, OperationType::PERSISTENCE) == true);
    
    assert(auth.can_perform_operation(user_session, OperationType::READ) == true);
    assert(auth.can_perform_operation(user_session, OperationType::WRITE) == true);
    assert(auth.can_perform_operation(user_session, OperationType::DELETE) == true);
    assert(auth.can_perform_operation(user_session, OperationType::ADMIN) == false);
    assert(auth.can_perform_operation(user_session, OperationType::MONITOR) == true);
    assert(auth.can_perform_operation(user_session, OperationType::PERSISTENCE) == false);
    
    assert(auth.can_perform_operation(guest_session, OperationType::READ) == true);
    assert(auth.can_perform_operation(guest_session, OperationType::WRITE) == false);
    assert(auth.can_perform_operation(guest_session, OperationType::DELETE) == false);
    assert(auth.can_perform_operation(guest_session, OperationType::ADMIN) == false);
    assert(auth.can_perform_operation(guest_session, OperationType::MONITOR) == false);
    assert(auth.can_perform_operation(guest_session, OperationType::PERSISTENCE) == false);
    
    std::cout << "PASS: 操作权限测试" << std::endl;
}

void test_session_timeout() {
    std::cout << "=== 测试会话超时 ===" << std::endl;
    
    AuthManager auth;
    auth.set_session_timeout(1);
    auth.create_user("timeout_user", "pass", PermissionLevel::USER);
    
    std::string session = auth.login("timeout_user", "pass");
    assert(!session.empty());
    
    bool valid = auth.validate_session(session);
    assert(valid == true);
    
    std::this_thread::sleep_for(std::chrono::seconds(2));
    
    valid = auth.validate_session(session);
    assert(valid == false);
    
    std::cout << "PASS: 会话超时测试" << std::endl;
}

void test_session_refresh() {
    std::cout << "=== 测试会话刷新 ===" << std::endl;
    
    AuthManager auth;
    auth.set_session_timeout(2);
    auth.create_user("refresh_user", "pass", PermissionLevel::USER);
    
    std::string session = auth.login("refresh_user", "pass");
    
    std::this_thread::sleep_for(std::chrono::seconds(1));
    
    StatusCode status = auth.refresh_session(session);
    assert(status == StatusCode::SUCCESS);
    
    std::this_thread::sleep_for(std::chrono::seconds(1));
    
    bool valid = auth.validate_session(session);
    assert(valid == true);
    
    std::cout << "PASS: 会话刷新测试" << std::endl;
}

void test_get_username() {
    std::cout << "=== 测试获取用户名 ===" << std::endl;
    
    AuthManager auth;
    auth.create_user("username_test", "pass", PermissionLevel::USER);
    
    std::string session = auth.login("username_test", "pass");
    
    std::string username = auth.get_username_by_session(session);
    assert(username == "username_test");
    
    username = auth.get_username_by_session("invalid_session");
    assert(username.empty());
    
    std::cout << "PASS: 获取用户名测试" << std::endl;
}

void test_list_users() {
    std::cout << "=== 测试列出用户 ===" << std::endl;
    
    AuthManager auth;
    
    auto users = auth.list_users();
    assert(users.empty());
    
    auth.create_user("user1", "pass1", PermissionLevel::USER);
    auth.create_user("user2", "pass2", PermissionLevel::ADMIN);
    
    users = auth.list_users();
    assert(users.size() == 2);
    
    bool found_user1 = false;
    bool found_user2 = false;
    for (const auto& user : users) {
        if (user == "user1") found_user1 = true;
        if (user == "user2") found_user2 = true;
    }
    assert(found_user1 == true);
    assert(found_user2 == true);
    
    std::cout << "PASS: 列出用户测试" << std::endl;
}

void test_delete_user() {
    std::cout << "=== 测试删除用户 ===" << std::endl;
    
    AuthManager auth;
    auth.create_user("delete_me", "pass", PermissionLevel::USER);
    
    auto users = auth.list_users();
    assert(users.size() == 1);
    
    StatusCode status = auth.delete_user("delete_me");
    assert(status == StatusCode::SUCCESS);
    
    users = auth.list_users();
    assert(users.empty());
    
    status = auth.delete_user("nonexistent");
    assert(status == StatusCode::KEY_NOT_FOUND);
    
    std::cout << "PASS: 删除用户测试" << std::endl;
}

void test_change_password() {
    std::cout << "=== 测试修改密码 ===" << std::endl;
    
    AuthManager auth;
    auth.create_user("pwd_user", "oldpass", PermissionLevel::USER);
    
    StatusCode status = auth.change_password("pwd_user", "oldpass", "newpass");
    assert(status == StatusCode::SUCCESS);
    
    std::string session = auth.login("pwd_user", "newpass");
    assert(!session.empty());
    
    session = auth.login("pwd_user", "oldpass");
    assert(session.empty());
    
    status = auth.change_password("pwd_user", "wrongpass", "anotherpass");
    assert(status == StatusCode::PERMISSION_DENIED);
    
    std::cout << "PASS: 修改密码测试" << std::endl;
}

void test_change_permission() {
    std::cout << "=== 测试修改权限 ===" << std::endl;
    
    AuthManager auth;
    auth.create_user("perm_user", "pass", PermissionLevel::USER);
    
    std::string session = auth.login("perm_user", "pass");
    
    assert(auth.has_minimum_permission(session, PermissionLevel::ADMIN) == false);
    
    StatusCode status = auth.change_permission_level("perm_user", PermissionLevel::ADMIN);
    assert(status == StatusCode::SUCCESS);
    
    auth.logout(session);
    session = auth.login("perm_user", "pass");
    
    assert(auth.has_minimum_permission(session, PermissionLevel::ADMIN) == true);
    
    std::cout << "PASS: 修改权限测试" << std::endl;
}

void test_default_users() {
    std::cout << "=== 测试默认用户 ===" << std::endl;
    
    AuthManager auth;
    auth.create_default_admin();
    auth.create_default_guest();
    
    std::string admin_session = auth.login("admin", "admin123");
    assert(!admin_session.empty());
    assert(auth.has_minimum_permission(admin_session, PermissionLevel::ADMIN) == true);
    
    std::string guest_session = auth.login("guest", "guest");
    assert(!guest_session.empty());
    assert(auth.has_minimum_permission(guest_session, PermissionLevel::GUEST) == true);
    assert(auth.has_minimum_permission(guest_session, PermissionLevel::USER) == false);
    
    std::cout << "PASS: 默认用户测试" << std::endl;
}

void test_command_permission_mapper() {
    std::cout << "=== 测试命令权限映射 ===" << std::endl;
    
    OperationType type;
    
    type = CommandPermissionMapper::get_operation_type("GET");
    assert(type == OperationType::READ);
    
    type = CommandPermissionMapper::get_operation_type("SET");
    assert(type == OperationType::WRITE);
    
    type = CommandPermissionMapper::get_operation_type("DEL");
    assert(type == OperationType::DELETE);
    
    type = CommandPermissionMapper::get_operation_type("SAVE");
    assert(type == OperationType::PERSISTENCE);
    
    type = CommandPermissionMapper::get_operation_type("CONFIG");
    assert(type == OperationType::ADMIN);
    
    type = CommandPermissionMapper::get_operation_type("INFO");
    assert(type == OperationType::MONITOR);
    
    type = CommandPermissionMapper::get_operation_type("UNKNOWN");
    assert(type == OperationType::READ);
    
    std::cout << "PASS: 命令权限映射测试" << std::endl;
}

void test_auth_stats() {
    std::cout << "=== 测试认证统计 ===" << std::endl;
    
    AuthManager auth;
    auth.create_default_admin();
    
    std::string session1 = auth.login("admin", "admin123");
    std::string session2 = auth.login("admin", "wrongpass");
    
    std::string stats = auth.get_stats();
    assert(!stats.empty());
    
    assert(auth.get_active_session_count() == 1);
    
    auth.logout(session1);
    assert(auth.get_active_session_count() == 0);
    
    std::cout << "PASS: 认证统计测试" << std::endl;
}

void test_set_user_active() {
    std::cout << "=== 测试启用/禁用用户 ===" << std::endl;
    
    AuthManager auth;
    auth.create_user("active_test", "pass", PermissionLevel::USER);
    
    std::string session = auth.login("active_test", "pass");
    assert(!session.empty());
    auth.logout(session);
    
    auth.set_user_active("active_test", false);
    
    session = auth.login("active_test", "pass");
    assert(session.empty());
    
    auth.set_user_active("active_test", true);
    
    session = auth.login("active_test", "pass");
    assert(!session.empty());
    
    std::cout << "PASS: 启用/禁用用户测试" << std::endl;
}

int main() {
    std::cout << "============================================" << std::endl;
    std::cout << "  权限管理测试" << std::endl;
    std::cout << "============================================" << std::endl;
    
    try {
        test_create_user();
        test_login_logout();
        test_permission_levels();
        test_operation_permissions();
        test_session_timeout();
        test_session_refresh();
        test_get_username();
        test_list_users();
        test_delete_user();
        test_change_password();
        test_change_permission();
        test_default_users();
        test_command_permission_mapper();
        test_auth_stats();
        test_set_user_active();
        
        std::cout << "\n============================================" << std::endl;
        std::cout << "  所有测试通过!" << std::endl;
        std::cout << "============================================" << std::endl;
        
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "测试失败: " << e.what() << std::endl;
        return 1;
    } catch (...) {
        std::cerr << "测试失败: 未知错误" << std::endl;
        return 1;
    }
}
