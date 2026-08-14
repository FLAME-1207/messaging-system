#include "im/message/message_persistence_handler.h"

#include "base.pb.h"
#include "im/logging/logger.h"

#include <cstdint>
#include <exception>
#include <stdexcept>
#include <utility>

namespace im::message {
namespace {

bool HasValidContent(const bite_im::MessageContent& content) {
    switch (content.message_type()) {
        case bite_im::STRING:
            return content.has_string_message() &&
                !content.string_message().content().empty();
        case bite_im::IMAGE:
            return content.has_image_message() &&
                !content.image_message().has_file_id() &&
                content.image_message().has_image_content() &&
                !content.image_message().image_content().empty();
        case bite_im::FILE:
            return content.has_file_message() &&
                !content.file_message().has_file_id() &&
                content.file_message().has_file_name() &&
                !content.file_message().file_name().empty() &&
                content.file_message().has_file_size() &&
                content.file_message().file_size() >= 0 &&
                content.file_message().has_file_contents() &&
                content.file_message().file_size() ==
                    static_cast<std::int64_t>(
                        content.file_message().file_contents().size());
        case bite_im::SPEECH:
            return content.has_speech_message() &&
                !content.speech_message().has_file_id() &&
                content.speech_message().has_file_contents() &&
                !content.speech_message().file_contents().empty();
        default:
            return false;
    }
} // HasValidContent：校验课程四类消息的 oneof 分支、内联正文和文件元数据一致性

bool HasValidEnvelope(const bite_im::MessageInfo& message) {
    return !message.message_id().empty() &&
        !message.chat_session_id().empty() && message.timestamp() >= 0 &&
        message.has_sender() && !message.sender().user_id().empty() &&
        message.has_message() && HasValidContent(message.message());
} // HasValidEnvelope：校验持久化所需消息标识、会话、时间、发送者和正文

MessageRecord BuildBaseRecord(const bite_im::MessageInfo& message) {
    MessageRecord record;
    record._message_id = message.message_id();
    record._chat_session_id = message.chat_session_id();
    record._user_id = message.sender().user_id();
    record._message_type = message.message().message_type();
    record._create_time = message.timestamp();
    return record;
} // BuildBaseRecord：从完整消息提取所有类型共享的持久化元数据

} // namespace

MessagePersistenceHandler::MessagePersistenceHandler(
    std::shared_ptr<MessageRepository> repository,
    std::shared_ptr<MessageTextIndex> text_index,
    std::shared_ptr<MessageFileStorage> file_storage)
    : _repository(std::move(repository)),
      _text_index(std::move(text_index)),
      _file_storage(std::move(file_storage)) {
    if (_repository == nullptr || _text_index == nullptr ||
        _file_storage == nullptr) {
        throw std::invalid_argument("message persistence dependency must not be null");
    }
} // MessagePersistenceHandler：保存可替换仓储、文字索引和文件存储依赖

void MessagePersistenceHandler::Handle(const std::string& serialized_message) {
    try {
        bite_im::MessageInfo message;
        if (serialized_message.empty() ||
            !message.ParseFromString(serialized_message)) {
            IM_LOG_ERROR("RabbitMQ 消息反序列化失败，按 1B 返回后确认");
            return;
        }
        if (!HasValidEnvelope(message)) {
            IM_LOG_ERROR(
                "消息 {} 正文或元数据不合法，按 1B 返回后确认",
                message.message_id());
            return;
        }

        MessageRecord record = BuildBaseRecord(message);
        if (record._message_type == bite_im::STRING) {
            record._content = message.message().string_message().content();
            if (!_text_index->Append(record)) {
                IM_LOG_ERROR(
                    "文字消息 {} 写入 Elasticsearch 失败，按 1B 返回后确认",
                    record._message_id);
                return;
            }
        } else {
            std::string file_content;
            if (record._message_type == bite_im::IMAGE) {
                file_content = message.message().image_message().image_content();
                record._file_size = static_cast<std::int64_t>(file_content.size());
            } else if (record._message_type == bite_im::FILE) {
                const auto& file = message.message().file_message();
                file_content = file.file_contents();
                record._file_name = file.file_name();
                record._file_size = file.file_size();
            } else if (record._message_type == bite_im::SPEECH) {
                file_content = message.message().speech_message().file_contents();
                record._file_size = static_cast<std::int64_t>(file_content.size());
            }
            if (!_file_storage->Upload(
                    record._message_id,
                    record._user_id,
                    record._file_name,
                    record._file_size,
                    file_content,
                    &record._file_id)) {
                IM_LOG_ERROR(
                    "附件消息 {} 上传文件服务失败，按 1B 返回后确认",
                    record._message_id);
                return;
            }
        }

        const StoreMessageResult result = _repository->Store(record);
        if (result == StoreMessageResult::duplicate) {
            IM_LOG_WARN(
                "消息 {} 已存在，当前副作用幂等风险保留并按 1B 确认",
                record._message_id);
        } else if (result == StoreMessageResult::storage_error) {
            IM_LOG_ERROR(
                "消息 {} 写入 MySQL 失败，按 1B 返回后确认",
                record._message_id);
        }
    } catch (const std::exception& exception) {
        IM_LOG_ERROR(
            "消息持久化处理异常，按 1B 返回后确认: {}",
            exception.what());
    } catch (...) {
        IM_LOG_ERROR("消息持久化处理发生未知异常，按 1B 返回后确认");
    }
} // Handle：按课程顺序写入 ES 或文件服务再写 MySQL，并让所有失败正常返回给 1B 消费器

} // namespace im::message
