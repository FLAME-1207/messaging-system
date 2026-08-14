#include "im/file/file_service_impl.h"
#include "im/message/brpc_message_file_storage.h"
#include "im/message/brpc_message_user_reader.h"
#include "im/message/message_persistence_handler.h"
#include "im/message/message_storage_service_impl.h"
#include "im/rpc/channel.h"
#include "im/storage/local_file_storage.h"
#include "user.pb.h"

#include <brpc/channel.h>
#include <brpc/closure_guard.h>
#include <brpc/controller.h>
#include <brpc/server.h>
#include <gtest/gtest.h>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace {

class FakeMessageRepository final : public im::message::MessageRepository {
public:
    im::message::StoreMessageResult Store(
        const im::message::MessageRecord& message) override {
        if (_events != nullptr) {
            _events->push_back("repository");
        }
        if (_throw_on_store) {
            throw std::runtime_error("repository failure");
        }
        _stored.push_back(message);
        return _store_result;
    } // Store：记录消息与调用顺序并按测试配置返回或抛异常

    im::message::LoadMessageResult LoadRecent(
        const std::string& chat_session_id,
        std::size_t count,
        std::vector<im::message::MessageRecord>* messages) override {
        ++_recent_calls;
        _last_session_id = chat_session_id;
        _last_count = count;
        if (_load_result != im::message::LoadMessageResult::loaded ||
            messages == nullptr) {
            return im::message::LoadMessageResult::storage_error;
        }
        *messages = _recent;
        return im::message::LoadMessageResult::loaded;
    } // LoadRecent：记录查询参数并返回预设最近消息或存储故障

    im::message::LoadMessageResult LoadHistory(
        const std::string& chat_session_id,
        std::int64_t start_time,
        std::int64_t over_time,
        std::vector<im::message::MessageRecord>* messages) override {
        ++_history_calls;
        _last_session_id = chat_session_id;
        _last_start_time = start_time;
        _last_over_time = over_time;
        if (_load_result != im::message::LoadMessageResult::loaded ||
            messages == nullptr) {
            return im::message::LoadMessageResult::storage_error;
        }
        *messages = _history;
        return im::message::LoadMessageResult::loaded;
    } // LoadHistory：记录闭区间并返回预设历史消息或存储故障

    im::message::StoreMessageResult _store_result{
        im::message::StoreMessageResult::stored};
    im::message::LoadMessageResult _load_result{
        im::message::LoadMessageResult::loaded};
    bool _throw_on_store{false};
    std::vector<std::string>* _events{nullptr};
    std::vector<im::message::MessageRecord> _stored;
    std::vector<im::message::MessageRecord> _recent;
    std::vector<im::message::MessageRecord> _history;
    int _recent_calls{0};
    int _history_calls{0};
    std::string _last_session_id;
    std::size_t _last_count{0};
    std::int64_t _last_start_time{0};
    std::int64_t _last_over_time{0};
};

class FakeMessageTextIndex final : public im::message::MessageTextIndex {
public:
    bool Append(const im::message::MessageRecord& message) override {
        if (_events != nullptr) {
            _events->push_back("index");
        }
        _appended.push_back(message);
        return _append_result;
    } // Append：记录文字消息与调用顺序并返回测试配置结果

    im::message::SearchMessageResult Search(
        const std::string& key,
        const std::string& chat_session_id,
        std::vector<im::message::MessageRecord>* messages) override {
        ++_search_calls;
        _last_key = key;
        _last_session_id = chat_session_id;
        if (_search_result != im::message::SearchMessageResult::loaded ||
            messages == nullptr) {
            return im::message::SearchMessageResult::storage_error;
        }
        *messages = _search_messages;
        return im::message::SearchMessageResult::loaded;
    } // Search：记录会话关键字并返回预设命中或索引故障

    bool _append_result{true};
    im::message::SearchMessageResult _search_result{
        im::message::SearchMessageResult::loaded};
    std::vector<std::string>* _events{nullptr};
    std::vector<im::message::MessageRecord> _appended;
    std::vector<im::message::MessageRecord> _search_messages;
    int _search_calls{0};
    std::string _last_key;
    std::string _last_session_id;
};

