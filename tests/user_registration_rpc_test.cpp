#include "im/user/in_memory_user_repository.h"
#include "im/user/password_hasher.h"
#include "im/user/user_avatar_storage.h"
#include "im/user/user_index_writer.h"
#include "im/user/user_login_state.h"
#include "im/user/user_repository.h"
#include "im/user/user_service_impl.h"
#include "user.pb.h"

#include <brpc/channel.h>
#include <brpc/controller.h>
#include <brpc/server.h>
#include <gtest/gtest.h>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace {

class ControlledUserIndexWriter final : public im::user::UserIndexWriter {
public:
    bool AppendData(
        const std::string& user_id,
        const std::string& phone,
        const std::string& nickname,
        const std::string& description,
        const std::string& avatar_id) override {
        std::lock_guard<std::mutex> lock(_mutex);
        ++_append_count;
        _user_id = user_id;
        _phone = phone;
        _nickname = nickname;
        _description = description;
        _avatar_id = avatar_id;
        return _append_result;
    } // AppendData：记录注册服务提交的用户索引字段并返回测试指定结果

    void append_result(bool result) {
        std::lock_guard<std::mutex> lock(_mutex);
        _append_result = result;
    } // append_result：设置索引写入在测试中应成功还是失败

    int append_count() const {
        std::lock_guard<std::mutex> lock(_mutex);
        return _append_count;
    } // append_count：返回测试索引写入器被调用的次数

    std::string user_id() const {
        std::lock_guard<std::mutex> lock(_mutex);
        return _user_id;
    } // user_id：返回最近写入搜索索引的用户 ID

    std::string phone() const {
        std::lock_guard<std::mutex> lock(_mutex);
        return _phone;
    } // phone：返回最近写入搜索索引的手机号

    std::string nickname() const {
        std::lock_guard<std::mutex> lock(_mutex);
        return _nickname;
    } // nickname：返回最近写入搜索索引的昵称

    std::string description() const {
        std::lock_guard<std::mutex> lock(_mutex);
        return _description;
    } // description：返回最近写入搜索索引的签名

    std::string avatar_id() const {
        std::lock_guard<std::mutex> lock(_mutex);
        return _avatar_id;
    } // avatar_id：返回最近写入搜索索引的头像文件 ID

private:
    mutable std::mutex _mutex;
    bool _append_result{true};
    int _append_count{0};
    std::string _user_id;
    std::string _phone;
    std::string _nickname;
    std::string _description;
    std::string _avatar_id;
};

class ControlledUserLoginState final : public im::user::UserLoginState {
public:
    im::user::CreateLoginResult CreateLogin(
        const std::string& user_id,
        const std::string& session_id) override {
        std::lock_guard<std::mutex> lock(_mutex);
        ++_create_count;
        _user_id = user_id;
        _session_id = session_id;
        return _result;
    } // CreateLogin：记录登录状态创建参数并返回测试指定结果

    void result(im::user::CreateLoginResult value) {
        std::lock_guard<std::mutex> lock(_mutex);
        _result = value;
    } // result：设置登录状态创建在测试中应返回的结果

    int create_count() const {
        std::lock_guard<std::mutex> lock(_mutex);
        return _create_count;
    } // create_count：返回登录状态创建接口被调用的次数

    std::string user_id() const {
        std::lock_guard<std::mutex> lock(_mutex);
        return _user_id;
    } // user_id：返回最近一次创建登录状态使用的用户 ID

    std::string session_id() const {
        std::lock_guard<std::mutex> lock(_mutex);
        return _session_id;
    } // session_id：返回最近一次创建登录状态使用的会话 ID

private:
    mutable std::mutex _mutex;
    im::user::CreateLoginResult _result{im::user::CreateLoginResult::created};
    int _create_count{0};
    std::string _user_id;
    std::string _session_id;
};

class ControlledUserAvatarStorage final : public im::user::UserAvatarStorage {
public:
    bool Upload(
        const std::string& request_id,
        const std::string& user_id,
        const std::string& avatar,
        std::string* file_id) override {
        std::lock_guard<std::mutex> lock(_mutex);
        ++_upload_count;
        _last_request_id = request_id;
        _last_user_id = user_id;
        _last_avatar = avatar;
        if (!_upload_result || file_id == nullptr) {
            return false;
        }
        *file_id = _uploaded_file_id;
        return true;
    } // Upload：记录头像上传参数并返回测试指定的文件 ID 或失败

    bool Download(
        const std::string& request_id,
        const std::string& file_id,
        std::string* avatar) override {
        std::lock_guard<std::mutex> lock(_mutex);
        ++_download_count;
        _last_request_id = request_id;
        const auto iterator = _avatars.find(file_id);
        if (!_download_result || avatar == nullptr || iterator == _avatars.end()) {
            return false;
        }
        *avatar = iterator->second;
        return true;
    } // Download：记录单头像下载并从测试头像映射返回内容

    bool DownloadMany(
        const std::string& request_id,
        const std::vector<std::string>& file_ids,
        std::unordered_map<std::string, std::string>* avatars) override {
        std::lock_guard<std::mutex> lock(_mutex);
        ++_download_many_count;
        _last_request_id = request_id;
        _last_file_ids = file_ids;
        if (!_download_result || avatars == nullptr) {
            return false;
        }
        avatars->clear();
        for (const auto& file_id : file_ids) {
            const auto iterator = _avatars.find(file_id);
            if (iterator != _avatars.end()) {
                avatars->emplace(file_id, iterator->second);
            }
        }
        return _download_many_result;
    } // DownloadMany：记录去重文件 ID 并返回测试控制的完整或缺失头像映射

    void avatar(const std::string& file_id, std::string value) {
        std::lock_guard<std::mutex> lock(_mutex);
        _avatars[file_id] = std::move(value);
    } // avatar：登记测试下载接口可返回的头像内容

    void upload_result(bool value, std::string file_id = "avatar-new") {
        std::lock_guard<std::mutex> lock(_mutex);
        _upload_result = value;
        _uploaded_file_id = std::move(file_id);
    } // upload_result：设置头像上传结果和成功时生成的文件 ID

    void download_result(bool value) {
        std::lock_guard<std::mutex> lock(_mutex);
        _download_result = value;
    } // download_result：设置单个和批量头像下载是否允许成功

    void download_many_result(bool value) {
        std::lock_guard<std::mutex> lock(_mutex);
        _download_many_result = value;
    } // download_many_result：设置批量下载在头像可能缺失时返回的总体结果

    int upload_count() const {
        std::lock_guard<std::mutex> lock(_mutex);
        return _upload_count;
    } // upload_count：返回头像上传调用次数

    int download_count() const {
        std::lock_guard<std::mutex> lock(_mutex);
        return _download_count;
    } // download_count：返回单头像下载调用次数

    int download_many_count() const {
        std::lock_guard<std::mutex> lock(_mutex);
        return _download_many_count;
    } // download_many_count：返回批量头像下载调用次数

    std::vector<std::string> last_file_ids() const {
        std::lock_guard<std::mutex> lock(_mutex);
        return _last_file_ids;
    } // last_file_ids：返回最近批量下载收到的头像文件 ID

    std::string last_avatar() const {
        std::lock_guard<std::mutex> lock(_mutex);
        return _last_avatar;
    } // last_avatar：返回最近上传的二进制头像内容

private:
    mutable std::mutex _mutex;
    bool _upload_result{true};
    bool _download_result{true};
    bool _download_many_result{true};
    int _upload_count{0};
    int _download_count{0};
    int _download_many_count{0};
    std::string _uploaded_file_id{"avatar-new"};
    std::string _last_request_id;
    std::string _last_user_id;
    std::string _last_avatar;
    std::vector<std::string> _last_file_ids;
    std::unordered_map<std::string, std::string> _avatars;
};

