#include "im/friend/brpc_friend_user_reader.h"
#include "im/friend/brpc_recent_message_reader.h"
#include "im/friend/friend_service_impl.h"
#include "im/rpc/channel.h"
#include "message.pb.h"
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

#include <algorithm>
#include <memory>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace {

using im::friend_service::ApplicationRecord;
using im::friend_service::RepositoryResult;
using im::friend_service::SessionRecord;
using im::friend_service::SessionType;

class FakeFriendRepository final : public im::friend_service::FriendRepository {
public:
    RepositoryResult Result(
        const std::string& operation,
        RepositoryResult fallback = RepositoryResult::success) const {
        const auto iterator = _results.find(operation);
        return iterator == _results.end() ? fallback : iterator->second;
    } // Result：读取指定仓储操作的测试结果或返回默认值

    RepositoryResult LoadFriendIds(
        const std::string& user_id,
        std::vector<std::string>* friend_ids) override {
        _calls.push_back("load_friends:" + user_id);
        const auto result = Result("load_friends");
        if (result == RepositoryResult::success && friend_ids != nullptr) {
            *friend_ids = _friend_ids;
        }
        return result;
    } // LoadFriendIds：返回预设好友 ID 并记录调用

    RepositoryResult RelationExists(
        const std::string& user_id,
        const std::string& peer_id,
        bool* exists) override {
        _calls.push_back("relation_exists:" + user_id + ":" + peer_id);
        const auto result = Result("relation_exists");
        if (result == RepositoryResult::success && exists != nullptr) {
            *exists = _relation_exists;
        }
        return result;
    } // RelationExists：返回预设好友关系存在性并记录调用

    RepositoryResult CreateApplication(
        const ApplicationRecord& application) override {
        _calls.push_back("create_application:" + application._event_id);
        _created_application = application;
        return Result("create_application");
    } // CreateApplication：记录待创建申请并返回预设结果

    RepositoryResult FindApplicationByPair(
        const std::string& applicant_id,
        const std::string& respondent_id,
        ApplicationRecord* application) override {
        _calls.push_back("find_pair:" + applicant_id + ":" + respondent_id);
        const auto result = Result(
            "find_pair",
            _pair_present ? RepositoryResult::success
                          : RepositoryResult::not_found);
        if (result == RepositoryResult::success && application != nullptr) {
            *application = _application;
        }
        return result;
    } // FindApplicationByPair：按测试开关返回同方向申请

    RepositoryResult LoadApplicationByEvent(
        const std::string& event_id,
        ApplicationRecord* application) override {
        _calls.push_back("load_event:" + event_id);
        const auto result = Result("load_event");
        if (result == RepositoryResult::success && application != nullptr) {
            *application = _application;
        }
        return result;
    } // LoadApplicationByEvent：返回预设事件申请并记录调用

    RepositoryResult LoadPendingApplications(
        const std::string& respondent_id,
        std::vector<ApplicationRecord>* applications) override {
        _calls.push_back("load_pending:" + respondent_id);
        const auto result = Result("load_pending");
        if (result == RepositoryResult::success && applications != nullptr) {
            *applications = _pending;
        }
        return result;
    } // LoadPendingApplications：返回预设待处理事件列表

    RepositoryResult RemoveApplication(const std::string& event_id) override {
        _calls.push_back("remove_application:" + event_id);
        return Result("remove_application");
    } // RemoveApplication：记录申请删除并返回预设结果

    RepositoryResult CreateRelationPair(
        const std::string& user_id,
        const std::string& peer_id) override {
        _calls.push_back("create_relations:" + user_id + ":" + peer_id);
        return Result("create_relations");
    } // CreateRelationPair：记录双向关系创建并返回预设结果

    RepositoryResult RemoveRelationPair(
        const std::string& user_id,
        const std::string& peer_id) override {
        _calls.push_back("remove_relations:" + user_id + ":" + peer_id);
        return Result("remove_relations");
    } // RemoveRelationPair：记录双向关系删除并返回预设结果

    RepositoryResult CreateSession(const SessionRecord& session) override {
        _calls.push_back("create_session:" + session._session_id);
        _created_session = session;
        return Result("create_session");
    } // CreateSession：记录会话创建并返回预设结果

