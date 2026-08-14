#pragma once

#include "im/message/message_file_storage.h"
#include "im/message/message_repository.h"
#include "im/message/message_text_index.h"

#include <memory>
#include <string>

namespace im::message {

// MessagePersistenceHandler：按课程顺序把 RabbitMQ 消息写入索引、文件服务与 MySQL
class MessagePersistenceHandler {
public:
    MessagePersistenceHandler(
        std::shared_ptr<MessageRepository> repository,
        std::shared_ptr<MessageTextIndex> text_index,
        std::shared_ptr<MessageFileStorage> file_storage);

    void Handle(const std::string& serialized_message);

private:
    std::shared_ptr<MessageRepository> _repository;
    std::shared_ptr<MessageTextIndex> _text_index;
    std::shared_ptr<MessageFileStorage> _file_storage;
};

} // namespace im::message