int FindAvailableUserServicePort() {
    const int socket_fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (socket_fd < 0) {
        return -1;
    }

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port = htons(0);

    if (::bind(socket_fd, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) != 0) {
        ::close(socket_fd);
        return -1;
    }

    socklen_t address_length = sizeof(address);
    if (::getsockname(
            socket_fd,
            reinterpret_cast<sockaddr*>(&address),
            &address_length) != 0) {
        ::close(socket_fd);
        return -1;
    }

    const int port = static_cast<int>(ntohs(address.sin_port));
    ::close(socket_fd);
    return port;
} // FindAvailableUserServicePort：向操作系统申请用户 RPC 集成测试使用的临时端口

bool InitializeUserServiceChannel(brpc::Channel* channel, int port) {
    brpc::ChannelOptions options;
    options.protocol = "baidu_std";
    options.connect_timeout_ms = 500;
    options.timeout_ms = 500;
    options.max_retry = 0;

    const std::string address = "127.0.0.1:" + std::to_string(port);
    return channel->Init(address.c_str(), &options) == 0;
} // InitializeUserServiceChannel：创建连接本机用户 RPC 测试服务的 brpc 通道

class RunningUserService final {
public:
    RunningUserService()
        : RunningUserService(
              std::make_shared<im::user::InMemoryUserRepository>(),
              std::make_shared<ControlledUserIndexWriter>(),
              std::make_shared<ControlledUserLoginState>()) {
    } // RunningUserService：创建使用独立内存仓储的用户 RPC 测试服务

    explicit RunningUserService(std::shared_ptr<im::user::UserRepository> repository)
        : RunningUserService(
              std::move(repository),
              std::make_shared<ControlledUserIndexWriter>(),
              std::make_shared<ControlledUserLoginState>()) {
    } // RunningUserService：创建使用指定仓储和成功索引替身的用户 RPC 测试服务

    RunningUserService(
        std::shared_ptr<im::user::UserRepository> repository,
        std::shared_ptr<im::user::UserIndexWriter> user_index_writer)
        : RunningUserService(
              std::move(repository),
              std::move(user_index_writer),
              std::make_shared<ControlledUserLoginState>()) {
    } // RunningUserService：创建使用指定仓储、索引写入器和成功登录状态替身的服务

    RunningUserService(
        std::shared_ptr<im::user::UserRepository> repository,
        std::shared_ptr<im::user::UserIndexWriter> user_index_writer,
        std::shared_ptr<im::user::UserLoginState> user_login_state)
        : RunningUserService(
              std::move(repository),
              std::move(user_index_writer),
              std::move(user_login_state),
              nullptr) {
    } // RunningUserService：创建不需要头像文件调用的用户 RPC 测试服务

    RunningUserService(
        std::shared_ptr<im::user::UserRepository> repository,
        std::shared_ptr<im::user::UserIndexWriter> user_index_writer,
        std::shared_ptr<im::user::UserLoginState> user_login_state,
        std::shared_ptr<im::user::UserAvatarStorage> user_avatar_storage)
        : _repository(std::move(repository)),
          _user_index_writer(std::move(user_index_writer)),
          _user_login_state(std::move(user_login_state)),
          _user_avatar_storage(std::move(user_avatar_storage)),
          _password_hasher(std::make_shared<im::user::PasswordHasher>(1000U)),
          _service(
              _repository,
              _user_index_writer,
              _user_login_state,
              _password_hasher,
              _user_avatar_storage) {
    } // RunningUserService：创建使用指定依赖、头像存储和低迭代哈希器的 RPC 测试服务

    ~RunningUserService() {
        Stop();
    } // ~RunningUserService：销毁测试夹具前停止并等待用户 RPC 服务退出

    RunningUserService(const RunningUserService&) = delete;
    RunningUserService& operator=(const RunningUserService&) = delete;

    bool Start() {
        if (_server.AddService(&_service, brpc::SERVER_DOESNT_OWN_SERVICE) != 0) {
            return false;
        }

        _port = FindAvailableUserServicePort();
        if (_port <= 0) {
            return false;
        }

        brpc::ServerOptions options;
        options.has_builtin_services = false;
        options.num_threads = 2;
        if (_server.Start(_port, &options) != 0) {
            return false;
        }

        _running = true;
        return true;
    } // Start：将用户业务实现加入 brpc 并在本机临时端口启动服务

    void Stop() {
        if (!_running) {
            return;
        }

        _server.Stop(0);
        _server.Join();
        _running = false;
    } // Stop：停止用户 RPC 测试服务并等待正在处理的请求结束

    int port() const {
        return _port;
    } // port：返回用户 RPC 测试服务当前监听端口

private:
    std::shared_ptr<im::user::UserRepository> _repository;
    std::shared_ptr<im::user::UserIndexWriter> _user_index_writer;
    std::shared_ptr<im::user::UserLoginState> _user_login_state;
    std::shared_ptr<im::user::UserAvatarStorage> _user_avatar_storage;
    std::shared_ptr<im::user::PasswordHasher> _password_hasher;
    im::user::UserServiceImpl _service;
    brpc::Server _server;
    int _port{-1};
    bool _running{false};
};

bite_im::UserRegisterRsp RegisterUser(
    bite_im::UserService_Stub* stub,
    const std::string& request_id,
    const std::string& nickname,
    const std::string& password) {
    bite_im::UserRegisterReq request;
    request.set_request_id(request_id);
    request.set_nickname(nickname);
    request.set_password(password);

    bite_im::UserRegisterRsp response;
    brpc::Controller controller;
    stub->UserRegister(&controller, &request, &response, nullptr);
    EXPECT_FALSE(controller.Failed()) << controller.ErrorText();
    return response;
} // RegisterUser：通过生成的 Stub 发起一次用户名注册 RPC 并返回业务响应

bite_im::UserLoginRsp LoginUser(
    bite_im::UserService_Stub* stub,
    const std::string& request_id,
    const std::string& nickname,
    const std::string& password) {
    bite_im::UserLoginReq request;
    request.set_request_id(request_id);
    request.set_nickname(nickname);
    request.set_password(password);

    bite_im::UserLoginRsp response;
    brpc::Controller controller;
    stub->UserLogin(&controller, &request, &response, nullptr);
    EXPECT_FALSE(controller.Failed()) << controller.ErrorText();
    return response;
} // LoginUser：通过生成的 Stub 发起一次用户名登录 RPC 并返回业务响应

class ControlledUserRepository final : public im::user::UserRepository {
public:
    im::user::NicknameLookupResult CheckNickname(const std::string& nickname) override {
        std::lock_guard<std::mutex> lock(_mutex);
        _last_nickname = nickname;
        return _lookup_result;
    } // CheckNickname：记录预查询昵称并返回测试指定的查询结果

    im::user::CreateUserResult CreateUser(
        const std::string& user_id,
        const std::string& nickname,
        const std::string& password_value) override {
        std::lock_guard<std::mutex> lock(_mutex);
        _last_user_id = user_id;
        _last_nickname = nickname;
        _last_password_value = password_value;
        return _create_result;
    } // CreateUser：记录待创建用户并返回测试指定的持久化结果

    im::user::CreateUserResult CreateUserByPhone(
        const std::string& user_id,
        const std::string& phone,
        im::user::UserProfileRecord* created_profile) override {
        std::lock_guard<std::mutex> lock(_mutex);
        _last_user_id = user_id;
        if (_create_result == im::user::CreateUserResult::created &&
            created_profile != nullptr) {
            created_profile->user_id = user_id;
            created_profile->nickname = user_id;
            created_profile->phone = phone;
        }
        return created_profile == nullptr
            ? im::user::CreateUserResult::storage_error
            : _create_result;
    } // CreateUserByPhone：为既有测试替身补齐手机号创建接口并复用指定结果

    im::user::UserAuthLookupResult FindAuthByNickname(
        const std::string& nickname,
        im::user::UserAuthRecord* auth_record) override {
        std::lock_guard<std::mutex> lock(_mutex);
        _last_nickname = nickname;
        if (_auth_result == im::user::UserAuthLookupResult::found &&
            auth_record != nullptr) {
            *auth_record = _auth_record;
        }
        return auth_record == nullptr
            ? im::user::UserAuthLookupResult::storage_error
            : _auth_result;
    } // FindAuthByNickname：记录登录查询并返回测试指定的认证记录或故障