    RepositoryResult AddMembers(
        const std::string& session_id,
        const std::vector<std::string>& member_ids) override {
        _calls.push_back("add_members:" + session_id);
        _created_member_ids = member_ids;
        return Result("add_members");
    } // AddMembers：记录课程原始成员列表并返回预设结果

    RepositoryResult RemoveSingleSession(
        const std::string& user_id,
        const std::string& peer_id) override {
        _calls.push_back("remove_session:" + user_id + ":" + peer_id);
        return Result("remove_session");
    } // RemoveSingleSession：记录单聊删除并返回预设结果

    RepositoryResult LoadSessions(
        const std::string& user_id,
        std::vector<SessionRecord>* sessions) override {
        _calls.push_back("load_sessions:" + user_id);
        const auto result = Result("load_sessions");
        if (result == RepositoryResult::success && sessions != nullptr) {
            *sessions = _sessions;
        }
        return result;
    } // LoadSessions：返回预设单群聊摘要并记录调用

    RepositoryResult LoadMembers(
        const std::string& session_id,
        std::vector<std::string>* member_ids) override {
        _calls.push_back("load_members:" + session_id);
        const auto result = Result("load_members");
        if (result == RepositoryResult::success && member_ids != nullptr) {
            *member_ids = _member_ids;
        }
        return result;
    } // LoadMembers：返回预设会话成员并记录调用

    std::unordered_map<std::string, RepositoryResult> _results;
    std::vector<std::string> _calls;
    std::vector<std::string> _friend_ids;
    bool _relation_exists{false};
    bool _pair_present{false};
    ApplicationRecord _application{"event-1", "apply-user", "current-user"};
    ApplicationRecord _created_application;
    std::vector<ApplicationRecord> _pending;
    SessionRecord _created_session;
    std::vector<std::string> _created_member_ids;
    std::vector<SessionRecord> _sessions;
    std::vector<std::string> _member_ids;
};

class FakeFriendUserReader final : public im::friend_service::FriendUserReader {
public:
    bool ReadMany(
        const std::string& request_id,
        const std::vector<std::string>& user_ids,
        std::unordered_map<std::string, bite_im::UserInfo>* users) override {
        _requests.push_back(user_ids);
        if (!_succeed || request_id.empty() || users == nullptr) {
            return false;
        }
        users->clear();
        for (const auto& user_id : user_ids) {
            if (user_id == _missing_id) {
                continue;
            }
            bite_im::UserInfo user;
            user.set_user_id(user_id);
            user.set_nickname("nick-" + user_id);
            user.set_avatar("avatar-" + user_id);
            users->emplace(user_id, std::move(user));
        }
        return _missing_id.empty();
    } // ReadMany：按请求 ID 集合生成完整资料或模拟严格缺项失败

    bool _succeed{true};
    std::string _missing_id;
    std::vector<std::vector<std::string>> _requests;
};

class FakeFriendUserSearch final : public im::friend_service::FriendUserSearch {
public:
    im::friend_service::UserSearchResult Search(
        const std::string& key,
        const std::vector<std::string>& excluded_user_ids,
        std::vector<std::string>* user_ids) override {
        _key = key;
        _excluded = excluded_user_ids;
        if (!_succeed || user_ids == nullptr) {
            return im::friend_service::UserSearchResult::storage_error;
        }
        *user_ids = _user_ids;
        return im::friend_service::UserSearchResult::loaded;
    } // Search：记录排除集合并返回预设搜索用户 ID

    bool _succeed{true};
    std::string _key;
    std::vector<std::string> _excluded;
    std::vector<std::string> _user_ids;
};

class FakeRecentMessageReader final
    : public im::friend_service::RecentMessageReader {
public:
    im::friend_service::RecentMessageResult ReadOne(
        const std::string& request_id,
        const std::string& session_id,
        bite_im::MessageInfo* message) override {
        _sessions.push_back(session_id);
        if (request_id.empty() || message == nullptr) {
            return im::friend_service::RecentMessageResult::unavailable;
        }
        const auto iterator = _results.find(session_id);
        const auto result = iterator == _results.end()
            ? im::friend_service::RecentMessageResult::empty
            : iterator->second;
        if (result == im::friend_service::RecentMessageResult::found) {
            message->set_message_id("message-" + session_id);
            message->set_chat_session_id(session_id);
        }
        return result;
    } // ReadOne：按会话返回找到、空结果或不可用状态

    std::unordered_map<std::string, im::friend_service::RecentMessageResult>
        _results;
    std::vector<std::string> _sessions;
};

