#include "im/message/message_storage_service_impl.h"

#include <brpc/closure_guard.h>

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace im::message {
namespace {

constexpr std::int64_t kMaximumRecentMessageCount = 100;

template <typename Response>
void SetFailure(
    const std::string& request_id,
    const std::string& error_message,
    Response* response) {
    response->Clear();
    response->set_request_id(request_id);
    response->set_success(false);
    response->set_errmsg(error_message);
} // SetFailure：清空不完整消息列表并组织统一失败响应

std::vector<std::string> Deduplicate(
    const std::vector<std::string>& values) {
    std::vector<std::string> result;
    result.reserve(values.size());
    std::unordered_set<std::string> seen;
    for (const auto& value : values) {
        if (!value.empty() && seen.insert(value).second) {
            result.push_back(value);
        }
    }
    return result;
} // Deduplicate：保留首次出现顺序并移除空值与重复标识

bool IsValidStoredRecord(const MessageRecord& record) {
    if (record._message_id.empty() || record._chat_session_id.empty() ||
        record._user_id.empty() || record._create_time < 0) {
        return false;
    }
    switch (record._message_type) {
        case bite_im::STRING:
            return !record._content.empty() && record._file_id.empty();
        case bite_im::IMAGE:
        case bite_im::SPEECH:
            return !record._file_id.empty() && record._file_size > 0;
        case bite_im::FILE:
            return !record._file_id.empty() && !record._file_name.empty() &&
                record._file_size >= 0;
        default:
            return false;
    }
} // IsValidStoredRecord：校验数据库或索引返回的消息字段与类型约束

} // namespace

MessageStorageServiceImpl::MessageStorageServiceImpl(
    std::shared_ptr<MessageRepository> repository,
    std::shared_ptr<MessageTextIndex> text_index,
    std::shared_ptr<MessageFileStorage> file_storage,
    std::shared_ptr<MessageUserReader> user_reader)
    : _repository(std::move(repository)),
      _text_index(std::move(text_index)),
      _file_storage(std::move(file_storage)),
      _user_reader(std::move(user_reader)) {
    if (_repository == nullptr || _text_index == nullptr ||
        _file_storage == nullptr || _user_reader == nullptr) {
        throw std::invalid_argument("message storage dependency must not be null");
    }
} // MessageStorageServiceImpl：保存消息仓储、文字索引、文件服务和用户服务依赖

void MessageStorageServiceImpl::GetHistoryMsg(
    google::protobuf::RpcController* controller,
    const bite_im::GetHistoryMsgReq* request,
    bite_im::GetHistoryMsgRsp* response,
    google::protobuf::Closure* done) {
    brpc::ClosureGuard done_guard(done);
    static_cast<void>(controller);
    if (request == nullptr || response == nullptr) {
        return;
    }
    const std::string request_id = request->request_id();
    if (request_id.empty() || request->chat_session_id().empty() ||
        request->start_time() < 0 || request->over_time() < request->start_time()) {
        SetFailure(request_id, "历史消息查询参数不合法", response);
        return;
    }

    std::vector<MessageRecord> records;
    if (_repository->LoadHistory(
            request->chat_session_id(),
            request->start_time(),
            request->over_time(),
            &records) != LoadMessageResult::loaded) {
        SetFailure(request_id, "消息数据库暂不可用", response);
        return;
    }
    google::protobuf::RepeatedPtrField<bite_im::MessageInfo> messages;
    if (!BuildMessageInfos(request_id, records, &messages)) {
        SetFailure(request_id, "消息依赖数据补全失败", response);
        return;
    }
    response->Clear();
    response->set_request_id(request_id);
    response->set_success(true);
    response->mutable_msg_list()->Swap(&messages);
} // GetHistoryMsg：按闭区间查询稳定正序消息并严格补全发送者与附件

void MessageStorageServiceImpl::GetRecentMsg(
    google::protobuf::RpcController* controller,
    const bite_im::GetRecentMsgReq* request,
    bite_im::GetRecentMsgRsp* response,
    google::protobuf::Closure* done) {
    brpc::ClosureGuard done_guard(done);
    static_cast<void>(controller);
    if (request == nullptr || response == nullptr) {
        return;
    }
    const std::string request_id = request->request_id();
    if (request_id.empty() || request->chat_session_id().empty() ||
        request->msg_count() <= 0 ||
        request->msg_count() > kMaximumRecentMessageCount) {
        SetFailure(request_id, "最近消息查询参数不合法", response);
        return;
    }

    std::vector<MessageRecord> records;
    if (_repository->LoadRecent(
            request->chat_session_id(),
            static_cast<std::size_t>(request->msg_count()),
            &records) != LoadMessageResult::loaded) {
        SetFailure(request_id, "消息数据库暂不可用", response);
        return;
    }
    google::protobuf::RepeatedPtrField<bite_im::MessageInfo> messages;
    if (!BuildMessageInfos(request_id, records, &messages)) {
        SetFailure(request_id, "消息依赖数据补全失败", response);
        return;
    }
    response->Clear();
    response->set_request_id(request_id);
    response->set_success(true);
    response->mutable_msg_list()->Swap(&messages);
} // GetRecentMsg：忽略课程未实现的 cur_time 并返回限量稳定正序最近消息

void MessageStorageServiceImpl::MsgSearch(
    google::protobuf::RpcController* controller,
    const bite_im::MsgSearchReq* request,
    bite_im::MsgSearchRsp* response,
    google::protobuf::Closure* done) {
    brpc::ClosureGuard done_guard(done);
    static_cast<void>(controller);
    if (request == nullptr || response == nullptr) {
        return;
    }
    const std::string request_id = request->request_id();
    if (request_id.empty() || request->chat_session_id().empty() ||
        request->search_key().empty()) {
        SetFailure(request_id, "消息搜索参数不合法", response);
        return;
    }

    std::vector<MessageRecord> records;
    if (_text_index->Search(
            request->search_key(), request->chat_session_id(), &records) !=
        SearchMessageResult::loaded) {
        SetFailure(request_id, "消息搜索服务暂不可用", response);
        return;
    }
    google::protobuf::RepeatedPtrField<bite_im::MessageInfo> messages;
    if (!BuildMessageInfos(request_id, records, &messages)) {
        SetFailure(request_id, "消息发送者资料补全失败", response);
        return;
    }
    response->Clear();
    response->set_request_id(request_id);
    response->set_success(true);
    response->mutable_msg_list()->Swap(&messages);
} // MsgSearch：按会话和关键字搜索文字消息并严格补全发送者资料

bool MessageStorageServiceImpl::BuildMessageInfos(
    const std::string& request_id,
    const std::vector<MessageRecord>& records,
    google::protobuf::RepeatedPtrField<bite_im::MessageInfo>* messages) {
    if (messages == nullptr) {
        return false;
    }
    messages->Clear();
    if (records.empty()) {
        return true;
    }

    std::vector<std::string> user_ids;
    std::vector<std::string> file_ids;
    user_ids.reserve(records.size());
    file_ids.reserve(records.size());
    for (const auto& record : records) {
        if (!IsValidStoredRecord(record)) {
            return false;
        }
        user_ids.push_back(record._user_id);
        if (record._message_type != bite_im::STRING) {
            file_ids.push_back(record._file_id);
        }
    }
    user_ids = Deduplicate(user_ids);
    file_ids = Deduplicate(file_ids);

    std::unordered_map<std::string, bite_im::UserInfo> users;
    if (!_user_reader->ReadMany(request_id, user_ids, &users)) {
        return false;
    }
    std::unordered_map<std::string, std::string> file_contents;
    if (!file_ids.empty() &&
        !_file_storage->DownloadMany(request_id, file_ids, &file_contents)) {
        return false;
    }

    google::protobuf::RepeatedPtrField<bite_im::MessageInfo> built;
    for (const auto& record : records) {
        const auto user = users.find(record._user_id);
        if (user == users.end() || user->second.user_id() != record._user_id) {
            return false;
        }
        const std::string* file_content = nullptr;
        if (record._message_type != bite_im::STRING) {
            const auto file = file_contents.find(record._file_id);
            if (file == file_contents.end() ||
                static_cast<std::int64_t>(file->second.size()) !=
                    record._file_size) {
                return false;
            }
            file_content = &file->second;
        }

        bite_im::MessageInfo* message = built.Add();
        message->set_message_id(record._message_id);
        message->set_chat_session_id(record._chat_session_id);
        message->set_timestamp(record._create_time);
        message->mutable_sender()->CopyFrom(user->second);
        message->mutable_message()->set_message_type(record._message_type);
        if (record._message_type == bite_im::STRING) {
            message->mutable_message()->mutable_string_message()->set_content(
                record._content);
        } else if (record._message_type == bite_im::IMAGE) {
            auto* image = message->mutable_message()->mutable_image_message();
            image->set_file_id(record._file_id);
            image->set_image_content(*file_content);
        } else if (record._message_type == bite_im::FILE) {
            auto* file = message->mutable_message()->mutable_file_message();
            file->set_file_id(record._file_id);
            file->set_file_size(record._file_size);
            file->set_file_name(record._file_name);
            file->set_file_contents(*file_content);
        } else if (record._message_type == bite_im::SPEECH) {
            auto* speech = message->mutable_message()->mutable_speech_message();
            speech->set_file_id(record._file_id);
            speech->set_file_contents(*file_content);
        }
    }
    messages->Swap(&built);
    return true;
} // BuildMessageInfos：去重批查用户与附件并在全部严格命中后原子生成完整消息列表

} // namespace im::message
