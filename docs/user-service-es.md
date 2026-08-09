# 阶段 4 第二项：独立验证 Elasticsearch 客户端与用户索引

## 1. 本任务位置

正式用户管理服务的数据层共三块，按课程顺序逐个验证：

1. MySQL/ODB（`common/odb/`，已闭环，CTest 107/107）；
2. **Elasticsearch 用户索引（已完成 Linux 验收，CTest 111/111）**：验证 ES 客户端连接、用户索引创建、文档写入与查询闭环；
3. Redis 会话和在线状态（下一任务）。

本任务不实现注册/登录业务，不接入 Redis/短信，只落地 `common/es/` 的客户端工厂与 `UserIndex`（对齐老师 `ESUser`）。

## 2. 老师 ES 层三件套

权威来源：固定提交 `0238559` 的 `code/server/common/data_es.hpp` 与 `icsearch.hpp`，以及 `user_server.cc` 的 `usb.make_es_object({FLAGS_es_host})` 和 conf 的 `-es_host=...`。

### 2.1 icsearch.hpp：链式构造器

老师用四个类把 ES 的 HTTP 请求构造成 JSON 并发送，全部是"构造 + 链式 append + 一次执行"模式：

| 类 | 作用 | 最终请求 |
|---|---|---|
| `ESIndex` | 老师意图为建索引，实际调用了写文档 API | `POST /{index}/{type}/{id}`，body 被当作普通文档而不是 mapping |
| `ESInsert` | 写文档 | `POST /{index}/{type}/{id}`，body 是文档 JSON |
| `ESRemove` | 删文档 | `DELETE /{index}/{type}/{id}` |
| `ESSearch` | 查询 | `POST /{index}/{type}/_search`，body 是 bool 查询 |

共同点：

- 底层是 `elasticlient::Client`（第三方 HTTP 客户端，内部用 cpr 发请求），`index/remove/search` 返回 `cpr::Response`；
- 每个操作先 `Serialize`（jsoncpp StreamWriter，`emitUTF8` 开启）构造 body，再 try-catch 发请求，**状态码不在 200~299 或抛异常都返回 false/空结果**；
- 默认 type 是 `_doc`（ES 7 兼容写法）。

这里必须区分写文档与建索引端点：固定版本 elasticlient 的 `index()` 使用 `POST /{index}/{type}/{id}` 写文档，真正创建索引应通过公开的 `performRequest(PUT, index_name, mapping_body)` 调用 `PUT /{index}`。本项目按后者实现，否则 ES 自动建索引时只会动态映射一篇名为 `default_index_id` 的错误文档。

### 2.2 data_es.hpp：ESUser

`ESClientFactory::create(host_list)`：把 conf 的 es_host 包成 `std::vector<std::string>`，`make_shared<elasticlient::Client>(host_list)`，**构造时不连 ES**（懒连接，首次请求才建立）。

`ESUser` 三个方法，索引名固定 `user`：

- **createIndex**：课程代码链式 append 五个字段后 `.create()`；本项目保留字段意图并生成 ES 7.17 合法 mapping：
  - `user_id`：keyword（精确）
  - `nickname`：**默认 text + ik_max_word 中文分词**
  - `phone`：keyword
  - `description`：text + standard，`index:false`（保留在 `_source`，不参与搜索）
  - `avatar_id`：keyword，`index:false`（保留在 `_source`，不参与搜索）
- **appendData(uid, phone, nickname, description, avatar_id)**：按老师接口顺序接收五个字段，并用 **uid 作为文档 ID** 写入（`ESInsert(...).insert(uid)`），重复写入同一 uid 即覆盖；
- **search(key, uid_list)**：`ESSearch` 三个 `should_match`（phone / user_id / nickname 任一命中）+ 一个 `must_not_terms`（排除已在好友列表的 uid），返回 `hits.hits` 数组并逐个解析成 `User`。

### 2.3 conf 与接线

```text
-es_host=http://10.0.0.235:9200/
```

`make_es_object({FLAGS_es_host})` 把 URL 列表交给 `ESClientFactory::create`。ES 是用户服务的"搜索 + 资料补全"侧写：MySQL 管权威数据，ES 管用户搜索与后续消息检索。

## 3. 三个关键技术点

### 3.1 elasticlient：ES 的轻量 HTTP 客户端

elasticlient 是基于 cpr 的 ES 客户端库（源码编译，官方仓库 `seznam/elasticlient`，本项目固定提交 `d68e30e` / 内部版本 2.1.0）。核心 API：