    im::user::UserProfileLookupResult FindProfileByPhone(
        const std::string& phone,
        im::user::UserProfileRecord* profile) override {
        std::lock_guard<std::mutex> lock(_mutex);
        if (_profile_lookup_result == im::user::UserProfileLookupResult::found &&
            profile != nullptr) {
            *profile = _profile_record;
            profile->phone = phone;
        }
        return profile == nullptr
            ? im::user::UserProfileLookupResult::storage_error
            : _profile_lookup_result;
    } // FindProfileByPhone：为既有测试替身补齐手机号资料查询接口

    im::user::UserProfileLookupResult FindProfileById(
        const std::string& user_id,
        im::user::UserProfileRecord* profile) override {
        std::lock_guard<std::mutex> lock(_mutex);
        _last_user_id = user_id;
        if (_profile_lookup_result == im::user::UserProfileLookupResult::found &&
            profile != nullptr) {
            *profile = _profile_record;
        }
        return profile == nullptr
            ? im::user::UserProfileLookupResult::storage_error
            : _profile_lookup_result;
    } // FindProfileById：记录单个资料查询并返回测试指定的资料或故障

    im::user::UserProfileLookupResult FindProfilesByIds(
        const std::vector<std::string>& user_ids,
        std::vector<im::user::UserProfileRecord>* profiles) override {
        std::lock_guard<std::mutex> lock(_mutex);
        _last_user_ids = user_ids;
        if (_profiles_lookup_result == im::user::UserProfileLookupResult::found &&
            profiles != nullptr) {
            *profiles = _profile_records;
        }
        return profiles == nullptr
            ? im::user::UserProfileLookupResult::storage_error
            : _profiles_lookup_result;
    } // FindProfilesByIds：记录去重后的批量 ID 并返回测试指定的资料集合

    im::user::UserProfileUpdateResult UpdateNickname(
        const std::string& user_id,
        const std::string& nickname,
        im::user::UserProfileRecord* updated_profile) override {
        std::lock_guard<std::mutex> lock(_mutex);
        _last_user_id = user_id;
        _last_nickname = nickname;
        if (_profile_update_result == im::user::UserProfileUpdateResult::updated &&
            updated_profile != nullptr) {
            *updated_profile = _updated_profile;
        }
        return updated_profile == nullptr
            ? im::user::UserProfileUpdateResult::storage_error
            : _profile_update_result;
    } // UpdateNickname：记录昵称修改并返回测试指定的修改结果和完整资料

    im::user::UserProfileUpdateResult UpdateDescription(
        const std::string& user_id,
        const std::string& description,
        im::user::UserProfileRecord* updated_profile) override {
        std::lock_guard<std::mutex> lock(_mutex);
        _last_user_id = user_id;
        _last_description = description;
        if (_profile_update_result == im::user::UserProfileUpdateResult::updated &&
            updated_profile != nullptr) {
            *updated_profile = _updated_profile;
        }
        return updated_profile == nullptr
            ? im::user::UserProfileUpdateResult::storage_error
            : _profile_update_result;
    } // UpdateDescription：记录签名修改并返回测试指定的修改结果和完整资料

    im::user::UserProfileUpdateResult UpdateAvatarId(
        const std::string& user_id,
        const std::string& avatar_id,
        im::user::UserProfileRecord* updated_profile) override {
        std::lock_guard<std::mutex> lock(_mutex);
        ++_avatar_update_count;
        _last_user_id = user_id;
        _last_avatar_id = avatar_id;
        if (_profile_update_result == im::user::UserProfileUpdateResult::updated &&
            updated_profile != nullptr) {
            *updated_profile = _updated_profile;
            updated_profile->avatar_id = avatar_id;
        }
        return updated_profile == nullptr
            ? im::user::UserProfileUpdateResult::storage_error
            : _profile_update_result;
    } // UpdateAvatarId：记录头像文件 ID 修改并返回测试指定的完整资料

    im::user::UserProfileUpdateResult UpdatePhone(
        const std::string& user_id,
        const std::string& phone,
        im::user::UserProfileRecord* updated_profile) override {
        std::lock_guard<std::mutex> lock(_mutex);
        _last_user_id = user_id;
        if (_profile_update_result == im::user::UserProfileUpdateResult::updated &&
            updated_profile != nullptr) {
            *updated_profile = _updated_profile;
            updated_profile->phone = phone;
        }
        return updated_profile == nullptr
            ? im::user::UserProfileUpdateResult::storage_error
            : _profile_update_result;
    } // UpdatePhone：为既有测试替身补齐手机号字段更新接口

    void lookup_result(im::user::NicknameLookupResult result) {
        _lookup_result = result;
    } // lookup_result：设置预查询阶段应返回的测试结果

    void create_result(im::user::CreateUserResult result) {
        _create_result = result;
    } // create_result：设置持久化阶段应返回的测试结果

    void auth_result(im::user::UserAuthLookupResult result) {
        std::lock_guard<std::mutex> lock(_mutex);
        _auth_result = result;
    } // auth_result：设置登录认证查询应返回的测试结果

    void auth_record(im::user::UserAuthRecord value) {
        std::lock_guard<std::mutex> lock(_mutex);
        _auth_record = std::move(value);
        _auth_result = im::user::UserAuthLookupResult::found;
    } // auth_record：设置登录认证查询成功时返回的用户记录

    void profile_record(im::user::UserProfileRecord value) {
        std::lock_guard<std::mutex> lock(_mutex);
        _profile_record = std::move(value);
        _profile_lookup_result = im::user::UserProfileLookupResult::found;
    } // profile_record：设置单个资料查询命中时返回的记录

    void profile_records(std::vector<im::user::UserProfileRecord> values) {
        std::lock_guard<std::mutex> lock(_mutex);
        _profile_records = std::move(values);
        _profiles_lookup_result = im::user::UserProfileLookupResult::found;
    } // profile_records：设置批量资料查询命中时返回的记录集合

    void profile_lookup_result(im::user::UserProfileLookupResult result) {
        std::lock_guard<std::mutex> lock(_mutex);
        _profile_lookup_result = result;
        _profiles_lookup_result = result;
    } // profile_lookup_result：同时设置单个与批量资料查询的测试结果

    void profile_update_result(im::user::UserProfileUpdateResult result) {
        std::lock_guard<std::mutex> lock(_mutex);
        _profile_update_result = result;
    } // profile_update_result：设置昵称或签名修改的测试结果

    void updated_profile(im::user::UserProfileRecord value) {
        std::lock_guard<std::mutex> lock(_mutex);
        _updated_profile = std::move(value);
        _profile_update_result = im::user::UserProfileUpdateResult::updated;
    } // updated_profile：设置资料修改成功后返回给索引同步的完整记录

    std::vector<std::string> last_user_ids() const {
        std::lock_guard<std::mutex> lock(_mutex);
        return _last_user_ids;
    } // last_user_ids：返回最近批量查询收到的去重用户 ID

    std::string last_user_id() const {
        std::lock_guard<std::mutex> lock(_mutex);
        return _last_user_id;
    } // last_user_id：返回最近一次创建请求记录的用户 ID

    std::string last_password_value() const {
        std::lock_guard<std::mutex> lock(_mutex);
        return _last_password_value;
    } // last_password_value：返回最近一次创建请求记录的密码表示

    int avatar_update_count() const {
        std::lock_guard<std::mutex> lock(_mutex);
        return _avatar_update_count;
    } // avatar_update_count：返回头像文件 ID 更新调用次数

