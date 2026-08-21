#include "gateway.pb.h"

#include <gtest/gtest.h>

#include <google/protobuf/descriptor.h>

#include <string>

namespace {

TEST(GatewayProtoContractTest, PreservesAuthenticationFieldNumbersAndTypes) {
    const auto* file = bite_im::ClientAuthenticationReq::descriptor()->file();
    ASSERT_NE(file, nullptr);
    EXPECT_EQ(file->name(), "gateway.proto");
    EXPECT_EQ(file->package(), "bite_im");
    EXPECT_EQ(file->message_type_count(), 2);
    EXPECT_EQ(file->service_count(), 0);

    const auto* request_id =
        bite_im::ClientAuthenticationReq::descriptor()->FindFieldByName("request_id");
    const auto* session_id =
        bite_im::ClientAuthenticationReq::descriptor()->FindFieldByName("session_id");
    const auto* response_success =
        bite_im::ClientAuthenticationRsp::descriptor()->FindFieldByName("success");
    ASSERT_NE(request_id, nullptr);
    ASSERT_NE(session_id, nullptr);
    ASSERT_NE(response_success, nullptr);
    EXPECT_EQ(request_id->number(), 1);
    EXPECT_EQ(session_id->number(), 2);
    EXPECT_EQ(response_success->number(), 2);
    EXPECT_EQ(request_id->cpp_type(),
              google::protobuf::FieldDescriptor::CPPTYPE_STRING);
    EXPECT_EQ(response_success->cpp_type(),
              google::protobuf::FieldDescriptor::CPPTYPE_BOOL);
} // PreservesAuthenticationFieldNumbersAndTypes：锁定 WebSocket 鉴权请求响应的包名、字段号和类型

TEST(GatewayProtoContractTest, RoundTripsAuthenticationRequestAndResponse) {
    bite_im::ClientAuthenticationReq request;
    request.set_request_id("request-1");
    request.set_session_id("session-1");
    std::string payload;
    ASSERT_TRUE(request.SerializeToString(&payload));
    bite_im::ClientAuthenticationReq parsed_request;
    ASSERT_TRUE(parsed_request.ParseFromString(payload));
    EXPECT_EQ(parsed_request.request_id(), "request-1");
    EXPECT_EQ(parsed_request.session_id(), "session-1");

    bite_im::ClientAuthenticationRsp response;
    response.set_request_id("request-1");
    response.set_success(false);
    response.set_errmsg("登录会话不存在");
    ASSERT_TRUE(response.SerializeToString(&payload));
    bite_im::ClientAuthenticationRsp parsed_response;
    ASSERT_TRUE(parsed_response.ParseFromString(payload));
    EXPECT_EQ(parsed_response.request_id(), "request-1");
    EXPECT_FALSE(parsed_response.success());
    EXPECT_EQ(parsed_response.errmsg(), "登录会话不存在");
} // RoundTripsAuthenticationRequestAndResponse：验证鉴权请求和明确成功失败响应都可二进制往返

TEST(GatewayProtoContractTest, RejectsTruncatedAuthenticationPayload) {
    bite_im::ClientAuthenticationReq request;
    request.set_request_id("request-1");
    request.set_session_id(std::string(128, 's'));
    std::string payload;
    ASSERT_TRUE(request.SerializeToString(&payload));
    ASSERT_FALSE(payload.empty());
    payload.pop_back();

    bite_im::ClientAuthenticationReq parsed;
    EXPECT_FALSE(parsed.ParseFromString(payload));
} // RejectsTruncatedAuthenticationPayload：验证截断的 WebSocket 鉴权正文不会被误认为有效请求

} // namespace