```cpp
elasticlient::Client client({ "http://127.0.0.1:9200/" });
auto rsp = client.index("user", "_doc", "uid-1", "{...json body...}");
auto create_rsp = client.performRequest(
    elasticlient::Client::HTTPMethod::PUT, "user", "{...mapping body...}");
// rsp.status_code（HTTP 状态码）、rsp.text（响应正文）
```

它只负责"发 HTTP + 返回原始响应"，**索引/文档的语义完全由我们拼的 JSON 决定**。

该固定版本客户端内部复用可变的 cpr Session 与节点游标，没有公开线程安全保证。本项目的 `UserIndex` 用成员互斥锁串行保护同一客户端上的 Create/Append/Search 请求，避免未来被并发 brpc handler 共享时发生数据竞争。

### 3.2 jsoncpp 与 JSON 拼接

mapping、文档、查询都是 `Json::Value` 拼出来的。`Serialize` 开启 `emitUTF8`，保证中文昵称、签名按 UTF-8 原样发给 ES。

### 3.3 IK 中文分词器

`ESIndex` 构造把 `analysis.analyzer.ik.tokenizer = "ik_max_word"` 写进 settings，nickname 用 `ik_max_word` 分词。**IK 是第三方插件，ES 必须安装且版本匹配**（见第 6 节）。没装 IK 时建索引会返回 400，`createIndex` 返回 false。

## 4. 关键边界与修正（学习记录）

对照老师实现，有五处会影响可运行性。本项目只修正 HTTP 端点和 ES 7.17 mapping/query 合法性，**不改变老师的五字段数据结构与用户搜索语义**：

1. **建索引端点错误**：`Client::index()` 只写文档；改用 `performRequest(PUT, index_name, body)` 调用 Create Index API，并在真实测试中读取 `GET /{index}/_mapping` 证明 mapping 生效。
2. **keyword 字段的 `.keyword` 子字段不存在**：`phone`/`user_id` 已直接映射为 keyword。查询直接使用 `phone` / `user_id` 的 `term` 精确匹配，`nickname` 保持 text 的 `match` 分词查询。
3. **keyword 上的 analyzer 是非法参数**：它不是“被忽略”，而会令正确的 Create Index API 返回 400；因此 keyword 只声明 `type`，不写 `analyzer`。
4. **标量字段不能使用 enabled**：`enabled` 只适用于顶层 mapping 或 object 字段。课程中希望不参与检索的 `description` / `avatar_id` 改用合法的 `index:false`，内容仍保留在 `_source` 并可回填 `User`。
5. **createIndex 非幂等**：`PUT /user` 重复创建同索引返回 400（resource_already_exists）。真实测试使用可注入的 `im_user_test_<pid>_<nanosecond>` 索引名，并在前后只精确删除该索引，绝不操作默认 `user` 或使用通配符。

## 5. 实现方案：common/es/

复用 `common/odb` 的验证模式，落地两个目录：

```
common/es/
  include/im/es/es_client_factory.h    // ESClientFactory::Create(host_list) → elasticlient::Client（懒连接）
  include/im/es/user_index.h           // UserIndex：CreateIndex / AppendData / Search（对齐老师 ESUser）
  include/im/es/detail/user_index_json.h // 可独立测试的 mapping/query JSON 构造
  src/es_client_factory.cpp
  src/user_index.cpp
  CMakeLists.txt                       // 链接 elasticlient/cpr/jsoncpp
```

- `UserIndex::Search` 返回 `std::vector<im::user::User>`（复用已有 `common/odb` 的 `User` 实体），因此 `im::es` 公开依赖 `im::odb`；
- JSON 序列化继续使用 jsoncpp 的 `emitUTF8`，mapping/query builder 由生产代码与纯逻辑测试共用；
- `UserIndex` 默认索引名为课程约定的 `user`，仅允许调用方注入测试索引名以避免污染真实数据；
- 测试 4 项：mapping 与查询 body 两项纯逻辑测试，加两项 `IM_ES_HOST` 门控的真实 ES 集成测试；直接运行测试程序时只有环境变量缺失才 SKIP，显式配置却连接失败会令测试失败；正式验收脚本则强制要求 `IM_ES_HOST` 且先实测 ES 与 IK，不允许静默跳过；
- `IM_ENABLE_ES` 默认 `OFF`；显式设为 `ON` 后缺少 ODB、elasticlient、cpr 或 jsoncpp 会在 CMake 配置阶段直接失败，不会静默漏测。