class FakeMessageFileStorage final : public im::message::MessageFileStorage {
public:
    struct UploadCall {
        std::string _request_id;
        std::string _user_id;
        std::string _file_name;
        std::int64_t _file_size{0};
        std::string _content;
    };

    bool Upload(
        const std::string& request_id,
        const std::string& user_id,
        const std::string& file_name,
        std::int64_t file_size,
        const std::string& content,
        std::string* file_id) override {
        _uploads.push_back({request_id, user_id, file_name, file_size, content});
        if (!_upload_result || file_id == nullptr) {
            return false;
        }
        *file_id = "stored-" + request_id;
        return true;
    } // Upload：记录附件上传参数并生成与消息 ID 对应的测试文件 ID

    bool DownloadMany(
        const std::string& request_id,
        const std::vector<std::string>& file_ids,
        std::unordered_map<std::string, std::string>* contents) override {
        ++_download_calls;
        _last_download_request_id = request_id;
        _last_file_ids = file_ids;
        if (!_download_result || contents == nullptr) {
            return false;
        }
        *contents = _contents;
        return true;
    } // DownloadMany：记录批量文件请求并返回预设内容或依赖故障

    bool _upload_result{true};
    bool _download_result{true};
    std::vector<UploadCall> _uploads;
    std::unordered_map<std::string, std::string> _contents;
    int _download_calls{0};
    std::string _last_download_request_id;
    std::vector<std::string> _last_file_ids;
};

class FakeMessageUserReader final : public im::message::MessageUserReader {
public:
    bool ReadMany(
        const std::string& request_id,
        const std::vector<std::string>& user_ids,
        std::unordered_map<std::string, bite_im::UserInfo>* users) override {
        ++_calls;
        _last_request_id = request_id;
        _last_user_ids = user_ids;
        if (!_result || users == nullptr) {
            return false;
        }
        *users = _users;
        return true;
    } // ReadMany：记录批量用户请求并返回预设资料或依赖故障

    bool _result{true};
    std::unordered_map<std::string, bite_im::UserInfo> _users;
    int _calls{0};
    std::string _last_request_id;
    std::vector<std::string> _last_user_ids;
};

bite_im::UserInfo MakeUser(const std::string& user_id) {
    bite_im::UserInfo user;
    user.set_user_id(user_id);
    user.set_nickname("用户-" + user_id);
    return user;
} // MakeUser：构造用户 ID 自洽的公开资料

bite_im::MessageInfo MakeTextMessage(
    const std::string& message_id = "message-text") {
    bite_im::MessageInfo message;
    message.set_message_id(message_id);
    message.set_chat_session_id("chat-1");
    message.set_timestamp(100);
    message.mutable_sender()->CopyFrom(MakeUser("user-1"));
    message.mutable_message()->set_message_type(bite_im::STRING);
    message.mutable_message()->mutable_string_message()->set_content("你好");
    return message;
} // MakeTextMessage：构造合法完整文字消息

bite_im::MessageInfo MakeBinaryMessage(
    bite_im::MessageType type,
    const std::string& message_id,
    const std::string& content) {
    bite_im::MessageInfo message;
    message.set_message_id(message_id);
    message.set_chat_session_id("chat-1");
    message.set_timestamp(100);
    message.mutable_sender()->CopyFrom(MakeUser("user-1"));
    message.mutable_message()->set_message_type(type);
    if (type == bite_im::IMAGE) {
        message.mutable_message()->mutable_image_message()->set_image_content(content);
    } else if (type == bite_im::FILE) {
        auto* file = message.mutable_message()->mutable_file_message();
        file->set_file_name("a.bin");
        file->set_file_size(static_cast<std::int64_t>(content.size()));
        file->set_file_contents(content);
    } else if (type == bite_im::SPEECH) {
        message.mutable_message()->mutable_speech_message()->set_file_contents(content);
    }
    return message;
} // MakeBinaryMessage：按类型构造内联图片、文件或语音完整消息

