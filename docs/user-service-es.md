# 阶段 4 第二项：独立验证 Elasticsearch 客户端与用户索引

## 1. 本任务位置

正式用户管理服务的数据层共三块，按课程顺序逐个验证：

1. MySQL/ODB（`common/odb/`，已闭环，CTest 107/107）；
2. **Elasticsearch 用户索引（本任务）**：验证 ES 客户端连接、用户索引创建、文档写入与查询闭环；
3. Redis 会话和在线状态（下一任务）。

本任务不实现注册/登录业务，不接入 Redis/短信，只落地 `common/es/` 的客户端工厂与 `UserIndex`（对齐老师 `ESUser`）。

## 2. 老师 ES 层三件套

权威来源：固定提交 `0238559` 的 `code/server/common/data_es.hpp` 与 `icsearch.hpp`，以及 `user_server.cc` 的 `usb.make_es_object({FLAGS_es_host})` 和 conf 的 `-es_host=...`。

### 2.1 icsearch.hpp：链式构造器

老师用四个类把 ES 的 HTTP 请求构造成 JSON 并发送，全部是"构造 + 链式 append + 一次执行"模式：

| 类 | 作用 | 最终请求 |
|---|---|---|
| `ESIndex` | 建索引 | `PUT /{index}/{type}/{id}`，body 含 `settings.analysis`（IK 分词器）与 `mappings.properties` |
| `ESInsert` | 写文档 | `PUT /{index}/{type}/{id}`，body 是文档 JSON |
| `ESRemove` | 删文档 | `DELETE /{index}/{type}/{id}` |
| `ESSearch` | 查询 | `POST /{index}/{type}/_search`，body 是 bool 查询 |

共同点：

- 底层是 `elasticlient::Client`（第三方 HTTP 客户端，内部用 cpr 发请求），`index/remove/search` 返回 `cpr::Response`；
- 每个操作先 `Serialize`（jsoncpp StreamWriter，`emitUTF8` 开启）构造 body，再 try-catch 发请求，**状态码不在 200~299 或抛异常都返回 false/空结果**；
- 默认 type 是 `_doc`（ES 7 兼容写法）。

### 2.2 data_es.hpp：ESUser

`ESClientFactory::create(host_list)`：把 conf 的 es_host 包成 `std::vector<std::string>`，`make_shared<elasticlient::Client>(host_list)`，**构造时不连 ES**（懒连接，首次请求才建立）。

`ESUser` 三个方法，索引名固定 `user`：

- **createIndex**：链式 append 五个字段后 `.create()`：
  - `user_id`：keyword（精确）＋ enabled
  - `nickname`：**默认 text + ik_max_word 中文分词**
  - `phone`：keyword
  - `description`：text + standard
  - `avatar_id`：keyword
- **appendData(uid, phone, nickname, description, avatar_id)**：把五个字段用 **uid 作为文档 ID** 写入（`ESInsert(...).insert(uid)`），重复写入同一 uid 即覆盖；
- **search(key, uid_list)**：`ESSearch` 三个 `should_match`（phone / user_id / nickname 任一命中）+ 一个 `must_not_terms`（排除已在好友列表的 uid），返回 `hits.hits` 数组并逐个解析成 `User`。

### 2.3 conf 与接线

```text
-es_host=http://10.0.0.235:9200/
```

`make_es_object({FLAGS_es_host})` 把 URL 列表交给 `ESClientFactory::create`。ES 是用户服务的"搜索 + 资料补全"侧写：MySQL 管权威数据，ES 管用户搜索与后续消息检索。

## 3. 三个关键技术点

### 3.1 elasticlient：ES 的轻量 HTTP 客户端

elasticlient 是基于 cpr 的 ES 客户端库（源码编译，GitHub `elasticlient/elasticlient`）。核心 API：

```cpp
elasticlient::Client client({ "http://127.0.0.1:9200/" });
auto rsp = client.index("user", "_doc", "uid-1", "{...json body...}");
// rsp.status_code（int）、rsp.text（响应正文）
```

它只负责"发 HTTP + 返回原始响应"，**索引/文档的语义完全由我们拼的 JSON 决定**。

### 3.2 jsoncpp 与 JSON 拼接

mapping、文档、查询都是 `Json::Value` 拼出来的。`Serialize` 开启 `emitUTF8`，保证中文昵称、签名按 UTF-8 原样发给 ES。

### 3.3 IK 中文分词器

`ESIndex` 构造把 `analysis.analyzer.ik.tokenizer = "ik_max_word"` 写进 settings，nickname 用 `ik_max_word` 分词。**IK 是第三方插件，ES 必须安装且版本匹配**（见第 6 节）。没装 IK 时建索引会返回 400，`createIndex` 返回 false。

## 4. 关键边界与修正（学习记录）

对照老师实现，有三处会影响可运行性，我们落地时修正并在 TASKS 登记，**不改变老师的数据结构与查询语义**：