## 6. Ubuntu 22.04 依赖安装（用户执行，正式验收前）

```bash
# 1) 系统开发依赖
sudo apt-get update
sudo apt-get install -y build-essential cmake ninja-build git pkg-config \
  ca-certificates curl wget gnupg libcurl4-openssl-dev libjsoncpp-dev

# 2) elasticlient 2.1.0 + 它固定的 CPR 1.5.1 子模块
if [ ! -d /tmp/im-elasticlient-d68e30e/.git ]; then
  git clone https://github.com/seznam/elasticlient.git /tmp/im-elasticlient-d68e30e
fi
git -C /tmp/im-elasticlient-d68e30e checkout d68e30e382b5f2817be8cd901494736b26d4896e
git -C /tmp/im-elasticlient-d68e30e submodule update --init external/cpr

# 必须清理旧缓存；否则 CMake 会继续使用错误的 jsoncpp_lib 链接项
cmake -E remove_directory /tmp/im-elasticlient-d68e30e/build

cmake -S /tmp/im-elasticlient-d68e30e -B /tmp/im-elasticlient-d68e30e/build \
  -DUSE_SYSTEM_CPR=NO -DUSE_SYSTEM_JSONCPP=YES \
  -DCMAKE_DISABLE_FIND_PACKAGE_jsoncpp:BOOL=TRUE \
  -DJsonCpp_LIBRARY:FILEPATH=/usr/lib/x86_64-linux-gnu/libjsoncpp.so \
  -DJsonCpp_INCLUDE_DIR:PATH=/usr/include/jsoncpp \
  -DBUILD_ELASTICLIENT_TESTS=NO -DBUILD_ELASTICLIENT_EXAMPLE=NO \
  -DBUILD_SHARED_LIBS=YES
cmake --build /tmp/im-elasticlient-d68e30e/build --parallel 1 && \
  sudo cmake --install /tmp/im-elasticlient-d68e30e/build --prefix /opt/im-deps/es
echo '/opt/im-deps/es/lib' | sudo tee /etc/ld.so.conf.d/im-es-deps.conf
sudo ldconfig
test -f /opt/im-deps/es/lib/libelasticlient.so.2.1.0
ldd /opt/im-deps/es/lib/libelasticlient.so | grep -E 'jsoncpp|cpr|curl'

# 3) 课程固定 Elasticsearch 7.17.21（使用 signed-by，避免已弃用的 apt-key）
wget -qO - https://artifacts.elastic.co/GPG-KEY-elasticsearch | \
  sudo gpg --dearmor --yes -o /usr/share/keyrings/elasticsearch-keyring.gpg
echo "deb [signed-by=/usr/share/keyrings/elasticsearch-keyring.gpg] https://artifacts.elastic.co/packages/7.x/apt stable main" | \
  sudo tee /etc/apt/sources.list.d/elasticsearch-7.x.list
sudo apt-get update
sudo apt-get install -y elasticsearch=7.17.21
dpkg-query -W -f='${Status}\nVersion: ${Version}\n' elasticsearch
sudo -u elasticsearch /usr/share/elasticsearch/bin/elasticsearch --version

# 4) 安装严格同版本 IK（已安装时不重复下载）
if ! sudo /usr/share/elasticsearch/bin/elasticsearch-plugin list | grep -Fxq analysis-ik; then
  sudo /usr/share/elasticsearch/bin/elasticsearch-plugin install --batch \
    https://get.infini.cloud/elasticsearch/analysis-ik/7.17.21
fi
sudo grep -Fx 'elasticsearch.version=7.17.21' \
  /usr/share/elasticsearch/plugins/analysis-ik/plugin-descriptor.properties

# 5) 约 1.9 GiB 的课程服务器限制 ES 堆为 512 MiB
printf '%s\n' '-Xms512m' '-Xmx512m' | \
  sudo tee /etc/elasticsearch/jvm.options.d/im-test.options

# 6) 仅监听本机并使用单节点发现；已有有效配置时不重复追加
sudo grep -qE '^[[:space:]]*network\.host:' \
  /etc/elasticsearch/elasticsearch.yml || \
  echo 'network.host: 127.0.0.1' | \
  sudo tee -a /etc/elasticsearch/elasticsearch.yml
sudo grep -qE '^[[:space:]]*discovery\.type:' \
  /etc/elasticsearch/elasticsearch.yml || \
  echo 'discovery.type: single-node' | \
  sudo tee -a /etc/elasticsearch/elasticsearch.yml
sudo grep -nE '^[[:space:]]*(network\.host|discovery\.type):' \
  /etc/elasticsearch/elasticsearch.yml
sudo systemctl daemon-reload
sudo systemctl restart elasticsearch

# 2 GiB 服务器首次启动较慢，最多等待约 120 秒
for _ in $(seq 1 60); do
  curl --connect-timeout 2 --max-time 5 -fsS \
    http://127.0.0.1:9200/ >/dev/null 2>&1 && break
  sleep 2
done
curl --connect-timeout 2 --max-time 5 -fsS http://127.0.0.1:9200/
sudo /usr/share/elasticsearch/bin/elasticsearch-plugin list | grep -Fx analysis-ik
curl -fsS -X POST http://127.0.0.1:9200/_analyze \
  -H 'Content-Type: application/json' \
  -d '{"analyzer":"ik_max_word","text":"即时通讯系统"}'
```