im::message::MessageRecord MakeRecord(
    bite_im::MessageType type,
    const std::string& message_id,
    const std::string& user_id,
    std::int64_t timestamp) {
    im::message::MessageRecord record;
    record._message_id = message_id;
    record._chat_session_id = "chat-1";
    record._user_id = user_id;
    record._message_type = type;
    record._create_time = timestamp;
    if (type == bite_im::STRING) {
        record._content = "文字-" + message_id;
    } else {
        record._file_id = "file-" + message_id;
        record._file_size = 4;
        if (type == bite_im::FILE) {
            record._file_name = "a.bin";
        }
    }
    return record;
} // MakeRecord：构造满足查询补全约束的消息业务记录

TEST(MessagePersistenceHandlerTest, StoresTextInIndexBeforeMysql) {
    auto repository = std::make_shared<FakeMessageRepository>();
    auto index = std::make_shared<FakeMessageTextIndex>();
    auto files = std::make_shared<FakeMessageFileStorage>();
    std::vector<std::string> events;
    repository->_events = &events;
    index->_events = &events;
    im::message::MessagePersistenceHandler handler(repository, index, files);

    handler.Handle(MakeTextMessage().SerializeAsString());

    ASSERT_EQ(events, (std::vector<std::string>{"index", "repository"}));
    ASSERT_EQ(index->_appended.size(), 1U);
    ASSERT_EQ(repository->_stored.size(), 1U);
    EXPECT_EQ(repository->_stored[0]._content, "你好");
    EXPECT_TRUE(repository->_stored[0]._file_id.empty());
    EXPECT_TRUE(files->_uploads.empty());
} // StoresTextInIndexBeforeMysql：锁定课程文字消息先写 ES 再写 MySQL 的调用顺序

TEST(MessagePersistenceHandlerTest, StoresImageFileAndSpeechMetadata) {
    auto repository = std::make_shared<FakeMessageRepository>();
    auto index = std::make_shared<FakeMessageTextIndex>();
    auto files = std::make_shared<FakeMessageFileStorage>();
    im::message::MessagePersistenceHandler handler(repository, index, files);

    handler.Handle(MakeBinaryMessage(
        bite_im::IMAGE, "message-image", "img1").SerializeAsString());
    handler.Handle(MakeBinaryMessage(
        bite_im::FILE, "message-file", "file").SerializeAsString());
    handler.Handle(MakeBinaryMessage(
        bite_im::SPEECH, "message-speech", "wave").SerializeAsString());

    ASSERT_EQ(files->_uploads.size(), 3U);
    ASSERT_EQ(repository->_stored.size(), 3U);
    EXPECT_EQ(repository->_stored[0]._file_id, "stored-message-image");
    EXPECT_EQ(repository->_stored[0]._file_size, 4);
    EXPECT_EQ(repository->_stored[1]._file_name, "a.bin");
    EXPECT_EQ(repository->_stored[1]._file_size, 4);
    EXPECT_EQ(repository->_stored[2]._file_id, "stored-message-speech");
    EXPECT_EQ(repository->_stored[2]._file_size, 4);
    EXPECT_TRUE(index->_appended.empty());
} // StoresImageFileAndSpeechMetadata：验证三类附件先上传并以初始化后的文件元数据写入仓储

TEST(MessagePersistenceHandlerTest, RejectsMalformedAndInvalidWithoutDependencies) {
    auto repository = std::make_shared<FakeMessageRepository>();
    auto index = std::make_shared<FakeMessageTextIndex>();
    auto files = std::make_shared<FakeMessageFileStorage>();
    im::message::MessagePersistenceHandler handler(repository, index, files);

    handler.Handle("not-protobuf");
    auto invalid = MakeTextMessage("invalid-message");
    invalid.mutable_message()->mutable_string_message()->clear_content();
    handler.Handle(invalid.SerializeAsString());

    EXPECT_TRUE(repository->_stored.empty());
    EXPECT_TRUE(index->_appended.empty());
    EXPECT_TRUE(files->_uploads.empty());
} // RejectsMalformedAndInvalidWithoutDependencies：验证解析失败和空正文均不访问任何下游