int FindAvailableFriendPort() {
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
} // FindAvailableFriendPort：向操作系统申请好友 brpc 测试临时端口

class FriendRpcFixture {
public:
    FriendRpcFixture()
        : _repository(std::make_shared<FakeFriendRepository>()),
          _users(std::make_shared<FakeFriendUserReader>()),
          _search(std::make_shared<FakeFriendUserSearch>()),
          _recent(std::make_shared<FakeRecentMessageReader>()),
          _service(
              _repository,
              _users,
              _search,
              _recent,
              []() { return std::string("event-fixed"); },
              []() { return std::string("session-fixed"); }) {
        if (_server.AddService(
                &_service, brpc::SERVER_DOESNT_OWN_SERVICE) != 0) {
            throw std::runtime_error("failed to add friend service");
        }
        _port = FindAvailableFriendPort();
        brpc::ServerOptions options;
        options.has_builtin_services = false;
        options.num_threads = 2;
        if (_port <= 0 || _server.Start(_port, &options) != 0) {
            throw std::runtime_error("failed to start friend service");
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
            throw std::runtime_error("failed to initialize friend channel");
        }
        _stub = std::make_unique<bite_im::FriendService_Stub>(&_channel);
    } // FriendRpcFixture：用四个可观测替身与固定 ID 启动真实好友 brpc 服务

    ~FriendRpcFixture() {
        Stop();
    } // ~FriendRpcFixture：停止并等待好友 brpc 测试服务退出

    FriendRpcFixture(const FriendRpcFixture&) = delete;
    FriendRpcFixture& operator=(const FriendRpcFixture&) = delete;

    template <typename Request, typename Response, typename Method>
    Response Call(const Request& request, Method method) {
        Response response;
        brpc::Controller controller;
        (_stub.get()->*method)(&controller, &request, &response, nullptr);
        EXPECT_FALSE(controller.Failed()) << controller.ErrorText();
        return response;
    } // Call：通过真实 brpc Stub 调用指定好友 RPC 并返回业务响应

    void Stop() {
        if (_running) {
            _server.Stop(0);
            _server.Join();
            _running = false;
        }
    } // Stop：停止好友测试服务并等待在途请求结束

    std::shared_ptr<FakeFriendRepository> _repository;
    std::shared_ptr<FakeFriendUserReader> _users;
    std::shared_ptr<FakeFriendUserSearch> _search;
    std::shared_ptr<FakeRecentMessageReader> _recent;
    im::friend_service::FriendServiceImpl _service;
    brpc::Server _server;
    brpc::Channel _channel;
    std::unique_ptr<bite_im::FriendService_Stub> _stub;
    int _port{-1};
    bool _running{false};
};

template <typename Request>
void SetEnvelope(Request* request, const std::string& request_id = "request-1") {
    request->set_request_id(request_id);
    request->set_user_id("current-user");
} // SetEnvelope：给好友请求填入请求 ID 与网关注入用户 ID

TEST(FriendRpcTest, GetFriendListReturnsStableStrictProfiles) {
    FriendRpcFixture fixture;
    fixture._repository->_friend_ids = {"user-b", "user-a", "user-b"};
    bite_im::GetFriendListReq request;
    SetEnvelope(&request);
    const auto response = fixture.Call<
        bite_im::GetFriendListReq, bite_im::GetFriendListRsp>(
        request, &bite_im::FriendService_Stub::GetFriendList);
    ASSERT_TRUE(response.success()) << response.errmsg();
    ASSERT_EQ(response.friend_list_size(), 2);
    EXPECT_EQ(response.friend_list(0).user_id(), "user-a");
    EXPECT_EQ(response.friend_list(1).user_id(), "user-b");
} // GetFriendListReturnsStableStrictProfiles：验证好友去重排序与严格资料补全