    std::string last_avatar_id() const {
        std::lock_guard<std::mutex> lock(_mutex);
        return _last_avatar_id;
    } // last_avatar_id：返回最近写入仓储的头像文件 ID

private:
    mutable std::mutex _mutex;
    im::user::NicknameLookupResult _lookup_result{
        im::user::NicknameLookupResult::available};
    im::user::CreateUserResult _create_result{im::user::CreateUserResult::created};
    im::user::UserAuthLookupResult _auth_result{
        im::user::UserAuthLookupResult::not_found};
    im::user::UserAuthRecord _auth_record;
    im::user::UserProfileLookupResult _profile_lookup_result{
        im::user::UserProfileLookupResult::not_found};
    im::user::UserProfileLookupResult _profiles_lookup_result{
        im::user::UserProfileLookupResult::found};
    im::user::UserProfileUpdateResult _profile_update_result{
        im::user::UserProfileUpdateResult::updated};
    im::user::UserProfileRecord _profile_record;
    std::vector<im::user::UserProfileRecord> _profile_records;
    im::user::UserProfileRecord _updated_profile;
    int _avatar_update_count{0};
    std::vector<std::string> _last_user_ids;
    std::string _last_user_id;
    std::string _last_nickname;
    std::string _last_description;
    std::string _last_password_value;
    std::string _last_avatar_id;
};

TEST(UserRegistrationRpcTest, RegistersValidNickname) {
    RunningUserService server;
    ASSERT_TRUE(server.Start());

    brpc::Channel channel;
    ASSERT_TRUE(InitializeUserServiceChannel(&channel, server.port()));
    bite_im::UserService_Stub stub(&channel);

    const auto response = RegisterUser(&stub, "register-1", "alice_01", "Pass123");

    EXPECT_EQ(response.request_id(), "register-1");
    EXPECT_TRUE(response.success());
    EXPECT_TRUE(response.errmsg().empty());
} // RegistersValidNickname：验证合法昵称和密码能通过真实 brpc 链路完成注册

TEST(UserRegistrationRpcTest, RejectsDuplicateNickname) {
    RunningUserService server;
    ASSERT_TRUE(server.Start());

    brpc::Channel channel;
    ASSERT_TRUE(InitializeUserServiceChannel(&channel, server.port()));
    bite_im::UserService_Stub stub(&channel);

    ASSERT_TRUE(RegisterUser(&stub, "register-1", "alice_01", "Pass123").success());
    const auto response = RegisterUser(&stub, "register-2", "alice_01", "Other456");

    EXPECT_EQ(response.request_id(), "register-2");
    EXPECT_FALSE(response.success());
    EXPECT_EQ(response.errmsg(), "用户名已存在");
} // RejectsDuplicateNickname：验证同一服务进程内重复昵称会返回明确的业务失败

TEST(UserRegistrationRpcTest, EnforcesNicknameBoundaries) {
    RunningUserService server;
    ASSERT_TRUE(server.Start());

    brpc::Channel channel;
    ASSERT_TRUE(InitializeUserServiceChannel(&channel, server.port()));
    bite_im::UserService_Stub stub(&channel);

    EXPECT_TRUE(RegisterUser(&stub, "min-name", "abc", "Pass123").success());
    EXPECT_TRUE(RegisterUser(&stub, "max-name", "abcdefghijklmno", "Pass456").success());
    EXPECT_FALSE(RegisterUser(&stub, "short-name", "ab", "Pass789").success());
    EXPECT_FALSE(RegisterUser(&stub, "long-name", "abcdefghijklmnop", "Pass012").success());
    EXPECT_FALSE(RegisterUser(&stub, "bad-name", "bad name", "Pass345").success());
} // EnforcesNicknameBoundaries：验证用户名最短最长边界以及非法字符都会被正确处理

TEST(UserRegistrationRpcTest, EnforcesPasswordBoundaries) {
    RunningUserService server;
    ASSERT_TRUE(server.Start());

    brpc::Channel channel;
    ASSERT_TRUE(InitializeUserServiceChannel(&channel, server.port()));
    bite_im::UserService_Stub stub(&channel);

    EXPECT_TRUE(RegisterUser(&stub, "min-pass", "user001", "Abc123").success());
    EXPECT_TRUE(RegisterUser(&stub, "max-pass", "user002", "Abcdefghijk1234").success());
    EXPECT_FALSE(RegisterUser(&stub, "short-pass", "user003", "Ab123").success());
    EXPECT_FALSE(RegisterUser(&stub, "long-pass", "user004", "Abcdefghijk12345").success());
    EXPECT_FALSE(RegisterUser(&stub, "bad-pass", "user005", "Pass_123").success());
} // EnforcesPasswordBoundaries：验证密码最短最长边界以及非字母数字字符都会被拒绝

TEST(UserRegistrationRpcTest, HashesPasswordBeforeCreatingUser) {
    auto repository = std::make_shared<ControlledUserRepository>();
    RunningUserService server(repository);
    ASSERT_TRUE(server.Start());

    brpc::Channel channel;
    ASSERT_TRUE(InitializeUserServiceChannel(&channel, server.port()));
    bite_im::UserService_Stub stub(&channel);

    const auto response = RegisterUser(&stub, "hash-pass", "alice_02", "Pass123");

    ASSERT_TRUE(response.success());
    EXPECT_FALSE(repository->last_user_id().empty());
    const std::string password_value = repository->last_password_value();
    EXPECT_NE(password_value, "Pass123");
    EXPECT_TRUE(im::user::PasswordHasher(1000U).Verify("Pass123", password_value));
} // HashesPasswordBeforeCreatingUser：验证 RPC 层只把带盐慢哈希表示交给仓储且生成用户 ID

TEST(UserRegistrationRpcTest, WritesCreatedUserToSearchIndex) {
    auto repository = std::make_shared<ControlledUserRepository>();
    auto index_writer = std::make_shared<ControlledUserIndexWriter>();
    RunningUserService server(repository, index_writer);
    ASSERT_TRUE(server.Start());

    brpc::Channel channel;
    ASSERT_TRUE(InitializeUserServiceChannel(&channel, server.port()));
    bite_im::UserService_Stub stub(&channel);

    const auto response =
        RegisterUser(&stub, "index-success", "alice_06", "Pass123");

    ASSERT_TRUE(response.success()) << response.errmsg();
    EXPECT_EQ(index_writer->append_count(), 1);
    EXPECT_FALSE(repository->last_user_id().empty());
    EXPECT_EQ(index_writer->user_id(), repository->last_user_id());
    EXPECT_EQ(index_writer->nickname(), "alice_06");
    EXPECT_TRUE(index_writer->phone().empty());
    EXPECT_TRUE(index_writer->description().empty());
    EXPECT_TRUE(index_writer->avatar_id().empty());
} // WritesCreatedUserToSearchIndex：验证注册成功后使用同一用户 ID 写入课程五字段搜索文档

TEST(UserRegistrationRpcTest, KeepsRegistrationSuccessfulWhenIndexWriteFails) {
    auto repository = std::make_shared<ControlledUserRepository>();
    auto index_writer = std::make_shared<ControlledUserIndexWriter>();
    index_writer->append_result(false);
    RunningUserService server(repository, index_writer);
    ASSERT_TRUE(server.Start());

    brpc::Channel channel;
    ASSERT_TRUE(InitializeUserServiceChannel(&channel, server.port()));
    bite_im::UserService_Stub stub(&channel);

    const auto response =
        RegisterUser(&stub, "index-failure", "alice_07", "Pass123");

    EXPECT_TRUE(response.success());
    EXPECT_TRUE(response.errmsg().empty());
    EXPECT_FALSE(repository->last_user_id().empty());
    EXPECT_EQ(index_writer->append_count(), 1);
} // KeepsRegistrationSuccessfulWhenIndexWriteFails：验证 ES 故障不会把已提交的 MySQL 注册误报为失败

TEST(UserRegistrationRpcTest, FailsClosedWhenNicknameLookupFails) {
    auto repository = std::make_shared<ControlledUserRepository>();
    repository->lookup_result(im::user::NicknameLookupResult::storage_error);
    RunningUserService server(repository);
    ASSERT_TRUE(server.Start());

    brpc::Channel channel;
    ASSERT_TRUE(InitializeUserServiceChannel(&channel, server.port()));
    bite_im::UserService_Stub stub(&channel);

    const auto response = RegisterUser(&stub, "lookup-fail", "alice_03", "Pass123");

    EXPECT_FALSE(response.success());
    EXPECT_EQ(response.errmsg(), "注册服务暂不可用");
    EXPECT_TRUE(repository->last_user_id().empty());
} // FailsClosedWhenNicknameLookupFails：验证预查询存储故障不会被误判为昵称可用