TEST(MessagePersistenceHandlerTest, StopsAfterIndexOrFileFailure) {
    auto repository = std::make_shared<FakeMessageRepository>();
    auto index = std::make_shared<FakeMessageTextIndex>();
    auto files = std::make_shared<FakeMessageFileStorage>();
    im::message::MessagePersistenceHandler handler(repository, index, files);

    index->_append_result = false;
    handler.Handle(MakeTextMessage().SerializeAsString());
    EXPECT_TRUE(repository->_stored.empty());

    index->_append_result = true;
    files->_upload_result = false;
    handler.Handle(MakeBinaryMessage(
        bite_im::IMAGE, "message-image", "img1").SerializeAsString());
    EXPECT_TRUE(repository->_stored.empty());
} // StopsAfterIndexOrFileFailure：验证 ES 或文件依赖失败后不继续写 MySQL

TEST(MessagePersistenceHandlerTest, ContainsDuplicateStorageAndExceptionFailures) {
    auto repository = std::make_shared<FakeMessageRepository>();
    auto index = std::make_shared<FakeMessageTextIndex>();
    auto files = std::make_shared<FakeMessageFileStorage>();
    im::message::MessagePersistenceHandler handler(repository, index, files);

    repository->_store_result = im::message::StoreMessageResult::duplicate;
    EXPECT_NO_THROW(handler.Handle(MakeTextMessage("duplicate").SerializeAsString()));
    repository->_store_result = im::message::StoreMessageResult::storage_error;
    EXPECT_NO_THROW(handler.Handle(MakeTextMessage("storage-error").SerializeAsString()));
    repository->_throw_on_store = true;
    EXPECT_NO_THROW(handler.Handle(MakeTextMessage("exception").SerializeAsString()));
    EXPECT_EQ(repository->_stored.size(), 2U);
    EXPECT_EQ(index->_appended.size(), 3U);
} // ContainsDuplicateStorageAndExceptionFailures：验证重复、仓储故障和异常均被隔离为可供 1B ACK 的正常返回

int FindAvailableMessagePort() {
    const int socket_fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (socket_fd < 0) {
        return -1;
    }
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port = htons(0);
    if (::bind(
            socket_fd,
            reinterpret_cast<const sockaddr*>(&address),
            sizeof(address)) != 0) {
        ::close(socket_fd);
        return -1;
    }
    socklen_t length = sizeof(address);
    if (::getsockname(
            socket_fd,
            reinterpret_cast<sockaddr*>(&address),
            &length) != 0) {
        ::close(socket_fd);
        return -1;
    }
    const int port = static_cast<int>(ntohs(address.sin_port));
    ::close(socket_fd);
    return port;
} // FindAvailableMessagePort：向操作系统申请消息存储 brpc 测试临时端口

class MessageStorageRpcFixture {
public:
    MessageStorageRpcFixture()
        : _repository(std::make_shared<FakeMessageRepository>()),
          _index(std::make_shared<FakeMessageTextIndex>()),
          _files(std::make_shared<FakeMessageFileStorage>()),
          _users(std::make_shared<FakeMessageUserReader>()),
          _service(_repository, _index, _files, _users) {
        if (_server.AddService(
                &_service, brpc::SERVER_DOESNT_OWN_SERVICE) != 0) {
            throw std::runtime_error("failed to add message storage service");
        }
        _port = FindAvailableMessagePort();
        if (_port <= 0) {
            throw std::runtime_error("failed to allocate message storage port");
        }
        brpc::ServerOptions server_options;
        server_options.has_builtin_services = false;
        server_options.num_threads = 2;
        if (_server.Start(_port, &server_options) != 0) {
            throw std::runtime_error("failed to start message storage service");
        }
        _running = true;

        brpc::ChannelOptions channel_options;
        channel_options.protocol = "baidu_std";
        channel_options.connect_timeout_ms = 500;
        channel_options.timeout_ms = 500;
        channel_options.max_retry = 0;
        const std::string endpoint = "127.0.0.1:" + std::to_string(_port);
        if (_channel.Init(endpoint.c_str(), &channel_options) != 0) {
            Stop();
            throw std::runtime_error("failed to initialize message storage channel");
        }
        _stub = std::make_unique<bite_im::MsgStorageService_Stub>(&_channel);
    } // MessageStorageRpcFixture：用四个可观测替身启动真实 brpc 消息存储服务

