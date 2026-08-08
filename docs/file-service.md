# 阶段 3 第二项：文件存储服务

> 依据：老师固定提交 `0238559` 的文件存储子服务（`code/server/file/`）与公共工具 `code/server/common/utils.hpp`。
> 本次学习与实现不接入对象存储或云厂商 SDK，使用本地文件系统。

## 1. 老师 file 服务的长什么样

老师文件服务结构与语音服务一致：`FileServiceImpl`（业务）+ `FileServer`/`FileServerBuilder`（组装）+ `main`（统一启动模板）。

```cpp
bite_im::FileServerBuilder fsb;
fsb.make_rpc_server(FLAGS_listen_port, FLAGS_rpc_timeout, FLAGS_rpc_threads, FLAGS_storage_path);
fsb.make_reg_object(FLAGS_registry_host, FLAGS_base_service + FLAGS_instance_name, FLAGS_access_host);
auto server = fsb.build();
server->start();
```

特殊参数是 `storage_path`（默认 `./data/`，conf 里是 `/im/data/`），其他参数与语音/用户服务一致。实例 key：`/service` + `/file_service/instance`，端口 `10002`。

## 2. 老师 FileServiceImpl：文件读写直接内嵌在 RPC 里

```cpp
class FileServiceImpl : public bite_im::FileService {
public:
    FileServiceImpl(const std::string &storage_path) : _storage_path(storage_path) {
        umask(0);
        mkdir(storage_path.c_str(), 0775);          // 目录不存在则创建
        if (_storage_path.back() != '/') _storage_path.push_back('/');  // 规范化末尾斜杠
    }
    void PutSingleFile(..., request, response, done) {
        std::string fid = uuid();                    // 文件 ID = 文件名 = uuid
        bool ret = writeFile(_storage_path + fid, request->file_data().file_content());
        // 成功：response->mutable_file_info()->set_file_id/set_file_size/set_file_name
    }
    void GetSingleFile(..., request, response, done) {
        std::string fid = request->file_id();
        std::string body;
        bool ret = readFile(_storage_path + fid, body);   // 直接用 file_id 拼路径
        // 成功：response->mutable_file_data()->set_file_id/set_file_content
    }
    // GetMultiFile / PutMultiFile 只是循环版本
};
```

`readFile`/`writeFile` 是 `utils.hpp` 里的全局函数：

```cpp
bool readFile(const std::string &filename, std::string &body) {
    std::ifstream ifs(filename, std::ios::binary | std::ios::in);
    // seekg 到末尾取文件大小，resize body，read，ifs.good() 判断成功
}
bool writeFile(const std::string &filename, const std::string &body) {
    std::ofstream ofs(filename, std::ios::out | std::ios::binary | std::ios::trunc);
    // ofs.write(body.c_str(), body.size())，ofs.good() 判断成功
}
```

要点：

1. **存储能力没有独立抽象**：读文件、写文件、生成文件 ID 三个能力直接内嵌在 RPC 实现里，全局函数散落在 `utils.hpp`；
2. **文件 ID 即文件名**：上传时 `uuid()` 生成 ID，下载时把客户端传来的 `file_id` 直接拼进路径 `_storage_path + fid`；
3. **零字节与缺失的区分依赖协议**：`GetSingleFileRsp.file_data` 是 `optional`，`file.proto` 注释明确——optional 用于区分"没有返回文件对象"和"返回了零字节文件"。

## 3. 协议（阶段 1 已就绪，无需修改）

```text
base.proto:
  FileUploadData   { file_name, file_size, file_content }
  FileDownloadData { file_id,  file_content }
  FileMessageInfo  { file_id,  file_size,  file_name }

file.proto:
  FileService {
    GetSingleFile(GetSingleFileReq)  -> GetSingleFileRsp   # 含 optional file_data
    GetMultiFile(GetMultiFileReq)    -> GetMultiFileRsp    # map<string, FileDownloadData>
    PutSingleFile(PutSingleFileReq)  -> PutSingleFileRsp   # 含 file_info
    PutMultiFile(PutMultiFileReq)    -> PutMultiFileRsp    # repeated file_info
  }
```