TEST(UserRegistrationRpcTest, MapsInsertRaceAndStorageFailure) {
    auto conflict_repository = std::make_shared<ControlledUserRepository>();
    conflict_repository->create_result(im::user::CreateUserResult::already_exists);
    RunningUserService conflict_server(conflict_repository);
    ASSERT_TRUE(conflict_server.Start());

    brpc::Channel conflict_channel;
    ASSERT_TRUE(InitializeUserServiceChannel(&conflict_channel, conflict_server.port()));
    bite_im::UserService_Stub conflict_stub(&conflict_channel);
    const auto conflict_response =
        RegisterUser(&conflict_stub, "insert-conflict", "alice_04", "Pass123");
    EXPECT_FALSE(conflict_response.success());
    EXPECT_EQ(conflict_response.errmsg(), "用户名已存在");

    auto failure_repository = std::make_shared<ControlledUserRepository>();
    failure_repository->create_result(im::user::CreateUserResult::storage_error);
    RunningUserService failure_server(failure_repository);
    ASSERT_TRUE(failure_server.Start());

    brpc::Channel failure_channel;
    ASSERT_TRUE(InitializeUserServiceChannel(&failure_channel, failure_server.port()));
    bite_im::UserService_Stub failure_stub(&failure_channel);
    const auto failure_response =
        RegisterUser(&failure_stub, "insert-fail", "alice_05", "Pass123");
    EXPECT_FALSE(failure_response.success());
    EXPECT_EQ(failure_response.errmsg(), "注册服务暂不可用");
} // MapsInsertRaceAndStorageFailure：验证唯一冲突与普通写入故障映射为不同 RPC 结果

TEST(UserLoginRpcTest, RegistersThenLogsInWithHashedPassword) {
    auto repository = std::make_shared<im::user::InMemoryUserRepository>();
    auto index_writer = std::make_shared<ControlledUserIndexWriter>();
    auto login_state = std::make_shared<ControlledUserLoginState>();
    RunningUserService server(repository, index_writer, login_state);
    ASSERT_TRUE(server.Start());

    brpc::Channel channel;
    ASSERT_TRUE(InitializeUserServiceChannel(&channel, server.port()));
    bite_im::UserService_Stub stub(&channel);
    ASSERT_TRUE(RegisterUser(&stub, "login-register", "login_user_01", "Pass123").success());

    const auto response =
        LoginUser(&stub, "login-success", "login_user_01", "Pass123");
    EXPECT_EQ(response.request_id(), "login-success");
    EXPECT_TRUE(response.success()) << response.errmsg();
    EXPECT_TRUE(response.errmsg().empty());
    EXPECT_FALSE(response.login_session_id().empty());
    EXPECT_EQ(login_state->create_count(), 1);
    EXPECT_EQ(login_state->session_id(), response.login_session_id());
    EXPECT_FALSE(login_state->user_id().empty());
} // RegistersThenLogsInWithHashedPassword：验证注册摘要能通过真实 RPC 登录并生成同一会话标识

TEST(UserLoginRpcTest, HidesMissingUserAndWrongPasswordBehindSameError) {
    auto repository = std::make_shared<im::user::InMemoryUserRepository>();
    auto login_state = std::make_shared<ControlledUserLoginState>();
    RunningUserService server(
        repository,
        std::make_shared<ControlledUserIndexWriter>(),
        login_state);
    ASSERT_TRUE(server.Start());

    brpc::Channel channel;
    ASSERT_TRUE(InitializeUserServiceChannel(&channel, server.port()));
    bite_im::UserService_Stub stub(&channel);
    ASSERT_TRUE(RegisterUser(&stub, "login-register", "login_user_02", "Pass123").success());

    const auto missing =
        LoginUser(&stub, "login-missing", "missing_user", "Pass123");
    const auto wrong =
        LoginUser(&stub, "login-wrong", "login_user_02", "Wrong456");
    EXPECT_FALSE(missing.success());
    EXPECT_FALSE(wrong.success());
    EXPECT_EQ(missing.errmsg(), "用户名或密码错误");
    EXPECT_EQ(wrong.errmsg(), "用户名或密码错误");
    EXPECT_TRUE(missing.login_session_id().empty());
    EXPECT_TRUE(wrong.login_session_id().empty());
    EXPECT_EQ(login_state->create_count(), 0);
} // HidesMissingUserAndWrongPasswordBehindSameError：验证登录失败不泄露用户名是否存在

TEST(UserLoginRpcTest, FailsClosedWhenAuthStorageFails) {
    auto repository = std::make_shared<ControlledUserRepository>();
    repository->auth_result(im::user::UserAuthLookupResult::storage_error);
    RunningUserService server(repository);
    ASSERT_TRUE(server.Start());

    brpc::Channel channel;
    ASSERT_TRUE(InitializeUserServiceChannel(&channel, server.port()));
    bite_im::UserService_Stub stub(&channel);
    const auto response =
        LoginUser(&stub, "login-auth-failure", "login_user_03", "Pass123");
    EXPECT_FALSE(response.success());
    EXPECT_EQ(response.errmsg(), "登录服务暂不可用");
    EXPECT_TRUE(response.login_session_id().empty());
} // FailsClosedWhenAuthStorageFails：验证 MySQL 认证查询故障不会被误判为普通凭据错误或登录成功

TEST(UserLoginRpcTest, RejectsAtomicallyClaimedOnlineUser) {
    const auto password_value = im::user::PasswordHasher(1000U).Hash("Pass123");
    ASSERT_TRUE(password_value.has_value());
    auto repository = std::make_shared<ControlledUserRepository>();
    repository->auth_record({"online-user-id", *password_value});
    auto login_state = std::make_shared<ControlledUserLoginState>();
    login_state->result(im::user::CreateLoginResult::already_online);
    RunningUserService server(
        repository,
        std::make_shared<ControlledUserIndexWriter>(),
        login_state);
    ASSERT_TRUE(server.Start());

    brpc::Channel channel;
    ASSERT_TRUE(InitializeUserServiceChannel(&channel, server.port()));
    bite_im::UserService_Stub stub(&channel);
    const auto response =
        LoginUser(&stub, "login-online", "login_user_04", "Pass123");
    EXPECT_FALSE(response.success());
    EXPECT_EQ(response.errmsg(), "用户已在其他地方登录");
    EXPECT_EQ(login_state->create_count(), 1);
    EXPECT_EQ(login_state->user_id(), "online-user-id");
} // RejectsAtomicallyClaimedOnlineUser：验证 SET NX 抢占失败会映射为用户已在线

TEST(UserLoginRpcTest, FailsClosedWhenRedisLoginStateFails) {
    const auto password_value = im::user::PasswordHasher(1000U).Hash("Pass123");
    ASSERT_TRUE(password_value.has_value());
    auto repository = std::make_shared<ControlledUserRepository>();
    repository->auth_record({"redis-failure-user-id", *password_value});
    auto login_state = std::make_shared<ControlledUserLoginState>();
    login_state->result(im::user::CreateLoginResult::storage_error);
    RunningUserService server(
        repository,
        std::make_shared<ControlledUserIndexWriter>(),
        login_state);
    ASSERT_TRUE(server.Start());

    brpc::Channel channel;
    ASSERT_TRUE(InitializeUserServiceChannel(&channel, server.port()));
    bite_im::UserService_Stub stub(&channel);
    const auto response =
        LoginUser(&stub, "login-redis-failure", "login_user_05", "Pass123");
    EXPECT_FALSE(response.success());
    EXPECT_EQ(response.errmsg(), "登录服务暂不可用");
    EXPECT_TRUE(response.login_session_id().empty());
} // FailsClosedWhenRedisLoginStateFails：验证 Redis 登录状态故障时服务安全拒绝登录

