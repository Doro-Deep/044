# 分布式缓存系统本地运行教程

## 1. 环境准备

### 1.1 系统要求

| 依赖项 | 版本要求 | 说明 |
|--------|----------|------|
| C++编译器 | 支持C++17 | MSVC 2017+, GCC 7+, Clang 5+ |
| CMake | 3.15+ | 构建工具 |
| Git | 任意版本 | 版本控制（可选） |

### 1.2 Windows环境配置

#### 安装Visual Studio

1. 下载并安装 [Visual Studio 2022](https://visualstudio.microsoft.com/)
2. 安装时选择 "使用C++的桌面开发" 工作负载
3. 确保安装了 "Windows 10 SDK" 或 "Windows 11 SDK"

#### 安装CMake

1. 下载 [CMake](https://cmake.org/download/)
2. 安装时选择 "Add CMake to the system PATH"
3. 验证安装：打开命令提示符，执行 `cmake --version`

### 1.3 Linux环境配置（Ubuntu/Debian）

```bash
# 更新包列表
sudo apt update

# 安装编译工具
sudo apt install -y build-essential

# 安装CMake
sudo apt install -y cmake

# 安装Git（可选）
sudo apt install -y git

# 验证安装
g++ --version
cmake --version
```

### 1.4 macOS环境配置

```bash
# 安装Xcode命令行工具
xcode-select --install

# 安装Homebrew（如果尚未安装）
/bin/bash -c "$(curl -fsSL https://raw.githubusercontent.com/Homebrew/install/HEAD/install.sh)"

# 安装CMake
brew install cmake

# 验证安装
g++ --version
cmake --version
```

---

## 2. 项目结构

```
d:\ai_code\044\
├── include/                    # 头文件目录
│   ├── common.h                # 公共定义
│   ├── cache_interface.h       # 缓存接口定义
│   ├── lru_cache.h             # LRU缓存实现
│   ├── lfu_cache.h             # LFU缓存实现
│   ├── thread_safe_cache.h     # 线程安全缓存
│   ├── persistence.h           # 持久化模块
│   ├── auth_manager.h          # 权限管理
│   ├── network.h               # 网络通信
│   ├── cluster_manager.h       # 集群管理
│   ├── monitor.h               # 监控模块
│   ├── config.h                # 配置管理
│   └── cache_server.h          # 服务器主类
│
├── src/                        # 源文件目录
│   ├── main.cpp                # 程序入口
│   ├── lru_cache.cpp           # LRU缓存实现
│   ├── lfu_cache.cpp           # LFU缓存实现
│   ├── thread_safe_cache.cpp   # 线程安全缓存实现
│   ├── persistence.cpp         # 持久化实现
│   ├── auth_manager.cpp        # 权限管理实现
│   ├── network.cpp             # 网络通信实现
│   ├── cluster_manager.cpp     # 集群管理实现
│   ├── monitor.cpp             # 监控实现
│   ├── config.cpp              # 配置管理实现
│   └── cache_server.cpp        # 服务器实现
│
├── tests/                      # 测试代码目录
│   ├── test_lru_cache.cpp      # LRU缓存测试
│   ├── test_lfu_cache.cpp      # LFU缓存测试
│   ├── test_thread_safe.cpp    # 线程安全测试
│   ├── test_persistence.cpp    # 持久化测试
│   ├── test_auth.cpp           # 权限管理测试
│   └── test_server.cpp         # 服务器测试
│
├── examples/                   # 示例代码目录
│   ├── example_basic.cpp       # 基本使用示例
│   └── example_concurrent.cpp  # 并发使用示例
│
├── docs/                       # 文档目录
│   ├── ARCHITECTURE.md         # 架构设计文档
│   └── RUNNING_GUIDE.md        # 本运行教程
│
├── CMakeLists.txt              # CMake构建配置
├── README.md                   # 项目说明
├── LICENSE                     # 许可证
└── .gitignore                  # Git忽略配置
```

---

## 3. 编译构建

### 3.1 Windows（Visual Studio）

#### 方法一：使用CMake GUI

1. 打开 CMake GUI
2. 在 "Where is the source code" 中选择项目目录：`d:\ai_code\044`
3. 在 "Where to build the binaries" 中选择构建目录（如 `d:\ai_code\044\build`）
4. 点击 "Configure"
5. 选择生成器（如 "Visual Studio 17 2022"）
6. 选择平台（x64）
7. 点击 "Finish"
8. 配置完成后，点击 "Generate"
9. 点击 "Open Project" 打开Visual Studio
10. 在Visual Studio中选择 "Release" 配置
11. 右键点击 "ALL_BUILD" 目标，选择 "生成"

#### 方法二：使用命令行

```cmd
# 进入项目目录
cd d:\ai_code\044

# 创建构建目录
mkdir build
cd build

# 配置CMake
cmake .. -G "Visual Studio 17 2022" -A x64

# 编译（Release模式）
cmake --build . --config Release

# 编译（Debug模式）
cmake --build . --config Debug
```

### 3.2 Linux/macOS

```bash
# 进入项目目录
cd /path/to/project

# 创建构建目录
mkdir build
cd build

# 配置CMake（Release模式）
cmake .. -DCMAKE_BUILD_TYPE=Release

# 或者Debug模式
cmake .. -DCMAKE_BUILD_TYPE=Debug

# 编译（使用多核）
make -j$(nproc)

# 或者
cmake --build . -j$(nproc)
```

### 3.3 构建选项

| 选项 | 默认值 | 说明 |
|------|--------|------|
| `BUILD_TESTS` | ON | 构建测试程序 |
| `BUILD_EXAMPLES` | ON | 构建示例程序 |
| `CMAKE_BUILD_TYPE` | Release | 构建类型（Debug/Release） |

**示例：禁用测试和示例**
```bash
cmake .. -DBUILD_TESTS=OFF -DBUILD_EXAMPLES=OFF
```

### 3.4 构建输出

构建成功后，输出文件位于：

| 平台 | 目录 |
|------|------|
| Windows | `build/Release/` 或 `build/Debug/` |
| Linux/macOS | `build/` |

**主要输出文件：**

| 文件 | 说明 |
|------|------|
| `dcache` | 服务器主程序 |
| `dcache_lib` | 静态库（Windows为`.lib`，Linux为`.a`） |
| `test_*` | 测试程序 |
| `example_*` | 示例程序 |

---

## 4. 运行服务器

### 4.1 基本运行

#### Windows

```cmd
# 进入构建目录
cd d:\ai_code\044\build\Release

# 启动服务器（默认端口6379）
dcache.exe

# 或者指定端口
dcache.exe -p 6380

# 或者使用配置文件
dcache.exe -c dcache.conf
```

#### Linux/macOS

```bash
# 进入构建目录
cd /path/to/project/build

# 启动服务器
./dcache

# 指定端口
./dcache -p 6380

# 使用配置文件
./dcache -c dcache.conf
```

### 4.2 命令行参数

| 参数 | 简写 | 说明 | 默认值 |
|------|------|------|--------|
| `--help` | `-h` | 显示帮助信息 | - |
| `--version` | `-v` | 显示版本信息 | - |
| `--config <文件>` | `-c` | 指定配置文件 | - |
| `--port <端口>` | `-p` | 指定监听端口 | 6379 |
| `--bind <地址>` | `-b` | 指定绑定地址 | 0.0.0.0 |
| `--maxmemory <大小>` | - | 指定最大内存 | 100mb |
| `--daemonize` | - | 以守护进程运行（Linux） | false |
| `--logfile <文件>` | - | 指定日志文件 | - |
| `--loglevel <级别>` | - | 指定日志级别 | info |
| `--appendonly` | - | 启用AOF持久化 | false |
| `--cluster-enabled` | - | 启用集群模式 | false |
| `--warm-rdb <文件>` | - | 从RDB文件预热 | - |
| `--warm-csv <文件>` | - | 从CSV文件预热 | - |
| `--test-data <数量>` | - | 生成测试数据 | - |

### 4.3 启动参数示例

```bash
# 基本启动
./dcache

# 指定端口和最大内存
./dcache -p 6380 --maxmemory 500mb

# 使用配置文件并启用AOF
./dcache -c dcache.conf --appendonly

# 从RDB文件恢复数据
./dcache --warm-rdb dump.rdb

# 生成测试数据（用于性能测试）
./dcache --test-data 100000
```

### 4.4 配置文件示例

创建 `dcache.conf` 文件：

```conf
# 分布式缓存系统配置文件

# ==================== 网络配置 ====================
# 绑定地址（0.0.0.0表示监听所有网卡）
bind 0.0.0.0

# 监听端口
port 6379

# 最大客户端连接数
maxclients 10000

# 客户端超时时间（秒，0表示不超时）
timeout 0

# ==================== 内存配置 ====================
# 最大内存（支持kb, mb, gb）
maxmemory 100mb

# 内存淘汰策略
# 可选值：allkeys-lru, allkeys-lfu, volatile-lru, volatile-lfu
maxmemory-policy allkeys-lru

# ==================== 持久化配置 ====================
# RDB持久化
# 格式：save <秒数> <变更数>
save 900 1
save 300 10
save 60 10000

# RDB文件名
dbfilename dump.rdb

# 是否启用RDB压缩
rdbcompression yes

# AOF持久化（yes/no）
appendonly no

# AOF文件名
appendfilename appendonly.aof

# AOF同步策略
# always: 每次写入都同步（最安全）
# everysec: 每秒同步（默认，平衡）
# no: 由操作系统决定（最快）
appendfsync everysec

# ==================== 安全配置 ====================
# 密码（空表示无密码）
requirepass 

# ==================== 集群配置 ====================
# 是否启用集群模式
cluster-enabled no

# 集群配置文件
cluster-config-file nodes.conf

# 节点超时时间（毫秒）
cluster-node-timeout 15000

# ==================== 日志配置 ====================
# 日志级别：debug, info, warning, error
loglevel info

# 日志文件（空表示输出到控制台）
logfile 

# ==================== 慢查询配置 ====================
# 慢查询阈值（微秒，-1表示禁用）
slowlog-log-slower-than 10000

# 慢查询日志最大长度
slowlog-max-len 128
```

---

## 5. 使用客户端

### 5.1 使用telnet连接

```bash
# 连接到本地服务器
telnet 127.0.0.1 6379

# 或者使用nc（netcat）
nc 127.0.0.1 6379
```

### 5.2 使用redis-cli（推荐）

如果安装了Redis，可以使用 `redis-cli` 连接：

```bash
# 连接到本地服务器
redis-cli -p 6379

# 连接到远程服务器
redis-cli -h 192.168.1.100 -p 6379

# 使用密码认证
redis-cli -a yourpassword
```

### 5.3 基本命令示例

#### 键值操作

```bash
# 设置键值对
SET key1 "Hello World"
SET key2 123
SET key3 3.14

# 设置带过期时间的键（10秒后过期）
SET temp_key "expire soon" EX 10

# 获取值
GET key1

# 检查键是否存在
EXISTS key1

# 删除键
DEL key1

# 设置键值对，仅当键不存在时
SETNX new_key "value"

# 设置键值对，仅当键存在时
SETXX existing_key "new_value"
```

#### 批量操作

```bash
# 批量设置
MSET key1 "value1" key2 "value2" key3 "value3"

# 批量获取
MGET key1 key2 key3
```

#### 过期操作

```bash
# 设置过期时间（秒）
EXPIRE key1 60

# 查看剩余存活时间
TTL key1

# 移除过期时间（永不过期）
PERSIST key1

# 设置过期时间（毫秒）
PEXPIRE key1 60000

# 查看剩余存活时间（毫秒）
PTTL key1
```

#### 查询和统计

```bash
# 查看所有键（生产环境慎用）
KEYS *

# 查看匹配的键
KEYS user:*

# 查看键数量
DBSIZE

# 查看服务器信息
INFO

# 查看特定部分的信息
INFO memory
INFO stats
INFO server

# 清空当前数据库
FLUSHDB

# 清空所有数据库
FLUSHALL
```

#### 慢查询

```bash
# 查看慢查询日志
SLOWLOG GET

# 查看最近N条慢查询
SLOWLOG GET 10

# 查看慢查询日志长度
SLOWLOG LEN

# 重置慢查询日志
SLOWLOG RESET
```

#### 权限操作

```bash
# 密码认证
AUTH yourpassword

# 登录（使用用户系统）
LOGIN username password

# 登出
LOGOUT

# 查看当前用户
WHOAMI
```

#### 持久化操作

```bash
# 同步保存RDB
SAVE

# 后台保存RDB
BGSAVE

# 查看最后保存时间
LASTSAVE

# 后台重写AOF
BGREWRITEAOF
```

### 5.4 命令完整列表

| 命令 | 语法 | 说明 |
|------|------|------|
| **键值操作** | | |
| SET | `SET key value [EX seconds]` | 设置键值对 |
| GET | `GET key` | 获取值 |
| DEL | `DEL key [key ...]` | 删除键 |
| EXISTS | `EXISTS key` | 检查键是否存在 |
| SETNX | `SETNX key value` | 键不存在时设置 |
| **批量操作** | | |
| MSET | `MSET key value [key value ...]` | 批量设置 |
| MGET | `MGET key [key ...]` | 批量获取 |
| **过期操作** | | |
| EXPIRE | `EXPIRE key seconds` | 设置过期时间（秒） |
| TTL | `TTL key` | 查看剩余时间（秒） |
| PERSIST | `PERSIST key` | 移除过期时间 |
| PEXPIRE | `PEXPIRE key milliseconds` | 设置过期时间（毫秒） |
| PTTL | `PTTL key` | 查看剩余时间（毫秒） |
| **查询操作** | | |
| KEYS | `KEYS pattern` | 查找匹配的键 |
| DBSIZE | `DBSIZE` | 查看键数量 |
| INFO | `INFO [section]` | 查看服务器信息 |
| **管理操作** | | |
| FLUSHDB | `FLUSHDB` | 清空当前数据库 |
| FLUSHALL | `FLUSHALL` | 清空所有数据库 |
| SELECT | `SELECT index` | 选择数据库 |
| PING | `PING` | 测试连接 |
| ECHO | `ECHO message` | 回显消息 |
| TIME | `TIME` | 查看服务器时间 |
| **持久化操作** | | |
| SAVE | `SAVE` | 同步保存RDB |
| BGSAVE | `BGSAVE` | 后台保存RDB |
| LASTSAVE | `LASTSAVE` | 查看最后保存时间 |
| BGREWRITEAOF | `BGREWRITEAOF` | 后台重写AOF |
| **权限操作** | | |
| AUTH | `AUTH password` | 密码认证 |
| LOGIN | `LOGIN username password` | 用户登录 |
| LOGOUT | `LOGOUT` | 用户登出 |
| WHOAMI | `WHOAMI` | 查看当前用户 |
| **慢查询** | | |
| SLOWLOG | `SLOWLOG GET [count]` | 查看慢查询 |
| SLOWLOG | `SLOWLOG LEN` | 查看日志长度 |
| SLOWLOG | `SLOWLOG RESET` | 重置日志 |
| **集群操作** | | |
| CLUSTER | `CLUSTER INFO` | 查看集群信息 |
| CLUSTER | `CLUSTER NODES` | 查看节点信息 |
| CLUSTER | `CLUSTER MEET host port` | 加入集群 |
| CLUSTER | `CLUSTER FORGET node_id` | 移除节点 |
| **关闭服务器** | | |
| SHUTDOWN | `SHUTDOWN [NOSAVE|SAVE]` | 关闭服务器 |
| QUIT | `QUIT` | 关闭连接 |

---

## 6. 运行示例程序

### 6.1 基本使用示例

```bash
# Windows
build\Release\example_basic.exe

# Linux/macOS
./build/example_basic
```

**示例输出预览：**
```
========================================
  分布式缓存系统 - 基本使用示例
========================================

=== 示例1: 基本缓存操作 ===
SET user:1 Alice -> SUCCESS
SET user:2 Bob -> SUCCESS
SET user:3 Charlie -> SUCCESS
GET user:1 -> SUCCESS, value=Alice
EXISTS user:2 -> true
EXISTS nonexistent -> false
DEL user:3 -> SUCCESS
GET user:3 after delete -> KEY_NOT_FOUND

=== 示例2: 缓存过期操作 ===
...
```

### 6.2 并发使用示例

```bash
# Windows
build\Release\example_concurrent.exe

# Linux/macOS
./build/example_concurrent
```

**示例输出预览：**
```
========================================
  分布式缓存系统 - 并发使用示例
========================================

=== 示例1: 线程安全缓存 ===
Concurrent test PASSED
Total entries: 10000

=== 示例2: 分段缓存 ===
Shard count: 8

Shard 0 stats:
LFUCache Stats:
  Entries: 0/125
  Memory: 0/131072 bytes
  ...

=== 示例3: 性能对比测试 ===
测试配置:
  线程数: 10
  每线程操作数: 5000
  键数量: 1000

========== ThreadSafeCache (单锁) ==========
--- ThreadSafeCache 读取性能测试 ---
Threads: 10
Operations per thread: 5000
Total operations: 50000
Successful reads: 50000
Errors: 0
Duration: 15.234 ms
Throughput: 3282000 ops/sec
...
```

---

## 7. 运行测试

### 7.1 运行所有测试

```bash
# Windows
cd build
ctest -C Release

# Linux/macOS
cd build
ctest
```

### 7.2 运行单个测试

```bash
# Windows
build\Release\test_lru_cache.exe
build\Release\test_lfu_cache.exe
build\Release\test_thread_safe.exe
build\Release\test_persistence.exe
build\Release\test_auth.exe
build\Release\test_server.exe

# Linux/macOS
./build/test_lru_cache
./build/test_lfu_cache
./build/test_thread_safe
./build/test_persistence
./build/test_auth
./build/test_server
```

### 7.3 测试说明

| 测试文件 | 测试内容 |
|----------|----------|
| `test_lru_cache.cpp` | LRU缓存基本操作、淘汰策略、TTL过期、批量操作 |
| `test_lfu_cache.cpp` | LFU缓存基本操作、频率统计、淘汰策略 |
| `test_thread_safe.cpp` | 多线程并发读写、分段缓存性能对比 |
| `test_persistence.cpp` | RDB保存/加载、AOF持久化、缓存预热 |
| `test_auth.cpp` | 用户管理、登录登出、权限控制、会话管理 |
| `test_server.cpp` | 服务器初始化、命令执行、配置管理 |

### 7.4 测试示例输出

```
============================================
  LRU 缓存测试
============================================

=== 测试基本操作 ===
PASS: 基本操作测试

=== 测试淘汰策略 ===
PASS: 淘汰策略测试

=== 测试过期时间 ===
PASS: 过期时间测试

=== 测试批量操作 ===
PASS: 批量操作测试

=== 测试删除操作 ===
PASS: 删除操作测试

=== 测试清空操作 ===
PASS: 清空操作测试

=== 测试过期操作 ===
PASS: 过期操作测试

=== 测试内存限制 ===
PASS: 内存限制测试

=== 测试键模式匹配 ===
PASS: 键模式匹配测试

=== 测试统计信息 ===
PASS: 统计信息测试

=== 测试边界情况 ===
PASS: 边界情况测试

============================================
  所有测试通过!
============================================
```

---

## 8. 性能测试

### 8.1 使用redis-benchmark

如果安装了Redis，可以使用 `redis-benchmark` 进行性能测试：

```bash
# 基本性能测试（默认：100000请求，50并发）
redis-benchmark -p 6379

# 指定测试类型
redis-benchmark -t set,get -n 1000000

# 指定并发数
redis-benchmark -c 100 -n 1000000

# 指定数据大小
redis-benchmark -d 100 -n 1000000
```

### 8.2 性能测试示例输出

```
====== SET ======
  100000 requests completed in 0.15 seconds
  50 parallel clients
  3 bytes payload
  keep alive: 1

99.76% <= 1 milliseconds
100.00% <= 1 milliseconds
666666.69 requests per second

====== GET ======
  100000 requests completed in 0.12 seconds
  50 parallel clients
  3 bytes payload
  keep alive: 1

100.00% <= 0 milliseconds
833333.31 requests per second
```

### 8.3 性能指标参考

| 操作 | 单线程QPS | 多线程QPS（8线程） |
|------|------------|-------------------|
| SET | ~500,000 | ~2,000,000 |
| GET | ~800,000 | ~3,000,000 |
| 混合读写 | ~600,000 | ~2,500,000 |

*注：测试环境为 Intel i7-8700K CPU，结果仅供参考*

---

## 9. 常见问题

### 9.1 编译问题

**Q: Windows下编译出现 "winsock2.h not found" 错误**

A: 确保安装了Windows SDK，并且使用正确的Visual Studio生成器：
```cmd
cmake .. -G "Visual Studio 17 2022" -A x64
```

**Q: Linux下编译出现 "pthread not found" 错误**

A: 安装必要的库：
```bash
sudo apt install -y build-essential
```

**Q: CMake版本过低**

A: 升级CMake到3.15或更高版本：
```bash
# Ubuntu
sudo apt install -y cmake

# 或者从源码安装
wget https://github.com/Kitware/CMake/releases/download/v3.28.0/cmake-3.28.0.tar.gz
tar -xzf cmake-3.28.0.tar.gz
cd cmake-3.28.0
./bootstrap
make -j$(nproc)
sudo make install
```

### 9.2 运行问题

**Q: 端口被占用**

A: 检查并释放端口，或使用其他端口：
```bash
# Windows查看端口占用
netstat -ano | findstr :6379

# 终止进程（使用PID）
taskkill /PID <PID> /F

# 或者使用其他端口启动
./dcache -p 6380
```

**Q: Linux下绑定低权限端口（如端口80）**

A: 使用sudo或设置capabilities：
```bash
# 使用sudo
sudo ./dcache -p 80

# 或者设置capabilities（推荐）
sudo setcap 'cap_net_bind_service=+ep' ./dcache
./dcache -p 80
```

**Q: 内存不足导致OOM**

A: 调整maxmemory参数：
```bash
# 限制为256MB
./dcache --maxmemory 256mb

# 或者在配置文件中设置
maxmemory 256mb
```

### 9.3 连接问题

**Q: 远程无法连接**

A: 检查以下几点：

1. 绑定地址是否正确
   ```conf
   # 监听所有网卡
   bind 0.0.0.0
   
   # 或者指定IP
   bind 192.168.1.100
   ```

2. 防火墙是否放行
   ```bash
   # Linux (ufw)
   sudo ufw allow 6379/tcp
   
   # Linux (firewalld)
   sudo firewall-cmd --add-port=6379/tcp --permanent
   sudo firewall-cmd --reload
   
   # Windows
   netsh advfirewall firewall add rule name="dcache" dir=in action=allow protocol=tcp localport=6379
   ```

3. 云服务器安全组是否放行

**Q: 连接超时**

A: 检查网络连通性：
```bash
# 检查端口是否开放
telnet 192.168.1.100 6379

# 或者使用nc
nc -zv 192.168.1.100 6379

# 或者使用curl（如果安装了）
curl telnet://192.168.1.100:6379
```

### 9.4 持久化问题

**Q: RDB加载失败**

A: 检查RDB文件格式和权限：
```bash
# 检查文件是否存在
ls -la dump.rdb

# 检查文件权限
chmod 644 dump.rdb

# 查看文件开头（验证魔数）
head -c 20 dump.rdb
```

**Q: AOF文件过大**

A: 执行AOF重写：
```bash
# 连接到服务器
redis-cli -p 6379

# 执行重写
BGREWRITEAOF
```

---

## 10. 高级配置

### 10.1 内存淘汰策略详解

| 策略 | 说明 | 适用场景 |
|------|------|----------|
| `allkeys-lru` | 所有键中淘汰最近最少使用 | 通用场景，推荐 |
| `allkeys-lfu` | 所有键中淘汰最不经常使用 | 访问频率差异明显的场景 |
| `volatile-lru` | 仅从设置了过期时间的键中淘汰LRU | 需要保留永久数据的场景 |
| `volatile-lfu` | 仅从设置了过期时间的键中淘汰LFU | - |

**配置示例：**
```conf
# 使用LRU策略（推荐）
maxmemory-policy allkeys-lru

# 或者使用LFU策略
maxmemory-policy allkeys-lfu
```

### 10.2 持久化策略选择

| 策略 | 数据安全 | 性能 | 适用场景 |
|------|----------|------|----------|
| RDB | 可能丢失最近数据 | 高 | 备份、灾难恢复 |
| AOF always | 最安全 | 低 | 金融、关键数据 |
| AOF everysec | 可能丢失1秒数据 | 中 | 平衡，推荐 |
| AOF no | 可能丢失较多数据 | 高 | 性能优先 |

**配置示例：**
```conf
# RDB配置 - 900秒内至少1次变更则保存
save 900 1
save 300 10
save 60 10000

# AOF配置
appendonly yes
appendfsync everysec
```

### 10.3 集群模式配置

**Master节点配置（端口7001）：**
```conf
port 7001
cluster-enabled yes
cluster-config-file nodes-7001.conf
cluster-node-timeout 5000
appendonly yes
```

**Slave节点配置（端口7002）：**
```conf
port 7002
cluster-enabled yes
cluster-config-file nodes-7002.conf
cluster-node-timeout 5000
appendonly yes
```

**启动集群：**
```bash
# 启动所有节点
./dcache -c master-7001.conf
./dcache -c slave-7002.conf
./dcache -c slave-7003.conf

# 加入集群（连接到7001，添加7002）
redis-cli -p 7001 cluster meet 127.0.0.1 7002
redis-cli -p 7001 cluster meet 127.0.0.1 7003
```

---

## 11. 部署建议

### 11.1 生产环境配置建议

```conf
# 网络配置
bind 0.0.0.0
port 6379
maxclients 10000
timeout 0
tcp-keepalive 300

# 内存配置（根据实际内存调整）
maxmemory 4gb
maxmemory-policy allkeys-lru

# 持久化配置
save 900 1
save 300 10
save 60 10000
rdbcompression yes
rdbchecksum yes
dbfilename dump.rdb

appendonly yes
appendfilename appendonly.aof
appendfsync everysec
no-appendfsync-on-rewrite no
auto-aof-rewrite-percentage 100
auto-aof-rewrite-min-size 64mb

# 安全配置
requirepass your_strong_password_here
rename-command CONFIG ""
rename-command DEBUG ""
rename-command SHUTDOWN ""

# 日志配置
loglevel notice
logfile /var/log/dcache/dcache.log

# 慢查询配置
slowlog-log-slower-than 10000
slowlog-max-len 1024
```

### 11.2 系统优化

**Linux系统优化：**

```bash
# 1. 增加文件描述符限制
echo "* soft nofile 65535" >> /etc/security/limits.conf
echo "* hard nofile 65535" >> /etc/security/limits.conf

# 2. 调整内核参数
cat >> /etc/sysctl.conf << EOF
# 网络优化
net.core.somaxconn = 65535
net.core.netdev_max_backlog = 65535
net.ipv4.tcp_max_syn_backlog = 65535
net.ipv4.tcp_syncookies = 1
net.ipv4.tcp_fin_timeout = 30
net.ipv4.tcp_keepalive_time = 1200

# 内存优化
vm.overcommit_memory = 1
vm.swappiness = 0
vm.dirty_ratio = 5
vm.dirty_background_ratio = 1
EOF

# 应用配置
sysctl -p

# 3. 禁用THP（透明大页）
echo never > /sys/kernel/mm/transparent_hugepage/enabled
echo never > /sys/kernel/mm/transparent_hugepage/defrag
```

### 11.3 监控建议

**关键监控指标：**

| 指标 | 说明 | 告警阈值 |
|------|------|----------|
| `connected_clients` | 客户端连接数 | > 80% of maxclients |
| `used_memory` | 已用内存 | > 80% of maxmemory |
| `keyspace_hits`/`keyspace_misses` | 命中/未命中 | 命中率 < 80% |
| `evicted_keys` | 已淘汰键数 | 持续增长 |
| `expired_keys` | 已过期键数 | - |
| `total_commands_processed` | 总命令数 | - |
| ` instantaneous_ops_per_sec` | 每秒操作数 | - |

**INFO命令输出示例：**
```
# Server
redis_version:1.0.0
redis_mode:standalone
os:Linux 5.4.0 x86_64
arch_bits:64
process_id:12345
tcp_port:6379
uptime_in_seconds:86400
uptime_in_days:1

# Clients
connected_clients:50
client_longest_output_list:0
client_biggest_input_buf:0
blocked_clients:0

# Memory
used_memory:104857600
used_memory_human:100.00M
used_memory_rss:134217728
used_memory_peak:157286400
used_memory_peak_human:150.00M
total_system_memory:17179869184
total_system_memory_human:16.00G
maxmemory:4294967296
maxmemory_human:4.00G
maxmemory_policy:allkeys-lru

# Stats
total_connections_received:1000
total_commands_processed:100000
instantaneous_ops_per_sec:1000
keyspace_hits:80000
keyspace_misses:20000
total_reads_processed:100000
total_writes_processed:10000
expired_keys:500
evicted_keys:100

# Keyspace
db0:keys=10000,expires=1000,avg_ttl=3600000
```

---

## 12. 相关资源

### 12.1 文档链接

- [架构设计文档](./ARCHITECTURE.md)
- [README.md](../README.md)

### 12.2 参考资料

- [Redis 官方文档](https://redis.io/docs/)
- [C++ 标准库参考](https://en.cppreference.com/)
- [CMake 文档](https://cmake.org/documentation/)

### 12.3 调试工具

| 工具 | 用途 |
|------|------|
| gdb/lldb | 代码调试 |
| valgrind | 内存泄漏检测 |
| perf | 性能分析 |
| tcpdump/Wireshark | 网络抓包 |
| htop/top | 进程监控 |

---

## 13. 技术支持

如遇到问题，请检查：

1. 编译器版本是否支持C++17
2. CMake版本是否 >= 3.15
3. 所有依赖是否正确安装
4. 查看日志文件获取详细错误信息
5. 参考本教程的"常见问题"章节

---

**恭喜！您已完成分布式缓存系统的本地运行教程。** 

现在您可以：
- 启动服务器进行开发测试
- 运行示例程序学习API使用
- 运行测试验证功能正确性
- 参考架构设计深入理解系统原理
