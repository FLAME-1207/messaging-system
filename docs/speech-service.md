# 阶段 3 第一项：可替换的语音识别模拟服务

> 依据：老师固定提交 `0238559` 的语音识别子服务（`code/server/speech/`）与公共 ASR 封装（`code/server/common/asr.hpp`）。
> 本次学习与实现不接入真实语音平台 SDK。

## 1. 老师 speech 服务的长什么样

老师语音子服务三个文件分工明确：

```text
code/server/common/asr.hpp            # ASRClient：语音识别能力封装（唯一接触第三方平台的地方）
code/server/speech/source/speech_server.cc    # main：解析 gflags → Builder 组装 → start
code/server/speech/source/speech_server.hpp   # SpeechServiceImpl + SpeechServer + SpeechServerBuilder
```

`speech_server.cc` 的 `main` 与其他服务模板完全一致，只是业务依赖从"ES/MySQL/Redis"换成了 ASR：

```cpp
bite_im::SpeechServerBuilder ssb;
ssb.make_asr_object(FLAGS_app_id, FLAGS_api_key, FLAGS_secret_key);   // 构造 ASR 客户端
ssb.make_rpc_server(FLAGS_listen_port, FLAGS_rpc_timeout, FLAGS_rpc_threads);
ssb.make_reg_object(FLAGS_registry_host, FLAGS_base_service + FLAGS_instance_name, FLAGS_access_host);
auto server = ssb.build();
server->start();                                                       // RunUntilAskedToQuit
```

## 2. 老师 ASRClient：第三方 SDK 被封装在哪里

```cpp
class ASRClient {
public:
    using ptr = std::shared_ptr<ASRClient>;
    ASRClient(app_id, api_key, secret_key) : _client(app_id, api_key, secret_key) {}
    std::string recognize(const std::string &speech_data, std::string &err) {
        Json::Value result = _client.recognize(speech_data, "pcm", 16000, aip::null);
        if (result["err_no"].asInt() != 0) {
            err = result["err_msg"].asString();
            return std::string();          // 失败返回空字符串 + err
        }
        return result["result"][0].asString();  // 成功返回识别文本
    }
private:
    aip::Speech _client;                  // 百度 AI C++ SDK
};
```

要点：

1. **第三方依赖被"隔离"在 `ASRClient` 一个类里**：`SpeechServiceImpl` 只认识 `ASRClient::ptr`，不认识 `aip::Speech`。今后换语音平台，只改这一个类，RPC 层完全不动；
2. **接口约定**：入参是 PCM 音频二进制；返回识别文本；失败时返回空字符串并把错误信息写入 `err`；
3. **老师版本与真实平台强耦合**：构造需要 `app_id/api_key/secret_key` 三把密钥，直接依赖百度 SDK 头文件——这正是我们"可替换模拟"要拆掉的。

## 3. 老师 SpeechServiceImpl：RPC 层逻辑

```cpp
void SpeechRecognition(controller, request, response, done) {
    brpc::ClosureGuard rpc_guard(done);
    std::string err;
    std::string res = _asr_client->recognize(request->speech_content(), err);  // 1. 交给 ASR 客户端
    if (res.empty()) {                                                          // 2. 失败
        response->set_success(false);
        response->set_errmsg("语音识别失败:" + err);
        return;
    }
    response->set_success(true);                                               // 3. 成功
    response->set_recognition_result(res);
}
```

RPC 层只做三件事：取请求音频 → 交给 ASR 客户端 → 按结果组织响应。成功/失败判据就是 `recognize` 返回是否为空。协议字段见 `proto/rpc/speech.proto`（`SpeechRecognitionReq.speech_content`、`SpeechRecognitionRsp.success/errmsg/recognition_result`）。

## 4. 我们做什么：可替换的模拟实现

> 目标：RPC 层、接口层对齐老师；把 `aip::Speech` 换成"可注入行为的模拟客户端"，覆盖四个边界，且不装任何新依赖。

### 4.1 抽象接口（common/speech）

```cpp
namespace im::speech {

// AsrClient：语音识别客户端抽象，后续可替换为真实语音平台 SDK 实现
class AsrClient {
public:
    using ptr = std::shared_ptr<AsrClient>;
    virtual ~AsrClient() = default;
    // Recognize：把 PCM 语音数据识别为文本，失败返回空字符串并写入 err
    virtual std::string Recognize(const std::string& speech_data, std::string& err) = 0;
};

} // namespace im::speech
```

- 对应老师的 `ASRClient`，但变成纯虚接口；
- `SpeechServiceImpl` 只依赖这个抽象，不感知模拟还是真实。

### 4.2 可注入行为的模拟实现（MockAsrClient）

```cpp
class MockAsrClient : public AsrClient {
public:
    using RecognizeHandler = std::function<std::string(const std::string&, std::string&)>;
    explicit MockAsrClient(RecognizeHandler handler = nullptr);
    std::string Recognize(const std::string& speech_data, std::string& err) override;
};
```

- 构造时注入一个"处理函数"：返回识别文本或返回空 + 写 `err`，测试用不同的 handler 就能精确模拟**成功、外部失败、超时、非法音频**四个边界，不需要真实 SDK、不需要真超时；
- 不注入 handler 时用内置默认行为：空音频 → "非法音频"错误；非空音频 → 返回固定识别文本（生产 `main` 可用它启动服务）。

### 4.3 服务层（services/speech）

`SpeechServiceImpl`（对齐老师）+ `main`（直接复用统一服务骨架）：

```cpp
im::service::ServerBuilder builder;
builder.make_rpc_server(new im::speech::SpeechServiceImpl(std::make_shared<im::speech::MockAsrClient>()),
                        FLAGS_listen_port, FLAGS_rpc_timeout, FLAGS_rpc_threads);
builder.make_registry_object(FLAGS_registry_host,
                             im::service::BuildServiceKey(FLAGS_base_service, FLAGS_instance_name),
                             FLAGS_access_host);
auto server = builder.build();
server->Start();
```

- 统一 gflags 参数来自 `common/service`（DECLARE 引用，不再重复 DEFINE）；
- 实例 key 沿用老师：`/service` + `/speech_service/instance`；监听端口与访问地址沿用老师 `10001`；
- 将来换真实 SDK：写一个 `RealAsrClient : AsrClient`，把 `make_shared<MockAsrClient>()` 换成真实实现即可，`main` 其余部分零改动。

## 5. 测试计划（5 项，CTest 93 → 98）

| 测试 | 边界 | 依赖 |
| --- | --- | --- |
| `MockAsrClientReturnsConfiguredResult` | 成功：注入 handler 返回文本 | 无 |
| `MockAsrClientForwardsExternalError` | 外部失败：handler 返回空 + err | 无 |
| `MockAsrClientSimulatesTimeout` | 超时：handler 返回空 + 超时 err | 无 |
| `MockAsrClientRejectsEmptyAudioByDefault` | 非法音频：默认行为空音频失败、非空音频返回固定文本 | 无 |
| `SpeechServiceRecognizesAndRejectsViaRpc` | RPC 成功（非空音频→默认文本）与失败（空音频→success=false+errmsg） | brpc + Etcd |

## 6. 本次任务边界

- 新增：`common/speech/`（抽象 + 模拟）、`services/speech/`（RPC 实现 + main + conf）、`tests/speech_service_test.cpp`；
- 不接真实语音 SDK，不实现文件/用户/消息/网关服务，不装新依赖；
- 既有 93 项回归不回退。
