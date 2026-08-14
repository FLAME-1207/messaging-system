#pragma once

#include "im/message/message_file_storage.h"
#include "im/message/message_repository.h"
#include "im/message/message_text_index.h"
#include "im/message/message_user_reader.h"
#include "message.pb.h"

#include <memory>
#include <string>
#include <vector>

namespace im::message {

// MessageStorageServiceImpl：提供最近消息、历史消息和文字关键字搜索 RPC
class MessageStorageServiceImpl final : public bite_im::MsgStorageService {
public:
    MessageStorageServiceImpl(
        std::shared_ptr<MessageRepository> repository,
        std::shared_ptr<MessageTextIndex> text_index,
        std::shared_ptr<MessageFileStorage> file_storage,
        std::shared_ptr<MessageUserReader> user_reader);

    void GetHistoryMsg(
        google::protobuf::RpcController* controller,
        const bite_im::GetHistoryMsgReq* request,
        bite_im::GetHistoryMsgRsp* response,
        google::protobuf::Closure* done) override;

    void GetRecentMsg(
        google::protobuf::RpcController* controller,
        const bite_im::GetRecentMsgReq* request,
        bite_im::GetRecentMsgRsp* response,
        google::protobuf::Closure* done) override;

    void MsgSearch(
        google::protobuf::RpcController* controller,
        const bite_im::MsgSearchReq* request,
        bite_im::MsgSearchRsp* response,
        google::protobuf::Closure* done) override;

private:
    bool BuildMessageInfos(
        const std::string& request_id,
        const std::vector<MessageRecord>& records,
        google::protobuf::RepeatedPtrField<bite_im::MessageInfo>* messages);

    std::shared_ptr<MessageRepository> _repository;
    std::shared_ptr<MessageTextIndex> _text_index;
    std::shared_ptr<MessageFileStorage> _file_storage;
    std::shared_ptr<MessageUserReader> _user_reader;
};

} // namespace im::message