> 固定版本 elasticlient 的旧 CMake 会在 Ubuntu 22.04 上把 JsonCpp 导出的 `jsoncpp_lib` target 名错误传给同级 `src/`，最终产生 `cannot find -ljsoncpp_lib`。上面的配置先清理旧缓存，再禁用 lowercase JsonCpp config 路径并显式传入系统头文件和真实共享库；`build && install` 也能避免编译失败后继续形成“只安装了 CPR”的部分安装。若 `elasticsearch.yml` 已有有效的 `network.host` 或 `discovery.type`，条件命令不会覆盖；必须检查随后输出并确认值严格为 `127.0.0.1` 和 `single-node`，避免把无鉴权的 ES 7 暴露到公网。课程截图先启动 ES 再安装插件；实际安装插件后必须重启服务，上述顺序直接在插件安装完成后启动，避免漏重启。Deb 包自带 JDK，不需要额外安装 OpenJDK。普通用户直接执行 `elasticsearch --version` 可能因无权读取 `/etc/default/elasticsearch` 失败，应使用上面的 `sudo -u elasticsearch`。首次启动可能需要几十秒，可用 `sudo systemctl status elasticsearch --no-pager -l` 检查。验收完成后可执行 `sudo systemctl stop elasticsearch`，避免在 2 GiB 服务器上长期占用内存。

依赖与服务就绪后执行正式验收：

```bash
cd ~/git/messaging-system
git switch master
git pull --ff-only
export IM_ES_HOST=http://127.0.0.1:9200/
# 可选：同时重跑已闭环的两项 MySQL 真实集成测试
export IM_MYSQL_HOST=127.0.0.1
export IM_MYSQL_PORT=3306
export IM_MYSQL_USER=im_test
export IM_MYSQL_PSWD=im_test_pwd
# 若依赖没有安装到默认 /opt/im-deps/es，再导出 IM_PROJECT_ES_ROOT
bash -n scripts/linux/verify_project_brpc.sh
IM_BUILD_JOBS=1 bash scripts/linux/verify_project_brpc.sh
echo $?
```

## 7. 测试结果（4 项，基线 107 → 实际 111）

| # | 测试 | 依赖 |
|---|---|---|
| 1 | mapping JSON：IK、自定义 analyzer、五字段类型、`index:false` 及无非法 analyzer/enabled | 无 |
| 2 | 查询 body：keyword term + nickname match + must_not terms，确认无错误 `.keyword` | 无 |
| 3 | 真实 ES：CreateIndex → GET mapping → 同客户端并发 AppendData → 中文 Search/排除 → 同 uid 覆盖 | `IM_ES_HOST` |
| 4 | 边界：索引不存在 search 返回空、空结果数组返回空 vector | `IM_ES_HOST` |

2026-08-09 在 Ubuntu 22.04 正式执行验收脚本：CTest 111/111、0 失败，总耗时 23.44 秒，退出码 0；`es` 标签共 4 项，两项真实 Elasticsearch/IK 集成测试均执行且未 Skip。既有 107 项回归没有回退。

## 8. 本次任务范围

- 允许修改：`docs/user-service-es.md`、`common/es/`、`tests/`、根 `CMakeLists.txt`、`scripts/linux/verify_project_brpc.sh`、`TASKS.md`、`README.md`、`docs/course-roadmap.md`、`docs/account-handoff.md`。
- 禁止：修改协议、Etcd、Channel、Service 骨架、ODB 数据层、既有公共模块与既有测试；不实现注册/登录业务；不接 Redis/短信。
- 老师仓库只读；`myrealize.md` 永不触碰。