TEST(FriendRpcTest, GetFriendListClassifiesStorageAndProfileFailures) {
    FriendRpcFixture fixture;
    bite_im::GetFriendListReq request;
    SetEnvelope(&request);
    fixture._repository->_results["load_friends"] =
        RepositoryResult::storage_error;
    EXPECT_FALSE((fixture.Call<
        bite_im::GetFriendListReq, bite_im::GetFriendListRsp>(
        request, &bite_im::FriendService_Stub::GetFriendList)).success());
    fixture._repository->_results.clear();
    fixture._repository->_friend_ids = {"missing"};
    fixture._users->_missing_id = "missing";
    EXPECT_FALSE((fixture.Call<
        bite_im::GetFriendListReq, bite_im::GetFriendListRsp>(
        request, &bite_im::FriendService_Stub::GetFriendList)).success());
} // GetFriendListClassifiesStorageAndProfileFailures：验证存储故障与资料缺项均不伪装为空列表

TEST(FriendRpcTest, FriendAddCreatesEventAndRejectsSameDirectionDuplicate) {
    FriendRpcFixture fixture;
    bite_im::FriendAddReq request;
    SetEnvelope(&request);
    request.set_respondent_id("target-user");
    auto response = fixture.Call<bite_im::FriendAddReq, bite_im::FriendAddRsp>(
        request, &bite_im::FriendService_Stub::FriendAdd);
    ASSERT_TRUE(response.success()) << response.errmsg();
    EXPECT_EQ(response.notify_event_id(), "event-fixed");
    EXPECT_EQ(fixture._repository->_created_application._respondent_id,
              "target-user");
    fixture._repository->_pair_present = true;
    response = fixture.Call<bite_im::FriendAddReq, bite_im::FriendAddRsp>(
        request, &bite_im::FriendService_Stub::FriendAdd);
    EXPECT_FALSE(response.success());
    EXPECT_TRUE(response.notify_event_id().empty());
} // FriendAddCreatesEventAndRejectsSameDirectionDuplicate：锁定事件闭环与 1B 重复申请失败语义

TEST(FriendRpcTest, FriendAddKeepsTwoBSelfAndMissingTargetBoundary) {
    FriendRpcFixture fixture;
    bite_im::FriendAddReq request;
    SetEnvelope(&request);
    request.set_respondent_id("current-user");
    const auto response = fixture.Call<
        bite_im::FriendAddReq, bite_im::FriendAddRsp>(
        request, &bite_im::FriendService_Stub::FriendAdd);
    EXPECT_TRUE(response.success()) << response.errmsg();
    EXPECT_TRUE(fixture._users->_requests.empty());
} // FriendAddKeepsTwoBSelfAndMissingTargetBoundary：锁定 2B 不校验自己加自己或目标存在性

TEST(FriendRpcTest, FriendProcessRejectRemovesOnlyExactEvent) {
    FriendRpcFixture fixture;
    bite_im::FriendAddProcessReq request;
    SetEnvelope(&request);
    request.set_notify_event_id("event-1");
    request.set_apply_user_id("apply-user");
    request.set_agree(false);
    const auto response = fixture.Call<
        bite_im::FriendAddProcessReq, bite_im::FriendAddProcessRsp>(
        request, &bite_im::FriendService_Stub::FriendAddProcess);
    ASSERT_TRUE(response.success()) << response.errmsg();
    EXPECT_FALSE(response.has_new_session_id());
    EXPECT_EQ(fixture._repository->_calls.back(), "remove_application:event-1");
} // FriendProcessRejectRemovesOnlyExactEvent：验证拒绝申请只删除精确事件且不创建会话

TEST(FriendRpcTest, FriendProcessAgreeKeepsOneBOperationOrder) {
    FriendRpcFixture fixture;
    bite_im::FriendAddProcessReq request;
    SetEnvelope(&request);
    request.set_notify_event_id("event-1");
    request.set_apply_user_id("apply-user");
    request.set_agree(true);
    const auto response = fixture.Call<
        bite_im::FriendAddProcessReq, bite_im::FriendAddProcessRsp>(
        request, &bite_im::FriendService_Stub::FriendAddProcess);
    ASSERT_TRUE(response.success()) << response.errmsg();
    EXPECT_EQ(response.new_session_id(), "session-fixed");
    EXPECT_EQ(
        fixture._repository->_calls,
        (std::vector<std::string>{
            "load_event:event-1",
            "remove_application:event-1",
            "create_relations:apply-user:current-user",
            "create_session:session-fixed",
            "add_members:session-fixed"}));
} // FriendProcessAgreeKeepsOneBOperationOrder：验证申请先删再分步写关系、会话和成员