    ~MessageStorageRpcFixture() {
        Stop();
    } // ~MessageStorageRpcFixture：停止并等待消息存储测试服务退出

    MessageStorageRpcFixture(const MessageStorageRpcFixture&) = delete;
    MessageStorageRpcFixture& operator=(const MessageStorageRpcFixture&) = delete;

    bite_im::GetRecentMsgRsp CallRecent(const bite_im::GetRecentMsgReq& request) {
        bite_im::GetRecentMsgRsp response;
        brpc::Controller controller;
        _stub->GetRecentMsg(&controller, &request, &response, nullptr);
        EXPECT_FALSE(controller.Failed()) << controller.ErrorText();
        return response;
    } // CallRecent：通过真实 Stub 调用最近消息 RPC

    bite_im::GetHistoryMsgRsp CallHistory(const bite_im::GetHistoryMsgReq& request) {
        bite_im::GetHistoryMsgRsp response;
        brpc::Controller controller;
        _stub->GetHistoryMsg(&controller, &request, &response, nullptr);
        EXPECT_FALSE(controller.Failed()) << controller.ErrorText();
        return response;
    } // CallHistory：通过真实 Stub 调用历史消息 RPC

    bite_im::MsgSearchRsp CallSearch(const bite_im::MsgSearchReq& request) {
        bite_im::MsgSearchRsp response;
        brpc::Controller controller;
        _stub->MsgSearch(&controller, &request, &response, nullptr);
        EXPECT_FALSE(controller.Failed()) << controller.ErrorText();
        return response;
    } // CallSearch：通过真实 Stub 调用消息关键字搜索 RPC

    void Stop() {
        if (_running) {
            _server.Stop(0);
            _server.Join();
            _running = false;
        }
    } // Stop：停止消息存储 brpc Server 并等待在途请求结束

    std::shared_ptr<FakeMessageRepository> _repository;
    std::shared_ptr<FakeMessageTextIndex> _index;
    std::shared_ptr<FakeMessageFileStorage> _files;
    std::shared_ptr<FakeMessageUserReader> _users;
    im::message::MessageStorageServiceImpl _service;
    brpc::Server _server;
    brpc::Channel _channel;
    std::unique_ptr<bite_im::MsgStorageService_Stub> _stub;
    int _port{-1};
    bool _running{false};
};

bite_im::GetRecentMsgReq MakeRecentRequest() {
    bite_im::GetRecentMsgReq request;
    request.set_request_id("request-recent");
    request.set_chat_session_id("chat-1");
    request.set_msg_count(50);
    return request;
} // MakeRecentRequest：构造课程最近消息合法请求