TEST(UserProfileRpcTest, GetsSingleProfileOnlyWithTrustedUserId) {
    auto repository = std::make_shared<ControlledUserRepository>();
    repository->profile_record({
        "profile-user-1", "alice_11", "你好", "13800138000", "avatar-1"});
    auto avatar_storage = std::make_shared<ControlledUserAvatarStorage>();
    const std::string expected_avatar("A\0B", 3U);
    avatar_storage->avatar("avatar-1", expected_avatar);
    RunningUserService server(
        repository,
        std::make_shared<ControlledUserIndexWriter>(),
        std::make_shared<ControlledUserLoginState>(),
        avatar_storage);
    ASSERT_TRUE(server.Start());

    brpc::Channel channel;
    ASSERT_TRUE(InitializeUserServiceChannel(&channel, server.port()));
    bite_im::UserService_Stub stub(&channel);

    bite_im::GetUserInfoReq missing_id_request;
    missing_id_request.set_request_id("profile-missing-id");
    missing_id_request.set_session_id("client-cannot-replace-gateway");
    bite_im::GetUserInfoRsp missing_id_response;
    brpc::Controller missing_id_controller;
    stub.GetUserInfo(
        &missing_id_controller,
        &missing_id_request,
        &missing_id_response,
        nullptr);
    ASSERT_FALSE(missing_id_controller.Failed());
    EXPECT_FALSE(missing_id_response.success());
    EXPECT_EQ(missing_id_response.errmsg(), "用户身份无效");

    bite_im::GetUserInfoReq request;
    request.set_request_id("profile-single");
    request.set_user_id("profile-user-1");
    bite_im::GetUserInfoRsp response;
    brpc::Controller controller;
    stub.GetUserInfo(&controller, &request, &response, nullptr);
    ASSERT_FALSE(controller.Failed());
    ASSERT_TRUE(response.success()) << response.errmsg();
    EXPECT_EQ(response.user_info().user_id(), "profile-user-1");
    EXPECT_EQ(response.user_info().nickname(), "alice_11");
    EXPECT_EQ(response.user_info().description(), "你好");
    EXPECT_EQ(response.user_info().phone(), "13800138000");
    EXPECT_EQ(response.user_info().avatar(), expected_avatar);
    EXPECT_EQ(avatar_storage->download_count(), 1);

    repository->profile_lookup_result(im::user::UserProfileLookupResult::not_found);
    bite_im::GetUserInfoRsp not_found_response;
    brpc::Controller not_found_controller;
    stub.GetUserInfo(
        &not_found_controller, &request, &not_found_response, nullptr);
    ASSERT_FALSE(not_found_controller.Failed());
    EXPECT_FALSE(not_found_response.success());
    EXPECT_EQ(not_found_response.errmsg(), "未找到用户信息");

    repository->profile_lookup_result(
        im::user::UserProfileLookupResult::storage_error);
    bite_im::GetUserInfoRsp storage_response;
    brpc::Controller storage_controller;
    stub.GetUserInfo(
        &storage_controller, &request, &storage_response, nullptr);
    ASSERT_FALSE(storage_controller.Failed());
    EXPECT_FALSE(storage_response.success());
    EXPECT_EQ(storage_response.errmsg(), "资料服务暂不可用");
} // GetsSingleProfileOnlyWithTrustedUserId：验证可信身份资料查询会按头像 ID 补全二进制内容

TEST(UserProfileRpcTest, DeduplicatesBatchAndFailsWhenAnyDistinctUserIsMissing) {
    auto repository = std::make_shared<ControlledUserRepository>();
    auto avatar_storage = std::make_shared<ControlledUserAvatarStorage>();
    RunningUserService server(
        repository,
        std::make_shared<ControlledUserIndexWriter>(),
        std::make_shared<ControlledUserLoginState>(),
        avatar_storage);
    ASSERT_TRUE(server.Start());

    brpc::Channel channel;
    ASSERT_TRUE(InitializeUserServiceChannel(&channel, server.port()));
    bite_im::UserService_Stub stub(&channel);

    bite_im::GetMultiUserInfoReq empty_request;
    empty_request.set_request_id("profile-empty-batch");
    bite_im::GetMultiUserInfoRsp empty_response;
    brpc::Controller empty_controller;
    stub.GetMultiUserInfo(
        &empty_controller, &empty_request, &empty_response, nullptr);
    ASSERT_FALSE(empty_controller.Failed());
    EXPECT_TRUE(empty_response.success()) << empty_response.errmsg();
    EXPECT_EQ(empty_response.users_info_size(), 0);

    repository->profile_records({
        {"profile-user-1", "alice_12", "desc-1", "", ""},
        {"profile-user-2", "alice_13", "desc-2", "", ""}});
    bite_im::GetMultiUserInfoReq request;
    request.set_request_id("profile-batch");
    request.add_users_id("profile-user-1");
    request.add_users_id("profile-user-1");
    request.add_users_id("profile-user-2");
    bite_im::GetMultiUserInfoRsp response;
    brpc::Controller controller;
    stub.GetMultiUserInfo(&controller, &request, &response, nullptr);
    ASSERT_FALSE(controller.Failed());
    ASSERT_TRUE(response.success()) << response.errmsg();
    EXPECT_EQ(response.users_info_size(), 2);
    ASSERT_EQ(repository->last_user_ids().size(), 2U);
    EXPECT_EQ(avatar_storage->download_many_count(), 0);

    repository->profile_lookup_result(im::user::UserProfileLookupResult::not_found);
    bite_im::GetMultiUserInfoRsp missing_response;
    brpc::Controller missing_controller;
    stub.GetMultiUserInfo(
        &missing_controller, &request, &missing_response, nullptr);
    ASSERT_FALSE(missing_controller.Failed());
    EXPECT_FALSE(missing_response.success());
    EXPECT_EQ(missing_response.errmsg(), "部分用户信息不存在");
    EXPECT_EQ(missing_response.users_info_size(), 0);

    repository->profile_lookup_result(
        im::user::UserProfileLookupResult::storage_error);
    bite_im::GetMultiUserInfoRsp storage_response;
    brpc::Controller storage_controller;
    stub.GetMultiUserInfo(
        &storage_controller, &request, &storage_response, nullptr);
    ASSERT_FALSE(storage_controller.Failed());
    EXPECT_FALSE(storage_response.success());
    EXPECT_EQ(storage_response.errmsg(), "资料服务暂不可用");
    EXPECT_EQ(storage_response.users_info_size(), 0);
} // DeduplicatesBatchAndFailsWhenAnyDistinctUserIsMissing：验证重复 ID 去重且 1A 缺失语义整批失败

TEST(UserAvatarRpcTest, RejectsMissingIdentityEmptyAndOversizedAvatarBeforeUpload) {
    auto repository = std::make_shared<ControlledUserRepository>();
    repository->profile_record({"avatar-user-1", "avatar_1", "", "", ""});
    auto avatar_storage = std::make_shared<ControlledUserAvatarStorage>();
    RunningUserService server(
        repository,
        std::make_shared<ControlledUserIndexWriter>(),
        std::make_shared<ControlledUserLoginState>(),
        avatar_storage);
    ASSERT_TRUE(server.Start());

    brpc::Channel channel;
    ASSERT_TRUE(InitializeUserServiceChannel(&channel, server.port()));
    bite_im::UserService_Stub stub(&channel);

    bite_im::SetUserAvatarReq request;
    request.set_request_id("avatar-invalid");
    bite_im::SetUserAvatarRsp response;
    brpc::Controller controller;
    stub.SetUserAvatar(&controller, &request, &response, nullptr);
    ASSERT_FALSE(controller.Failed());
    EXPECT_FALSE(response.success());
    EXPECT_EQ(response.errmsg(), "用户身份无效");

    request.set_user_id("avatar-user-1");
    bite_im::SetUserAvatarRsp empty_response;
    brpc::Controller empty_controller;
    stub.SetUserAvatar(&empty_controller, &request, &empty_response, nullptr);
    ASSERT_FALSE(empty_controller.Failed());
    EXPECT_FALSE(empty_response.success());
    EXPECT_EQ(empty_response.errmsg(), "头像大小不合法");

    request.set_avatar(std::string(2U * 1024U * 1024U + 1U, 'x'));
    bite_im::SetUserAvatarRsp oversized_response;
    brpc::Controller oversized_controller;
    stub.SetUserAvatar(
        &oversized_controller, &request, &oversized_response, nullptr);
    ASSERT_FALSE(oversized_controller.Failed());
    EXPECT_FALSE(oversized_response.success());
    EXPECT_EQ(oversized_response.errmsg(), "头像大小不合法");
    EXPECT_EQ(avatar_storage->upload_count(), 0);
    EXPECT_EQ(repository->avatar_update_count(), 0);
} // RejectsMissingIdentityEmptyAndOversizedAvatarBeforeUpload：验证 1A 身份与头像大小边界在文件调用前拒绝