TEST(FriendRpcTest, FriendProcessFailureKeepsOneBPartialState) {
    FriendRpcFixture fixture;
    fixture._repository->_results["create_session"] =
        RepositoryResult::storage_error;
    bite_im::FriendAddProcessReq request;
    SetEnvelope(&request);
    request.set_notify_event_id("event-1");
    request.set_apply_user_id("apply-user");
    request.set_agree(true);
    const auto response = fixture.Call<
        bite_im::FriendAddProcessReq, bite_im::FriendAddProcessRsp>(
        request, &bite_im::FriendService_Stub::FriendAddProcess);
    EXPECT_FALSE(response.success());
    EXPECT_NE(
        std::find(
            fixture._repository->_calls.begin(),
            fixture._repository->_calls.end(),
            "remove_application:event-1"),
        fixture._repository->_calls.end());
    EXPECT_NE(
        std::find_if(
            fixture._repository->_calls.begin(),
            fixture._repository->_calls.end(),
            [](const std::string& call) {
                return call.find("create_relations:") == 0;
            }),
        fixture._repository->_calls.end());
} // FriendProcessFailureKeepsOneBPartialState：锁定会话失败时不补偿已删除申请和已建关系

TEST(FriendRpcTest, FriendRemoveKeepsOneBNonIdempotentPartialBoundary) {
    FriendRpcFixture fixture;
    bite_im::FriendRemoveReq request;
    SetEnvelope(&request);
    request.set_peer_id("peer-user");
    fixture._repository->_results["remove_session"] =
        RepositoryResult::storage_error;
    auto response = fixture.Call<
        bite_im::FriendRemoveReq, bite_im::FriendRemoveRsp>(
        request, &bite_im::FriendService_Stub::FriendRemove);
    EXPECT_FALSE(response.success());
    EXPECT_EQ(fixture._repository->_calls.size(), 2U);
    fixture._repository->_calls.clear();
    fixture._repository->_results["remove_relations"] =
        RepositoryResult::not_found;
    response = fixture.Call<bite_im::FriendRemoveReq, bite_im::FriendRemoveRsp>(
        request, &bite_im::FriendService_Stub::FriendRemove);
    EXPECT_FALSE(response.success());
    EXPECT_EQ(fixture._repository->_calls.size(), 1U);
} // FriendRemoveKeepsOneBNonIdempotentPartialBoundary：锁定删会话失败不恢复关系且重复删除失败

TEST(FriendRpcTest, FriendSearchExcludesSelfAndFriendsWithStableOutput) {
    FriendRpcFixture fixture;
    fixture._repository->_friend_ids = {"friend-b", "friend-a"};
    fixture._search->_user_ids = {"user-z", "user-c", "user-c"};
    bite_im::FriendSearchReq request;
    SetEnvelope(&request);
    request.set_search_key("key");
    const auto response = fixture.Call<
        bite_im::FriendSearchReq, bite_im::FriendSearchRsp>(
        request, &bite_im::FriendService_Stub::FriendSearch);
    ASSERT_TRUE(response.success()) << response.errmsg();
    EXPECT_EQ(
        fixture._search->_excluded,
        (std::vector<std::string>{"current-user", "friend-a", "friend-b"}));
    ASSERT_EQ(response.user_info_size(), 2);
    EXPECT_EQ(response.user_info(0).user_id(), "user-c");
    EXPECT_EQ(response.user_info(1).user_id(), "user-z");
} // FriendSearchExcludesSelfAndFriendsWithStableOutput：验证搜索排除集合、去重和稳定顺序