TEST(MessageStorageRpcTest, GetRecentReturnsOrderAndKeepsTwoBIdentityBoundary) {
    MessageStorageRpcFixture fixture;
    fixture._repository->_recent = {
        MakeRecord(bite_im::STRING, "message-a", "user-1", 100),
        MakeRecord(bite_im::STRING, "message-b", "user-2", 200)};
    fixture._users->_users.emplace("user-1", MakeUser("user-1"));
    fixture._users->_users.emplace("user-2", MakeUser("user-2"));

    auto request = MakeRecentRequest();
    request.set_cur_time(1);
    request.set_user_id("forged-non-member");
    request.set_session_id("untrusted-session");
    const auto response = fixture.CallRecent(request);

    ASSERT_TRUE(response.success()) << response.errmsg();
    ASSERT_EQ(response.msg_list_size(), 2);
    EXPECT_EQ(response.msg_list(0).message_id(), "message-a");
    EXPECT_EQ(response.msg_list(1).message_id(), "message-b");
    EXPECT_EQ(fixture._repository->_last_count, 50U);
    EXPECT_EQ(fixture._repository->_last_session_id, "chat-1");
    EXPECT_EQ(fixture._users->_last_user_ids,
              (std::vector<std::string>{"user-1", "user-2"}));
    EXPECT_EQ(fixture._files->_download_calls, 0);
} // GetRecentReturnsOrderAndKeepsTwoBIdentityBoundary：验证稳定顺序、忽略 cur_time 且伪造身份不触发成员授权

TEST(MessageStorageRpcTest, GetHistoryReturnsAllFourMessageKinds) {
    MessageStorageRpcFixture fixture;
    fixture._repository->_history = {
        MakeRecord(bite_im::STRING, "message-text", "user-1", 100),
        MakeRecord(bite_im::IMAGE, "message-image", "user-1", 101),
        MakeRecord(bite_im::FILE, "message-file", "user-2", 102),
        MakeRecord(bite_im::SPEECH, "message-speech", "user-2", 103)};
    fixture._users->_users.emplace("user-1", MakeUser("user-1"));
    fixture._users->_users.emplace("user-2", MakeUser("user-2"));
    fixture._files->_contents = {
        {"file-message-image", "img1"},
        {"file-message-file", "file"},
        {"file-message-speech", "wave"}};

    bite_im::GetHistoryMsgReq request;
    request.set_request_id("request-history");
    request.set_chat_session_id("chat-1");
    request.set_start_time(100);
    request.set_over_time(103);
    const auto response = fixture.CallHistory(request);

    ASSERT_TRUE(response.success()) << response.errmsg();
    ASSERT_EQ(response.msg_list_size(), 4);
    EXPECT_EQ(response.msg_list(0).message().string_message().content(),
              "文字-message-text");
    EXPECT_EQ(response.msg_list(1).message().image_message().image_content(),
              "img1");
    EXPECT_EQ(response.msg_list(2).message().file_message().file_name(),
              "a.bin");
    EXPECT_EQ(response.msg_list(2).message().file_message().file_contents(),
              "file");
    EXPECT_EQ(response.msg_list(3).message().speech_message().file_contents(),
              "wave");
    EXPECT_EQ(fixture._files->_last_file_ids,
              (std::vector<std::string>{
                  "file-message-image", "file-message-file", "file-message-speech"}));
} // GetHistoryReturnsAllFourMessageKinds：验证历史查询严格补全文字、图片、文件和语音消息

TEST(MessageStorageRpcTest, SearchReturnsTextAndKeepsTwoBIdentityBoundary) {
    MessageStorageRpcFixture fixture;
    fixture._index->_search_messages = {
        MakeRecord(bite_im::STRING, "message-search", "user-1", 100)};
    fixture._users->_users.emplace("user-1", MakeUser("user-1"));
    bite_im::MsgSearchReq request;
    request.set_request_id("request-search");
    request.set_chat_session_id("chat-1");
    request.set_search_key("文字");

    const auto response = fixture.CallSearch(request);

    ASSERT_TRUE(response.success()) << response.errmsg();
    ASSERT_EQ(response.msg_list_size(), 1);
    EXPECT_EQ(response.msg_list(0).message_id(), "message-search");
    EXPECT_EQ(response.msg_list(0).message().message_type(), bite_im::STRING);
    EXPECT_EQ(fixture._index->_last_key, "文字");
    EXPECT_EQ(fixture._files->_download_calls, 0);
} // SearchReturnsTextAndKeepsTwoBIdentityBoundary：验证无身份字段仍按 2B 搜索并只返回文字消息

