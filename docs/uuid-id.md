# UUID/ID 生成模块学习说明

> 权威基线：老师仓库固定提交 `0238559` 的 `code/server/common/utils.hpp`。本阶段建立全系统唯一 ID 生成模块，供后续所有服务使用；只实现生成器与高价值测试，不接入任何业务。

## 1. 它在系统中的位置

系统里大量字段需要"唯一标识"：`user_id`、`session_id`、`chat_session_id`、`file_id`、`event_id`、`request_id`。老师没有引入第三方 UUID 库，而是在 `common/utils.hpp` 里提供一个 `uuid()` 函数作为唯一 ID 的唯一来源：

| 使用点 | 生成什么 |
|---|---|
| 用户注册/手机注册 | `user_id` |
| 登录/手机登录 | `session_id`（Redis 会话键） |
| 短信验证码 | `code_id`（配合 `vcode()` 的 4 位数字） |
| 文件上传 | `file_id` |
| 好友申请/会话 | `event_id`、`chat_session_id` |
| 各 RPC 测试客户端 | `request_id` |

## 2. 老师实现（`utils.hpp`）

```cpp
std::string uuid() {
    std::random_device rd;                              // 设备随机数种子
    std::mt19937 generator(rd());
    std::uniform_int_distribution<int> distribution(0, 255);
    std::stringstream ss;
    for (int i = 0; i < 6; i++) {                       // 6 字节随机数 → 12 位 16 进制
        if (i == 2) ss << "-";                          // 第 3 字节前插一个短横线
        ss << std::setw(2) << std::setfill('0') << std::hex << distribution(generator);
    }
    ss << "-";                                          // 第二个短横线
    static std::atomic<short> idx(0);                   // 进程内原子计数器
    short tmp = idx.fetch_add(1);
    ss << std::setw(4) << std::setfill('0') << std::hex << tmp;   // 4 位 16 进制
    return ss.str();
}
```

输出格式：`xxxxxxxx-xxxxxxxx-xxxx`（16 位 16 进制：前 12 位随机 + 后 4 位计数器，2 个短横线，共 18 字符，如 `a1b2c3-d4e5f678-0000`）。另有 `vcode()`：`std::uniform_int_distribution<int>(0,9)` 生成 4 位随机数字验证码。

## 3. 边界与关键点

- **进程内唯一**：随机部分 + 原子计数器，单进程内单调不重复（计数器溢出为 16 位 `short`，`fetch_add` 回绕后与随机部分共同保证实际碰撞概率极低）；
- **不保证跨进程/跨服务唯一**：每个进程的计数器都从 0 开始，两个进程可能生成相同计数段；唯一性主要靠 48 位随机（12 位 hex = 6 字节）部分，碰撞概率足够低但不是零；
- **无外部依赖**：只用 `<random>`、`<atomic>`、`<iomanip>`、`<sstream>`，header-only 内联函数；
- **用途单一**：`uuid()` 只管"生成唯一字符串"，不关心业务语义；`vcode()` 是它的伴生验证码工具。

## 4. 本仓库实现方案

```text
common/id/include/im/id/uuid.h  # header-only：im::id::Uuid()、im::id::VerificationCode()，对齐老师实现
tests/uuid_test.cpp             # 3 项高价值测试
```

- 目标命名：`im_common_id` / `im::common_id`（INTERFACE 静态目标），供 `services/*` 复用；
- 实现与老师固定提交逐行对齐，保留简体中文函数尾注释；
- 测试覆盖：格式断言（18 字符、两个 `-`、hex 字符集）、进程内唯一性（批量生成无重复）、`VerificationCode()` 4 位数字。

## 5. 本次任务范围

输出学习说明、同步任务/路线文档；后续实现阶段在功能分支落地 `common/id/` + 测试并走 Linux 验收。不实现业务服务，不引入第三方 UUID 库，不修改已验收协议。