TEST(FriendRpcTest, FriendSearchDistinguishesIndexAndRelationFailures) {
    FriendRpcFixture fixture;
    bite_im::FriendSearchReq request;
    SetEnvelope(&request);
    request.set_search_key("key");
    fixture._search->_succeed = false;
    EXPECT_FALSE((fixture.Call<
        bite_im::FriendSearchReq, bite_im::FriendSearchRsp>(
        request, &bite_im::FriendService_Stub::FriendSearch)).success());
    fixture._search->_succeed = true;
    fixture._repository->_results["load_friends"] =
        RepositoryResult::storage_error;
    EXPECT_FALSE((fixture.Call<
        bite_im::FriendSearchReq, bite_im::FriendSearchRsp>(
        request, &bite_im::FriendService_Stub::FriendSearch)).success());
} // FriendSearchDistinguishesIndexAndRelationFailures：验证 ES 与关系故障均不伪装为空搜索结果

TEST(FriendRpcTest, PendingEventsReturnEventIdsAndStrictApplicants) {
    FriendRpcFixture fixture;
    fixture._repository->_pending = {
        {"event-b", "user-b", "current-user"},
        {"event-a", "user-a", "current-user"}};
    bite_im::GetPendingFriendEventListReq request;
    SetEnvelope(&request);
    const auto response = fixture.Call<
        bite_im::GetPendingFriendEventListReq,
        bite_im::GetPendingFriendEventListRsp>(
        request, &bite_im::FriendService_Stub::GetPendingFriendEventList);
    ASSERT_TRUE(response.success()) << response.errmsg();
    ASSERT_EQ(response.event_size(), 2);
    EXPECT_EQ(response.event(0).event_id(), "event-a");
    EXPECT_EQ(response.event(0).sender().user_id(), "user-a");
    EXPECT_EQ(response.event(1).event_id(), "event-b");
} // PendingEventsReturnEventIdsAndStrictApplicants：验证待处理列表补齐事件 ID 与稳定申请人资料

TEST(FriendRpcTest, SessionListCombinesPeerProfilesAndDegradesRecentFailures) {
    FriendRpcFixture fixture;
    fixture._repository->_sessions = {
        {"group-1", "课程群", SessionType::group, ""},
        {"single-1", "", SessionType::single, "peer-user"}};
    fixture._recent->_results["single-1"] =
        im::friend_service::RecentMessageResult::found;
    fixture._recent->_results["group-1"] =
        im::friend_service::RecentMessageResult::unavailable;
    bite_im::GetChatSessionListReq request;
    SetEnvelope(&request);
    const auto response = fixture.Call<
        bite_im::GetChatSessionListReq, bite_im::GetChatSessionListRsp>(
        request, &bite_im::FriendService_Stub::GetChatSessionList);
    ASSERT_TRUE(response.success()) << response.errmsg();
    ASSERT_EQ(response.chat_session_info_list_size(), 2);
    EXPECT_EQ(response.chat_session_info_list(0).chat_session_id(), "group-1");
    EXPECT_FALSE(response.chat_session_info_list(0).has_prev_message());
    EXPECT_EQ(response.chat_session_info_list(1).single_chat_friend_id(),
              "peer-user");
    EXPECT_TRUE(response.chat_session_info_list(1).has_prev_message());
} // SessionListCombinesPeerProfilesAndDegradesRecentFailures：验证单群聊组合与最近消息尽力降级

TEST(FriendRpcTest, SessionListRejectsBrokenSessionOrProfileDependency) {
    FriendRpcFixture fixture;
    fixture._repository->_sessions = {
        {"single-1", "", SessionType::single, ""}};
    bite_im::GetChatSessionListReq request;
    SetEnvelope(&request);
    EXPECT_FALSE((fixture.Call<
        bite_im::GetChatSessionListReq, bite_im::GetChatSessionListRsp>(
        request, &bite_im::FriendService_Stub::GetChatSessionList)).success());
    fixture._repository->_sessions = {
        {"single-1", "", SessionType::single, "missing"}};
    fixture._users->_missing_id = "missing";
    EXPECT_FALSE((fixture.Call<
        bite_im::GetChatSessionListReq, bite_im::GetChatSessionListRsp>(
        request, &bite_im::FriendService_Stub::GetChatSessionList)).success());
} // SessionListRejectsBrokenSessionOrProfileDependency：验证会话脏数据与对端资料缺项导致整批失败