TEST(UserAvatarRpcTest, UpdatesMysqlAndKeepsSuccessWhenIndexSyncFails) {
    auto repository = std::make_shared<ControlledUserRepository>();
    repository->profile_record({
        "avatar-user-2", "avatar_2", "签名", "13800138000", "avatar-old"});
    repository->updated_profile({
        "avatar-user-2", "avatar_2", "签名", "13800138000", "avatar-old"});
    auto avatar_storage = std::make_shared<ControlledUserAvatarStorage>();
    avatar_storage->upload_result(true, "avatar-new");
    auto index_writer = std::make_shared<ControlledUserIndexWriter>();
    index_writer->append_result(false);
    RunningUserService server(
        repository,
        index_writer,
        std::make_shared<ControlledUserLoginState>(),
        avatar_storage);
    ASSERT_TRUE(server.Start());

    brpc::Channel channel;
    ASSERT_TRUE(InitializeUserServiceChannel(&channel, server.port()));
    bite_im::UserService_Stub stub(&channel);
    bite_im::SetUserAvatarReq request;
    request.set_request_id("avatar-update");
    request.set_user_id("avatar-user-2");
    const std::string avatar("PNG\0DATA", 8U);
    request.set_avatar(avatar);
    bite_im::SetUserAvatarRsp response;
    brpc::Controller controller;
    stub.SetUserAvatar(&controller, &request, &response, nullptr);
    ASSERT_FALSE(controller.Failed());
    EXPECT_TRUE(response.success()) << response.errmsg();
    EXPECT_EQ(avatar_storage->upload_count(), 1);
    EXPECT_EQ(avatar_storage->last_avatar(), avatar);
    EXPECT_EQ(repository->avatar_update_count(), 1);
    EXPECT_EQ(repository->last_avatar_id(), "avatar-new");
    EXPECT_EQ(index_writer->append_count(), 1);
    EXPECT_EQ(index_writer->avatar_id(), "avatar-new");
} // UpdatesMysqlAndKeepsSuccessWhenIndexSyncFails：验证头像上传后以 MySQL 成功为准并尽力同步 ES

TEST(UserAvatarRpcTest, HandlesMissingUserUploadFailureAndMysqlFailure) {
    auto repository = std::make_shared<ControlledUserRepository>();
    auto avatar_storage = std::make_shared<ControlledUserAvatarStorage>();
    RunningUserService server(
        repository,
        std::make_shared<ControlledUserIndexWriter>(),
        std::make_shared<ControlledUserLoginState>(),
        avatar_storage);
    ASSERT_TRUE(server.Start());

    brpc::Channel channel;
    ASSERT_TRUE(InitializeUserServiceChannel(&channel, server.port()));
    bite_im::UserService_Stub stub(&channel);
    bite_im::SetUserAvatarReq request;
    request.set_request_id("avatar-missing-user");
    request.set_user_id("avatar-user-3");
    request.set_avatar("data");
    bite_im::SetUserAvatarRsp missing_response;
    brpc::Controller missing_controller;
    stub.SetUserAvatar(
        &missing_controller, &request, &missing_response, nullptr);
    ASSERT_FALSE(missing_controller.Failed());
    EXPECT_FALSE(missing_response.success());
    EXPECT_EQ(missing_response.errmsg(), "未找到用户信息");
    EXPECT_EQ(avatar_storage->upload_count(), 0);

    repository->profile_record({"avatar-user-3", "avatar_3", "", "", ""});
    avatar_storage->upload_result(false);
    bite_im::SetUserAvatarRsp upload_response;
    brpc::Controller upload_controller;
    stub.SetUserAvatar(&upload_controller, &request, &upload_response, nullptr);
    ASSERT_FALSE(upload_controller.Failed());
    EXPECT_FALSE(upload_response.success());
    EXPECT_EQ(upload_response.errmsg(), "头像文件暂不可用");
    EXPECT_EQ(avatar_storage->upload_count(), 1);
    EXPECT_EQ(repository->avatar_update_count(), 0);

    avatar_storage->upload_result(true, "orphan-avatar");
    repository->profile_update_result(
        im::user::UserProfileUpdateResult::storage_error);
    bite_im::SetUserAvatarRsp mysql_response;
    brpc::Controller mysql_controller;
    stub.SetUserAvatar(&mysql_controller, &request, &mysql_response, nullptr);
    ASSERT_FALSE(mysql_controller.Failed());
    EXPECT_FALSE(mysql_response.success());
    EXPECT_EQ(mysql_response.errmsg(), "资料服务暂不可用");
    EXPECT_EQ(avatar_storage->upload_count(), 2);
    EXPECT_EQ(repository->avatar_update_count(), 1);
} // HandlesMissingUserUploadFailureAndMysqlFailure：验证用户缺失、上传故障和上传后 MySQL 故障的安全边界

TEST(UserAvatarRpcTest, StrictlyFailsWhenReferencedAvatarCannotBeDownloaded) {
    auto repository = std::make_shared<ControlledUserRepository>();
    repository->profile_record({
        "avatar-user-4", "avatar_4", "", "", "missing-avatar"});
    auto avatar_storage = std::make_shared<ControlledUserAvatarStorage>();
    RunningUserService server(
        repository,
        std::make_shared<ControlledUserIndexWriter>(),
        std::make_shared<ControlledUserLoginState>(),
        avatar_storage);
    ASSERT_TRUE(server.Start());

    brpc::Channel channel;
    ASSERT_TRUE(InitializeUserServiceChannel(&channel, server.port()));
    bite_im::UserService_Stub stub(&channel);
    bite_im::GetUserInfoReq request;
    request.set_request_id("avatar-download-missing");
    request.set_user_id("avatar-user-4");
    bite_im::GetUserInfoRsp response;
    brpc::Controller controller;
    stub.GetUserInfo(&controller, &request, &response, nullptr);
    ASSERT_FALSE(controller.Failed());
    EXPECT_FALSE(response.success());
    EXPECT_EQ(response.errmsg(), "头像文件暂不可用");
    EXPECT_FALSE(response.has_user_info());
} // StrictlyFailsWhenReferencedAvatarCannotBeDownloaded：验证非空头像引用缺失不会被伪装成默认头像