## 4. 我们做什么：可替换的本地文件存储

> RPC 层对齐老师；把"存储能力"封装成可替换的 `LocalFileStorage`，与语音服务 `AsrClient` 同样的思路。

### 4.1 存储抽象（common/storage）

```cpp
namespace im::storage {

// LocalFileStorage：基于本地文件系统的文件存储，后续可替换为对象存储实现
class LocalFileStorage {
public:
    using ptr = std::shared_ptr<LocalFileStorage>;
    explicit LocalFileStorage(std::string storage_path);   // mkdir + 规范化末尾斜杠

    // Put：写入内容，返回生成的文件 ID；失败返回空字符串并写入 err
    std::string Put(const std::string& content, std::string& err);

    // Get：按文件 ID 读取内容，成功返回 true（零字节文件 content 为空）；失败返回 false 并写入 err
    bool Get(const std::string& file_id, std::string& content, std::string& err);

    const std::string& StoragePath() const;
};

} // namespace im::storage
```

关键设计：

- **`Get` 返回 `bool` + 内容 + err，而不是只返回 `std::string`**：因为空文件（0 字节）和文件缺失都表现为"空字符串"，RPC 层必须能区分——这正好对上协议里 `optional file_data` 的设计意图；
- **`Put` 内部用 `im::id::Uuid()` 生成文件 ID**（复用阶段 2 模块），并防御一个老师没有处理的边界（见 4.2）。

### 4.2 安全改进点（记录，不替换课程架构）

老师的 `Get` 直接拼路径：`_storage_path + fid`。若客户端传入 `file_id = "../../etc/passwd"`，就能**越权读取服务器任意文件**（路径穿越）。我们的 `LocalFileStorage::Get` 增加校验：文件 ID 必须为 UUID 生成格式（只含 `0-9a-f-`，长度 19），否则视为非法 ID 直接返回失败。这不改变架构，只是实现细节的防御加固。

### 4.3 服务层（services/file）

`FileServiceImpl`（对齐老师 4 个 RPC）+ `main`（复用统一骨架）：

```cpp
DEFINE_string(storage_path, "./data/", "文件存储目录");  // 服务特有参数

im::storage::LocalFileStorage::ptr storage =
    std::make_shared<im::storage::LocalFileStorage>(FLAGS_storage_path);
im::service::ServerBuilder builder;
builder.make_rpc_server(new im::file::FileServiceImpl(std::move(storage)),
                        FLAGS_listen_port, FLAGS_rpc_timeout, FLAGS_rpc_threads);
builder.make_registry_object(FLAGS_registry_host,
                             im::service::BuildServiceKey(FLAGS_base_service, FLAGS_instance_name),
                             FLAGS_access_host);
auto server = builder.build();
server->Start();
```

## 5. 测试计划（5 项，CTest 98 → 103）

| 测试 | 边界 | 依赖 |
| --- | --- | --- |
| `LocalFileStorageWritesAndReadsBack` | 成功：Put 后 Get 内容一致、目录末尾斜杠规范化 | 无 |
| `LocalFileStorageRejectsMissingFile` | 缺失文件：Get 不存在的 ID 返回 false + err | 无 |
| `LocalFileStorageRejectsIllegalFileId` | 安全边界：`..`、`/`、超长 ID 返回 false + err | 无 |
| `LocalFileStorageHandlesEmptyFile` | 空文件：Put 空内容后 Get 返回 true 且内容为空（与缺失区分） | 无 |
| `FileServiceRpcUploadAndDownloadViaRpc` | RPC 往返：上传大内容（256KB）后下载一致；缺失 ID 下载失败 | brpc + Etcd |

## 6. 本次任务边界

- 新增：`common/storage/`（`LocalFileStorage`）、`services/file/`（`FileServiceImpl` + main + conf）、`tests/file_service_test.cpp`；
- 不接对象存储/云 SDK，不实现用户、消息、语音、网关服务，不装新依赖；
- 既有 98 项回归不回退。