TEST(MessageStorageRpcTest, DistinguishesEmptyInvalidAndStorageFailures) {
    MessageStorageRpcFixture fixture;
    auto request = MakeRecentRequest();
    request.set_msg_count(0);
    auto recent_response = fixture.CallRecent(request);
    EXPECT_FALSE(recent_response.success());
    EXPECT_EQ(fixture._repository->_recent_calls, 0);

    request = MakeRecentRequest();
    recent_response = fixture.CallRecent(request);
    EXPECT_TRUE(recent_response.success()) << recent_response.errmsg();
    EXPECT_EQ(recent_response.msg_list_size(), 0);
    EXPECT_EQ(fixture._users->_calls, 0);

    fixture._repository->_load_result = im::message::LoadMessageResult::storage_error;
    recent_response = fixture.CallRecent(request);
    EXPECT_FALSE(recent_response.success());
    EXPECT_EQ(recent_response.msg_list_size(), 0);

    bite_im::GetHistoryMsgReq history;
    history.set_request_id("bad-history");
    history.set_chat_session_id("chat-1");
    history.set_start_time(2);
    history.set_over_time(1);
    EXPECT_FALSE(fixture.CallHistory(history).success());

    fixture._index->_search_result = im::message::SearchMessageResult::storage_error;
    bite_im::MsgSearchReq search;
    search.set_request_id("search-error");
    search.set_chat_session_id("chat-1");
    search.set_search_key("key");
    EXPECT_FALSE(fixture.CallSearch(search).success());
} // DistinguishesEmptyInvalidAndStorageFailures：区分合法空列表、非法参数、MySQL 故障和 ES 故障

TEST(MessageStorageRpcTest, RejectsIncompleteUserOrFileBatches) {
    MessageStorageRpcFixture fixture;
    fixture._repository->_recent = {
        MakeRecord(bite_im::IMAGE, "message-image", "user-1", 100)};
    auto request = MakeRecentRequest();

    auto response = fixture.CallRecent(request);
    EXPECT_FALSE(response.success());
    EXPECT_EQ(response.msg_list_size(), 0);

    fixture._users->_users.emplace("user-1", MakeUser("user-1"));
    response = fixture.CallRecent(request);
    EXPECT_FALSE(response.success());
    EXPECT_EQ(response.msg_list_size(), 0);

    fixture._files->_contents.emplace("file-message-image", "bad");
    response = fixture.CallRecent(request);
    EXPECT_FALSE(response.success());
    EXPECT_EQ(response.msg_list_size(), 0);

    fixture._files->_contents["file-message-image"] = "img1";
    response = fixture.CallRecent(request);
    EXPECT_TRUE(response.success()) << response.errmsg();
    ASSERT_EQ(response.msg_list_size(), 1);
} // RejectsIncompleteUserOrFileBatches：验证缺用户、缺文件和大小错配均整批失败且不泄漏部分列表

class TestBatchUserService final : public bite_im::UserService {
public:
    void GetMultiUserInfo(
        google::protobuf::RpcController* controller,
        const bite_im::GetMultiUserInfoReq* request,
        bite_im::GetMultiUserInfoRsp* response,
        google::protobuf::Closure* done) override {
        static_cast<void>(controller);
        brpc::ClosureGuard done_guard(done);
        response->set_request_id(request->request_id());
        response->set_success(true);
        for (const auto& user_id : request->users_id()) {
            (*response->mutable_users_info())[user_id] = MakeUser(user_id);
        }
    } // GetMultiUserInfo：为生产适配器测试返回与请求严格对应的批量用户资料
};

std::string MakeMessageTempDirectory() {
    std::string path_template = "/tmp/im_message_storage_XXXXXX";
    std::vector<char> buffer(path_template.begin(), path_template.end());
    buffer.push_back('\0');
    const char* path = ::mkdtemp(buffer.data());
    return path == nullptr ? std::string() : std::string(path);
} // MakeMessageTempDirectory：创建消息文件适配器测试专属临时目录

