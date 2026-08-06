#include "speech.pb.h"

#include <gtest/gtest.h>

#include <google/protobuf/descriptor.pb.h>

#include <array>
#include <cstddef>
#include <string>

namespace {

TEST(SpeechProtoContractTest, PreservesPackageAndOnlyRpcMethodSignature) {
    const auto* file_descriptor = bite_im::SpeechRecognitionReq::descriptor()->file();
    const auto* service_descriptor = bite_im::SpeechService::descriptor();

    ASSERT_NE(file_descriptor, nullptr);
    ASSERT_NE(service_descriptor, nullptr);
    EXPECT_EQ(file_descriptor->package(), "bite_im");
    EXPECT_TRUE(file_descriptor->options().cc_generic_services());
    EXPECT_EQ(file_descriptor->dependency_count(), 0);
    EXPECT_EQ(service_descriptor->full_name(), "bite_im.SpeechService");
    ASSERT_EQ(service_descriptor->method_count(), 1);

    const auto* method_descriptor = service_descriptor->method(0);
    ASSERT_NE(method_descriptor, nullptr);
    EXPECT_EQ(method_descriptor->name(), "SpeechRecognition");
    EXPECT_EQ(method_descriptor->input_type()->full_name(), "bite_im.SpeechRecognitionReq");
    EXPECT_EQ(method_descriptor->output_type()->full_name(), "bite_im.SpeechRecognitionRsp");
} // PreservesPackageAndOnlyRpcMethodSignature：验证课程包名、语音服务全名以及唯一 RPC 的输入输出类型保持稳定

TEST(SpeechProtoContractTest, PreservesEightFieldNumbersTypesAndOptionalShapes) {
    const auto* request_descriptor = bite_im::SpeechRecognitionReq::descriptor();
    const auto* response_descriptor = bite_im::SpeechRecognitionRsp::descriptor();
    ASSERT_NE(request_descriptor, nullptr);
    ASSERT_NE(response_descriptor, nullptr);
    ASSERT_EQ(request_descriptor->field_count(), 4);
    ASSERT_EQ(response_descriptor->field_count(), 4);

    struct ExpectedField {
        const google::protobuf::Descriptor* message;
        const char* field_name;
        int field_number;
        google::protobuf::FieldDescriptor::Type field_type;
        bool proto3_optional;
    };

    const std::array<ExpectedField, 8> expected_fields{{
        {bite_im::SpeechRecognitionReq::descriptor(), "request_id", 1,
         google::protobuf::FieldDescriptor::TYPE_STRING, false},
        {bite_im::SpeechRecognitionReq::descriptor(), "speech_content", 2,
         google::protobuf::FieldDescriptor::TYPE_BYTES, false},
        {bite_im::SpeechRecognitionReq::descriptor(), "user_id", 3,
         google::protobuf::FieldDescriptor::TYPE_STRING, true},
        {bite_im::SpeechRecognitionReq::descriptor(), "session_id", 4,
         google::protobuf::FieldDescriptor::TYPE_STRING, true},
        {bite_im::SpeechRecognitionRsp::descriptor(), "request_id", 1,
         google::protobuf::FieldDescriptor::TYPE_STRING, false},
        {bite_im::SpeechRecognitionRsp::descriptor(), "success", 2,
         google::protobuf::FieldDescriptor::TYPE_BOOL, false},
        {bite_im::SpeechRecognitionRsp::descriptor(), "errmsg", 3,
         google::protobuf::FieldDescriptor::TYPE_STRING, true},
        {bite_im::SpeechRecognitionRsp::descriptor(), "recognition_result", 4,
         google::protobuf::FieldDescriptor::TYPE_STRING, true},
    }};

    for (const auto& expected : expected_fields) {
        ASSERT_NE(expected.message, nullptr);
        const auto* field = expected.message->FindFieldByName(expected.field_name);
        ASSERT_NE(field, nullptr) << expected.message->full_name() << '.' << expected.field_name;
        EXPECT_EQ(field->number(), expected.field_number);
        EXPECT_EQ(field->type(), expected.field_type);
        EXPECT_FALSE(field->is_repeated());

        google::protobuf::FieldDescriptorProto field_proto;
        field->CopyTo(&field_proto);
        EXPECT_EQ(field_proto.proto3_optional(), expected.proto3_optional);
    }
} // PreservesEightFieldNumbersTypesAndOptionalShapes：验证请求与响应八个字段的编号、类型和 proto3 optional 形状保持稳定

TEST(SpeechProtoContractTest, DistinguishesOptionalIdentityAndResponsePresence) {
    bite_im::SpeechRecognitionReq request;
    EXPECT_FALSE(request.has_user_id());
    EXPECT_FALSE(request.has_session_id());
    EXPECT_TRUE(request.user_id().empty());
    EXPECT_TRUE(request.session_id().empty());

    request.set_user_id("");
    request.set_session_id("");
    EXPECT_TRUE(request.has_user_id());
    EXPECT_TRUE(request.has_session_id());
    EXPECT_TRUE(request.user_id().empty());
    EXPECT_TRUE(request.session_id().empty());

    request.set_user_id("user-1001");
    request.set_session_id("session-1001");
    EXPECT_EQ(request.user_id(), "user-1001");
    EXPECT_EQ(request.session_id(), "session-1001");

    bite_im::SpeechRecognitionRsp response;
    EXPECT_FALSE(response.has_errmsg());
    EXPECT_FALSE(response.has_recognition_result());
    EXPECT_TRUE(response.errmsg().empty());
    EXPECT_TRUE(response.recognition_result().empty());

    response.set_errmsg("");
    response.set_recognition_result("");
    EXPECT_TRUE(response.has_errmsg());
    EXPECT_TRUE(response.has_recognition_result());
    EXPECT_TRUE(response.errmsg().empty());
    EXPECT_TRUE(response.recognition_result().empty());
} // DistinguishesOptionalIdentityAndResponsePresence：验证身份、错误信息和识别结果能区分未设置与显式空字符串

TEST(SpeechProtoContractTest, RoundTripsSpeechContentWithEmbeddedBinaryBytes) {
    const char speech_bytes[]{
        static_cast<char>(0x52),
        static_cast<char>(0x00),
        static_cast<char>(0x49),
        static_cast<char>(0xFF),
        static_cast<char>(0x46)};
    const std::string speech_content(speech_bytes, sizeof(speech_bytes));

    bite_im::SpeechRecognitionReq request;
    request.set_request_id("speech-binary-1");
    request.set_speech_content(speech_content);
    request.set_user_id("user-1001");

    std::string payload;
    ASSERT_TRUE(request.SerializeToString(&payload));

    bite_im::SpeechRecognitionReq parsed;
    ASSERT_TRUE(parsed.ParseFromString(payload));
    EXPECT_EQ(parsed.request_id(), "speech-binary-1");
    EXPECT_EQ(parsed.speech_content().size(), speech_content.size());
    EXPECT_EQ(parsed.speech_content(), speech_content);
    EXPECT_TRUE(parsed.has_user_id());
    EXPECT_EQ(parsed.user_id(), "user-1001");
} // RoundTripsSpeechContentWithEmbeddedBinaryBytes：验证包含零字节和高位字节的音频二进制能够按实际长度完整往返

TEST(SpeechProtoContractTest, RoundTripsSuccessfulAndFailedResponses) {
    bite_im::SpeechRecognitionRsp successful_response;
    successful_response.set_request_id("speech-success-1");
    successful_response.set_success(true);
    successful_response.set_recognition_result("你好，世界");

    std::string successful_payload;
    ASSERT_TRUE(successful_response.SerializeToString(&successful_payload));

    bite_im::SpeechRecognitionRsp parsed_successful_response;
    ASSERT_TRUE(parsed_successful_response.ParseFromString(successful_payload));
    EXPECT_EQ(parsed_successful_response.request_id(), "speech-success-1");
    EXPECT_TRUE(parsed_successful_response.success());
    EXPECT_FALSE(parsed_successful_response.has_errmsg());
    ASSERT_TRUE(parsed_successful_response.has_recognition_result());
    EXPECT_EQ(parsed_successful_response.recognition_result(), "你好，世界");

    bite_im::SpeechRecognitionRsp failed_response;
    failed_response.set_request_id("speech-failure-1");
    failed_response.set_success(false);
    failed_response.set_errmsg("unsupported audio format");

    std::string failed_payload;
    ASSERT_TRUE(failed_response.SerializeToString(&failed_payload));

    bite_im::SpeechRecognitionRsp parsed_failed_response;
    ASSERT_TRUE(parsed_failed_response.ParseFromString(failed_payload));
    EXPECT_EQ(parsed_failed_response.request_id(), "speech-failure-1");
    EXPECT_FALSE(parsed_failed_response.success());
    ASSERT_TRUE(parsed_failed_response.has_errmsg());
    EXPECT_EQ(parsed_failed_response.errmsg(), "unsupported audio format");
    EXPECT_FALSE(parsed_failed_response.has_recognition_result());
} // RoundTripsSuccessfulAndFailedResponses：验证业务成功与业务失败响应各自的结果和错误信息能够完整往返

TEST(SpeechProtoContractTest, EncodesEmptyAudioAndContradictoryBusinessFields) {
    bite_im::SpeechRecognitionReq empty_audio_request;
    empty_audio_request.set_request_id("speech-empty-1");
    empty_audio_request.set_speech_content("");

    std::string empty_audio_payload;
    ASSERT_TRUE(empty_audio_request.SerializeToString(&empty_audio_payload));

    bite_im::SpeechRecognitionReq parsed_empty_audio_request;
    ASSERT_TRUE(parsed_empty_audio_request.ParseFromString(empty_audio_payload));
    EXPECT_TRUE(parsed_empty_audio_request.speech_content().empty());

    bite_im::SpeechRecognitionRsp success_with_error;
    success_with_error.set_request_id("speech-contradiction-1");
    success_with_error.set_success(true);
    success_with_error.set_errmsg("error despite success");

    std::string success_with_error_payload;
    ASSERT_TRUE(success_with_error.SerializeToString(&success_with_error_payload));

    bite_im::SpeechRecognitionRsp parsed_success_with_error;
    ASSERT_TRUE(parsed_success_with_error.ParseFromString(success_with_error_payload));
    EXPECT_TRUE(parsed_success_with_error.success());
    EXPECT_TRUE(parsed_success_with_error.has_errmsg());
    EXPECT_FALSE(parsed_success_with_error.has_recognition_result());

    bite_im::SpeechRecognitionRsp failure_with_result;
    failure_with_result.set_request_id("speech-contradiction-2");
    failure_with_result.set_success(false);
    failure_with_result.set_recognition_result("result despite failure");

    std::string failure_with_result_payload;
    ASSERT_TRUE(failure_with_result.SerializeToString(&failure_with_result_payload));

    bite_im::SpeechRecognitionRsp parsed_failure_with_result;
    ASSERT_TRUE(parsed_failure_with_result.ParseFromString(failure_with_result_payload));
    EXPECT_FALSE(parsed_failure_with_result.success());
    EXPECT_FALSE(parsed_failure_with_result.has_errmsg());
    EXPECT_TRUE(parsed_failure_with_result.has_recognition_result());
} // EncodesEmptyAudioAndContradictoryBusinessFields：验证空音频和响应字段矛盾组合仍可编码，业务一致性必须由服务层校验

TEST(SpeechProtoContractTest, RejectsTruncatedNonEmptySpeechPayload) {
    const char speech_bytes[]{
        static_cast<char>(0x00),
        static_cast<char>(0x01),
        static_cast<char>(0x02),
        static_cast<char>(0x03)};

    bite_im::SpeechRecognitionReq request;
    request.set_request_id("speech-truncated-1");
    request.set_speech_content(std::string(speech_bytes, sizeof(speech_bytes)));

    std::string payload;
    ASSERT_TRUE(request.SerializeToString(&payload));
    ASSERT_FALSE(payload.empty());
    payload.pop_back();

    bite_im::SpeechRecognitionReq parsed;
    EXPECT_FALSE(parsed.ParseFromString(payload));
} // RejectsTruncatedNonEmptySpeechPayload：验证非空 length-delimited 音频载荷被截断后进入 Protobuf 解析失败路径

} // namespace