TEST(UserAvatarRpcTest, DeduplicatesBatchAvatarDownloadAndRejectsPartialMap) {
    auto repository = std::make_shared<ControlledUserRepository>();
    repository->profile_records({
        {"avatar-user-5", "avatar_5", "", "", "shared-avatar"},
        {"avatar-user-6", "avatar_6", "", "", "shared-avatar"},
        {"avatar-user-7", "avatar_7", "", "", ""}});
    auto avatar_storage = std::make_shared<ControlledUserAvatarStorage>();
    const std::string shared_avatar("A\0B", 3U);
    avatar_storage->avatar("shared-avatar", shared_avatar);
    RunningUserService server(
        repository,
        std::make_shared<ControlledUserIndexWriter>(),
        std::make_shared<ControlledUserLoginState>(),
        avatar_storage);
    ASSERT_TRUE(server.Start());

    brpc::Channel channel;
    ASSERT_TRUE(InitializeUserServiceChannel(&channel, server.port()));
    bite_im::UserService_Stub stub(&channel);
    bite_im::GetMultiUserInfoReq request;
    request.set_request_id("avatar-batch");
    request.add_users_id("avatar-user-5");
    request.add_users_id("avatar-user-6");
    request.add_users_id("avatar-user-7");
    bite_im::GetMultiUserInfoRsp response;
    brpc::Controller controller;
    stub.GetMultiUserInfo(&controller, &request, &response, nullptr);
    ASSERT_FALSE(controller.Failed());
    ASSERT_TRUE(response.success()) << response.errmsg();
    ASSERT_EQ(avatar_storage->last_file_ids().size(), 1U);
    EXPECT_EQ(avatar_storage->last_file_ids()[0], "shared-avatar");
    EXPECT_EQ(response.users_info().at("avatar-user-5").avatar(), shared_avatar);
    EXPECT_EQ(response.users_info().at("avatar-user-6").avatar(), shared_avatar);
    EXPECT_TRUE(response.users_info().at("avatar-user-7").avatar().empty());

    auto partial_storage = std::make_shared<ControlledUserAvatarStorage>();
    partial_storage->download_many_result(true);
    RunningUserService partial_server(
        repository,
        std::make_shared<ControlledUserIndexWriter>(),
        std::make_shared<ControlledUserLoginState>(),
        partial_storage);
    ASSERT_TRUE(partial_server.Start());
    brpc::Channel partial_channel;
    ASSERT_TRUE(InitializeUserServiceChannel(&partial_channel, partial_server.port()));
    bite_im::UserService_Stub partial_stub(&partial_channel);
    bite_im::GetMultiUserInfoRsp partial_response;
    brpc::Controller partial_controller;
    partial_stub.GetMultiUserInfo(
        &partial_controller, &request, &partial_response, nullptr);
    ASSERT_FALSE(partial_controller.Failed());
    EXPECT_FALSE(partial_response.success());
    EXPECT_EQ(partial_response.errmsg(), "头像文件暂不可用");
    EXPECT_EQ(partial_response.users_info_size(), 0);
} // DeduplicatesBatchAvatarDownloadAndRejectsPartialMap：验证批量头像去重且任一文件缺失时整批失败

TEST(UserProfileRpcTest, UpdatesNicknameAndKeepsMysqlSuccessWhenIndexFails) {
    auto repository = std::make_shared<ControlledUserRepository>();
    repository->updated_profile({
        "profile-user-3", "alice_14", "desc", "13900139000", "avatar-3"});
    auto index_writer = std::make_shared<ControlledUserIndexWriter>();
    index_writer->append_result(false);
    RunningUserService server(repository, index_writer);
    ASSERT_TRUE(server.Start());

    brpc::Channel channel;
    ASSERT_TRUE(InitializeUserServiceChannel(&channel, server.port()));
    bite_im::UserService_Stub stub(&channel);
    bite_im::SetUserNicknameReq request;
    request.set_request_id("profile-nickname");
    request.set_user_id("profile-user-3");
    request.set_nickname("alice_14");
    bite_im::SetUserNicknameRsp response;
    brpc::Controller controller;
    stub.SetUserNickname(&controller, &request, &response, nullptr);
    ASSERT_FALSE(controller.Failed());
    EXPECT_TRUE(response.success()) << response.errmsg();
    EXPECT_EQ(index_writer->append_count(), 1);
    EXPECT_EQ(index_writer->nickname(), "alice_14");
    EXPECT_EQ(index_writer->description(), "desc");
} // UpdatesNicknameAndKeepsMysqlSuccessWhenIndexFails：验证 2A 以 MySQL 成功为准并保留完整 ES 覆盖字段

TEST(UserProfileRpcTest, RejectsInvalidAndConflictingNicknames) {
    auto repository = std::make_shared<ControlledUserRepository>();
    RunningUserService server(repository);
    ASSERT_TRUE(server.Start());

    brpc::Channel channel;
    ASSERT_TRUE(InitializeUserServiceChannel(&channel, server.port()));
    bite_im::UserService_Stub stub(&channel);

    bite_im::SetUserNicknameReq invalid_request;
    invalid_request.set_request_id("profile-invalid-nickname");
    invalid_request.set_user_id("profile-user-4");
    invalid_request.set_nickname("x!");
    bite_im::SetUserNicknameRsp invalid_response;
    brpc::Controller invalid_controller;
    stub.SetUserNickname(
        &invalid_controller, &invalid_request, &invalid_response, nullptr);
    ASSERT_FALSE(invalid_controller.Failed());
    EXPECT_FALSE(invalid_response.success());
    EXPECT_EQ(invalid_response.errmsg(), "用户名格式不合法");

    repository->profile_update_result(
        im::user::UserProfileUpdateResult::already_exists);
    bite_im::SetUserNicknameReq conflict_request;
    conflict_request.set_request_id("profile-conflict-nickname");
    conflict_request.set_user_id("profile-user-4");
    conflict_request.set_nickname("alice_15");
    bite_im::SetUserNicknameRsp conflict_response;
    brpc::Controller conflict_controller;
    stub.SetUserNickname(
        &conflict_controller, &conflict_request, &conflict_response, nullptr);
    ASSERT_FALSE(conflict_controller.Failed());
    EXPECT_FALSE(conflict_response.success());
    EXPECT_EQ(conflict_response.errmsg(), "用户名已存在");

    repository->profile_update_result(
        im::user::UserProfileUpdateResult::storage_error);
    bite_im::SetUserNicknameRsp storage_response;
    brpc::Controller storage_controller;
    stub.SetUserNickname(
        &storage_controller, &conflict_request, &storage_response, nullptr);
    ASSERT_FALSE(storage_controller.Failed());
    EXPECT_FALSE(storage_response.success());
    EXPECT_EQ(storage_response.errmsg(), "资料服务暂不可用");
} // RejectsInvalidAndConflictingNicknames：验证昵称格式错误与最终唯一索引冲突分别拒绝

TEST(UserProfileRpcTest, UpdatesUtf8DescriptionAndRejectsLengthBoundary) {
    auto repository = std::make_shared<ControlledUserRepository>();
    repository->updated_profile({
        "profile-user-5", "alice_16", "即时通讯", "", ""});
    auto index_writer = std::make_shared<ControlledUserIndexWriter>();
    RunningUserService server(repository, index_writer);
    ASSERT_TRUE(server.Start());

    brpc::Channel channel;
    ASSERT_TRUE(InitializeUserServiceChannel(&channel, server.port()));
    bite_im::UserService_Stub stub(&channel);

    bite_im::SetUserDescriptionReq request;
    request.set_request_id("profile-description");
    request.set_user_id("profile-user-5");
    request.set_description("即时通讯");
    bite_im::SetUserDescriptionRsp response;
    brpc::Controller controller;
    stub.SetUserDescription(&controller, &request, &response, nullptr);
    ASSERT_FALSE(controller.Failed());
    EXPECT_TRUE(response.success()) << response.errmsg();
    EXPECT_EQ(index_writer->description(), "即时通讯");

    bite_im::SetUserDescriptionReq invalid_request;
    invalid_request.set_request_id("profile-invalid-description");
    invalid_request.set_user_id("profile-user-5");
    invalid_request.set_description(std::string(65U, 'a'));
    bite_im::SetUserDescriptionRsp invalid_response;
    brpc::Controller invalid_controller;
    stub.SetUserDescription(
        &invalid_controller, &invalid_request, &invalid_response, nullptr);
    ASSERT_FALSE(invalid_controller.Failed());
    EXPECT_FALSE(invalid_response.success());
    EXPECT_EQ(invalid_response.errmsg(), "用户签名格式不合法");

    repository->profile_update_result(
        im::user::UserProfileUpdateResult::not_found);
    bite_im::SetUserDescriptionRsp missing_response;
    brpc::Controller missing_controller;
    stub.SetUserDescription(
        &missing_controller, &request, &missing_response, nullptr);
    ASSERT_FALSE(missing_controller.Failed());
    EXPECT_FALSE(missing_response.success());
    EXPECT_EQ(missing_response.errmsg(), "未找到用户信息");
} // UpdatesUtf8DescriptionAndRejectsLengthBoundary：验证合法中文签名成功且超过 64 个码点被拒绝

} // namespace