1. **keyword 字段的 `.keyword` 子字段不存在**：`phone`/`user_id` 在 mapping 里是 keyword 类型，只有 text 类型字段才有自动 `.keyword` 子字段。老师 search 里 `append_should_match("phone.keyword", key)` / `"user_id.keyword"` 会因字段不存在导致查询失败或空结果。修正：直接查 `phone` / `user_id`（keyword 字段支持精确匹配），`nickname` 保持 text 分词查询。
2. **analyzer 对 keyword 无效**：keyword 类型不参与分词，`append("user_id", "keyword", "standard", ...)` 里的 analyzer 参数被 ES 忽略。保留老师写法，但要理解它不生效。
3. **createIndex 幂等**：`PUT /user` 重复创建同索引返回 400（resource_already_exists），老师返回 false 仅记日志。独立验证时测试先删索引再建，保证可重复运行。

## 5. 实现方案：common/es/

复用 `common/odb` 的验证模式，落地两个目录：

```
common/es/
  include/im/es/es_client_factory.h    // ESClientFactory::Create(host_list) → elasticlient::Client（懒连接）
  include/im/es/user_index.h           // UserIndex：createIndex / appendData / search（对齐老师 ESUser）
  src/es_client_factory.cpp
  src/user_index.cpp
  CMakeLists.txt                       // 链接 elasticlient/cpr/jsoncpp
```

- `UserIndex::search` 返回 `std::vector<im::user::User>`（复用已有 `common/odb` 的 `User` 实体），修正第 4 节的查询字段；
- 请求 JSON 的 `Serialize`/`UnSerialize` 做成 `common/es` 内部工具（对齐 icsearch.hpp 的 emitUTF8 行为）；
- 测试 4 项：mapping JSON 结构与查询 body 校验（纯逻辑，不连 ES）+ 真实 ES 建索引→写入→查询闭环、缺失索引/空结果边界（`IM_ES_HOST` 环境变量门控，缺失则 SKIP，同 MySQL 模式）；
- 根 CMake 自动检测 ES 依赖与 `IM_ENABLE_ES`，验证脚本同步提示。

## 6. Ubuntu 22.04 依赖安装（用户执行，正式验收前）

```bash
# 1) jsoncpp（apt 直接有）
sudo apt install -y libjsoncpp-dev

# 2) cpr（Ubuntu 22.04 无 libcpr-dev，源码编译 1.10.5）
git clone -b 1.10.5 https://github.com/libcpr/cpr.git /tmp/cpr
cmake -S /tmp/cpr -B /tmp/cpr/build -DCPR_USE_SYSTEM_CURL=ON -DCPR_BUILD_TESTS=OFF
cmake --build /tmp/cpr/build --parallel 2 && sudo cmake --install /tmp/cpr/build

# 3) elasticlient（源码编译）
git clone https://github.com/elasticlient/elasticlient.git /tmp/elasticlient
cmake -S /tmp/elasticlient -B /tmp/elasticlient/build
cmake --build /tmp/elasticlient/build --parallel 2 && sudo cmake --install /tmp/elasticlient/build

# 4) Elasticsearch 7.17.16 + IK 分词插件（版本必须匹配）
wget https://artifacts.elastic.co/downloads/elasticsearch/elasticsearch-7.17.16-linux-x86_64.tar.gz
tar -xzf elasticsearch-7.17.16-linux-x86_64.tar.gz -C ~/git
cd ~/git/elasticsearch-7.17.16
./bin/elasticsearch-plugin install https://github.com/medcl/elasticsearch-analysis-ik/releases/download/v7.17.16/elasticsearch-analysis-ik-7.17.16.zip
./bin/elasticsearch -d          # 后台启动
curl http://127.0.0.1:9200/     # 验证 {"tagline":"You Know, for Search"...}
```

> 注意：ES 需要 JVM（openjdk-17），启动后首次分配堆、建立分片需要几十秒，验收前先 `curl` 确认可访问。若 elasticlient 与新 cpr 编译有 API 兼容问题，备选方案是复用 cpp-httplib 自封最小 ES 客户端（仅 index/remove/search 三个方法，行为对齐 elasticlient），遇到再决定。

## 7. 测试计划（4 项，基线 107 → 预期 111）

| # | 测试 | 依赖 |
|---|---|---|
| 1 | mapping JSON：settings.analysis.ik 分词器、五个字段类型/enabled 断言 | 无 |
| 2 | 查询 body：should 三字段 + must_not terms 结构与 key 修正断言 | 无 |
| 3 | 真实 ES：createIndex → appendData（uid 为文档 ID）→ search 命中与排除 uid_list 闭环 | `IM_ES_HOST` |
| 4 | 边界：索引不存在 search 返回空、空结果数组返回空 vector | `IM_ES_HOST` |

既有 107 项回归不回退。

## 8. 本次任务范围

- 允许修改：`docs/user-service-es.md`、`common/es/`、`tests/`、根 `CMakeLists.txt`、`scripts/linux/verify_project_brpc.sh`、`TASKS.md`、`README.md`、`docs/course-roadmap.md`、`docs/account-handoff.md`。
- 禁止：修改协议、Etcd、Channel、Service 骨架、ODB 数据层、既有公共模块与既有测试；不实现注册/登录业务；不接 Redis/短信。
- 老师仓库只读；`myrealize.md` 永不触碰。