class MessageStorageAdapterIntegrationTest : public ::testing::Test {
protected:
    void SetUp() override {
        _storage_path = MakeMessageTempDirectory();
        ASSERT_FALSE(_storage_path.empty());
        const int file_port = FindAvailableMessagePort();
        ASSERT_GT(file_port, 0);

        _local_storage =
            std::make_shared<im::storage::LocalFileStorage>(_storage_path);
        _file_service =
            std::make_unique<im::file::FileServiceImpl>(_local_storage);
        ASSERT_EQ(
            _file_server.AddService(
                _file_service.get(), brpc::SERVER_DOESNT_OWN_SERVICE),
            0);
        ASSERT_EQ(
            _user_server.AddService(
                &_user_service, brpc::SERVER_DOESNT_OWN_SERVICE),
            0);
        brpc::ServerOptions options;
        options.has_builtin_services = false;
        options.num_threads = 2;
        ASSERT_EQ(_file_server.Start(file_port, &options), 0);
        _file_running = true;
        const int user_port = FindAvailableMessagePort();
        ASSERT_GT(user_port, 0);
        ASSERT_NE(file_port, user_port);
        ASSERT_EQ(_user_server.Start(user_port, &options), 0);
        _user_running = true;

        _manager = std::make_shared<im::rpc::ServiceManager>();
        _manager->declared(_file_service_name);
        _manager->declared(_user_service_name);
        _manager->onServiceOnline(
            _file_service_name + "/instance",
            "127.0.0.1:" + std::to_string(file_port));
        _manager->onServiceOnline(
            _user_service_name + "/instance",
            "127.0.0.1:" + std::to_string(user_port));
    } // SetUp：启动真实文件 RPC 与测试用户 RPC 并手工注入服务发现信道

    void TearDown() override {
        if (_user_running) {
            _user_server.Stop(0);
            _user_server.Join();
            _user_running = false;
        }
        if (_file_running) {
            _file_server.Stop(0);
            _file_server.Join();
            _file_running = false;
        }
        _file_service.reset();
        _local_storage.reset();
        if (!_storage_path.empty()) {
            std::filesystem::remove_all(_storage_path);
        }
    } // TearDown：停止两个 brpc 服务并精确删除临时附件目录

    const std::string _file_service_name{"/service/message_file_test"};
    const std::string _user_service_name{"/service/message_user_test"};
    std::string _storage_path;
    std::shared_ptr<im::storage::LocalFileStorage> _local_storage;
    std::unique_ptr<im::file::FileServiceImpl> _file_service;
    TestBatchUserService _user_service;
    brpc::Server _file_server;
    brpc::Server _user_server;
    std::shared_ptr<im::rpc::ServiceManager> _manager;
    bool _file_running{false};
    bool _user_running{false};
};

TEST_F(MessageStorageAdapterIntegrationTest, RoundTripsFilesAndUsersThroughBrpc) {
    im::message::BrpcMessageFileStorage files(_manager, _file_service_name);
    im::message::BrpcMessageUserReader users(_manager, _user_service_name);
    const std::string content("bin\0ary", 7U);
    std::string file_id;
    ASSERT_TRUE(files.Upload(
        "request-upload", "user-1", "a.bin", 7, content, &file_id));
    ASSERT_FALSE(file_id.empty());

    std::unordered_map<std::string, std::string> downloaded;
    ASSERT_TRUE(files.DownloadMany(
        "request-download", {file_id}, &downloaded));
    ASSERT_EQ(downloaded.size(), 1U);
    EXPECT_EQ(downloaded.at(file_id), content);

    std::unordered_map<std::string, bite_im::UserInfo> user_map;
    ASSERT_TRUE(users.ReadMany(
        "request-users", {"user-1", "user-2"}, &user_map));
    ASSERT_EQ(user_map.size(), 2U);
    EXPECT_EQ(user_map.at("user-1").user_id(), "user-1");
    EXPECT_EQ(user_map.at("user-2").nickname(), "用户-user-2");
} // RoundTripsFilesAndUsersThroughBrpc：验证生产文件和用户适配器通过真实 brpc 严格往返二进制与批量资料

} // namespace