TEST(FriendRpcTest, GroupCreateKeepsTwoBMembersAndOneBPartialBoundary) {
    FriendRpcFixture fixture;
    bite_im::ChatSessionCreateReq request;
    SetEnvelope(&request);
    request.set_chat_session_name("测试群聊");
    request.add_member_id_list("other-user");
    request.add_member_id_list("other-user");
    auto response = fixture.Call<
        bite_im::ChatSessionCreateReq, bite_im::ChatSessionCreateRsp>(
        request, &bite_im::FriendService_Stub::ChatSessionCreate);
    ASSERT_TRUE(response.success()) << response.errmsg();
    EXPECT_EQ(
        fixture._repository->_created_member_ids,
        (std::vector<std::string>{"other-user", "other-user"}));
    EXPECT_EQ(
        std::find(
            fixture._repository->_created_member_ids.begin(),
            fixture._repository->_created_member_ids.end(),
            "current-user"),
        fixture._repository->_created_member_ids.end());
    fixture._repository->_results["add_members"] =
        RepositoryResult::storage_error;
    response = fixture.Call<
        bite_im::ChatSessionCreateReq, bite_im::ChatSessionCreateRsp>(
        request, &bite_im::FriendService_Stub::ChatSessionCreate);
    EXPECT_FALSE(response.success());
    EXPECT_TRUE(response.has_chat_session_info() == false);
} // GroupCreateKeepsTwoBMembersAndOneBPartialBoundary：锁定不补创建者、保留重复成员和会话部分成功

TEST(FriendRpcTest, MembersKeepTwoBNoAuthorizationAndStableProfiles) {
    FriendRpcFixture fixture;
    fixture._repository->_member_ids = {"user-b", "user-a", "user-b"};
    bite_im::GetChatSessionMemberReq request;
    SetEnvelope(&request);
    request.set_user_id("non-member-caller");
    request.set_chat_session_id("chat-secret");
    const auto response = fixture.Call<
        bite_im::GetChatSessionMemberReq,
        bite_im::GetChatSessionMemberRsp>(
        request, &bite_im::FriendService_Stub::GetChatSessionMember);
    ASSERT_TRUE(response.success()) << response.errmsg();
    ASSERT_EQ(response.member_info_list_size(), 2);
    EXPECT_EQ(response.member_info_list(0).user_id(), "user-a");
    EXPECT_EQ(response.member_info_list(1).user_id(), "user-b");
} // MembersKeepTwoBNoAuthorizationAndStableProfiles：锁定非成员调用仍可读取并稳定去重成员资料

TEST(FriendRpcTest, RejectsInvalidEnvelopesBeforeDependencies) {
    FriendRpcFixture fixture;
    bite_im::GetFriendListReq list_request;
    list_request.set_request_id("request-invalid");
    auto list_response = fixture.Call<
        bite_im::GetFriendListReq, bite_im::GetFriendListRsp>(
        list_request, &bite_im::FriendService_Stub::GetFriendList);
    EXPECT_FALSE(list_response.success());
    bite_im::FriendSearchReq search_request;
    SetEnvelope(&search_request);
    auto search_response = fixture.Call<
        bite_im::FriendSearchReq, bite_im::FriendSearchRsp>(
        search_request, &bite_im::FriendService_Stub::FriendSearch);
    EXPECT_FALSE(search_response.success());
    bite_im::GetChatSessionMemberReq member_request;
    SetEnvelope(&member_request);
    auto member_response = fixture.Call<
        bite_im::GetChatSessionMemberReq,
        bite_im::GetChatSessionMemberRsp>(
        member_request, &bite_im::FriendService_Stub::GetChatSessionMember);
    EXPECT_FALSE(member_response.success());
    EXPECT_TRUE(fixture._repository->_calls.empty());
} // RejectsInvalidEnvelopesBeforeDependencies：验证缺失可信身份、搜索词和会话 ID 不访问依赖

class TestFriendUserService final : public bite_im::UserService {
public:
    void GetMultiUserInfo(
        google::protobuf::RpcController*,
        const bite_im::GetMultiUserInfoReq* request,
        bite_im::GetMultiUserInfoRsp* response,
        google::protobuf::Closure* done) override {
        brpc::ClosureGuard done_guard(done);
        response->set_request_id(request->request_id());
        response->set_success(true);
        for (const auto& user_id : request->users_id()) {
            auto& user = (*response->mutable_users_info())[user_id];
            user.set_user_id(user_id);
            user.set_nickname("adapter-" + user_id);
        }
    } // GetMultiUserInfo：为生产适配器测试返回严格对应的批量用户资料
};

class TestRecentMessageService final : public bite_im::MsgStorageService {
public:
    void GetRecentMsg(
        google::protobuf::RpcController*,
        const bite_im::GetRecentMsgReq* request,
        bite_im::GetRecentMsgRsp* response,
        google::protobuf::Closure* done) override {
        brpc::ClosureGuard done_guard(done);
        response->set_request_id(request->request_id());
        response->set_success(true);
        if (request->chat_session_id() != "empty-chat") {
            auto* message = response->add_msg_list();
            message->set_message_id("adapter-message");
            message->set_chat_session_id(request->chat_session_id());
        }
    } // GetRecentMsg：为生产适配器测试返回一条消息或成功空列表
};

class FriendAdapterFixture {
public:
    FriendAdapterFixture() {
        EXPECT_EQ(_server.AddService(
            &_user_service, brpc::SERVER_DOESNT_OWN_SERVICE), 0);
        EXPECT_EQ(_server.AddService(
            &_message_service, brpc::SERVER_DOESNT_OWN_SERVICE), 0);
        _port = FindAvailableFriendPort();
        brpc::ServerOptions options;
        options.has_builtin_services = false;
        EXPECT_GT(_port, 0);
        EXPECT_EQ(_server.Start(_port, &options), 0);
        _running = true;
        _manager = std::make_shared<im::rpc::ServiceManager>();
        _manager->declared("/service/user_service");
        _manager->declared("/service/message_service");
        const std::string endpoint = "127.0.0.1:" + std::to_string(_port);
        _manager->onServiceOnline("/service/user_service/node", endpoint);
        _manager->onServiceOnline("/service/message_service/node", endpoint);
    } // FriendAdapterFixture：启动用户和消息测试服务并注入服务发现信道

    ~FriendAdapterFixture() {
        if (_running) {
            _server.Stop(0);
            _server.Join();
        }
    } // ~FriendAdapterFixture：停止并等待生产适配器测试服务退出

    TestFriendUserService _user_service;
    TestRecentMessageService _message_service;
    brpc::Server _server;
    std::shared_ptr<im::rpc::ServiceManager> _manager;
    int _port{-1};
    bool _running{false};
};

TEST(FriendProductionAdapterTest, StrictlyReadsBatchUsersThroughBrpc) {
    FriendAdapterFixture fixture;
    im::friend_service::BrpcFriendUserReader reader(
        fixture._manager, "/service/user_service");
    std::unordered_map<std::string, bite_im::UserInfo> users;
    ASSERT_TRUE(reader.ReadMany(
        "request-adapter", {"user-a", "user-b"}, &users));
    EXPECT_EQ(users.size(), 2U);
    EXPECT_EQ(users.at("user-a").nickname(), "adapter-user-a");
} // StrictlyReadsBatchUsersThroughBrpc：验证好友用户生产适配器真实 brpc 批查闭环

TEST(FriendProductionAdapterTest, DistinguishesRecentFoundEmptyAndUnavailable) {
    FriendAdapterFixture fixture;
    im::friend_service::BrpcRecentMessageReader reader(
        fixture._manager, "/service/message_service");
    bite_im::MessageInfo message;
    EXPECT_EQ(
        reader.ReadOne("request-adapter", "chat-1", &message),
        im::friend_service::RecentMessageResult::found);
    EXPECT_EQ(message.message_id(), "adapter-message");
    EXPECT_EQ(
        reader.ReadOne("request-adapter", "empty-chat", &message),
        im::friend_service::RecentMessageResult::empty);
    auto empty_manager = std::make_shared<im::rpc::ServiceManager>();
    empty_manager->declared("/service/message_service");
    im::friend_service::BrpcRecentMessageReader unavailable(
        empty_manager, "/service/message_service");
    EXPECT_EQ(
        unavailable.ReadOne("request-adapter", "chat-1", &message),
        im::friend_service::RecentMessageResult::unavailable);
} // DistinguishesRecentFoundEmptyAndUnavailable：验证最近消息生产适配器三态结果

} // namespace
