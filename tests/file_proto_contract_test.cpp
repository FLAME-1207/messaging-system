#include "file.pb.h"

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <string>

namespace {

TEST(FileProtoContractTest, PreservesPackageAndFourRpcMethodSignatures) {
    const auto* file_descriptor = bite_im::GetSingleFileReq::descriptor()->file();
    const auto* service_descriptor = bite_im::FileService::descriptor();

    ASSERT_NE(file_descriptor, nullptr);
    ASSERT_NE(service_descriptor, nullptr);
    EXPECT_EQ(file_descriptor->package(), "bite_im");
    EXPECT_EQ(service_descriptor->full_name(), "bite_im.FileService");

    struct ExpectedMethod {
        const char* name;
        const char* input_type;
        const char* output_type;
    };

    constexpr std::array<ExpectedMethod, 4> expected_methods{{
        {"GetSingleFile", "bite_im.GetSingleFileReq", "bite_im.GetSingleFileRsp"},
        {"GetMultiFile", "bite_im.GetMultiFileReq", "bite_im.GetMultiFileRsp"},
        {"PutSingleFile", "bite_im.PutSingleFileReq", "bite_im.PutSingleFileRsp"},
        {"PutMultiFile", "bite_im.PutMultiFileReq", "bite_im.PutMultiFileRsp"},
    }};

    ASSERT_EQ(service_descriptor->method_count(), static_cast<int>(expected_methods.size()));
    for (std::size_t index = 0; index < expected_methods.size(); ++index) {
        const auto* method = service_descriptor->method(static_cast<int>(index));
        ASSERT_NE(method, nullptr);
        EXPECT_EQ(method->name(), expected_methods[index].name);
        EXPECT_EQ(method->input_type()->full_name(), expected_methods[index].input_type);
        EXPECT_EQ(method->output_type()->full_name(), expected_methods[index].output_type);
    }
} // PreservesPackageAndFourRpcMethodSignatures：验证课程包名以及四项文件 RPC 的顺序和输入输出类型保持稳定

TEST(FileProtoContractTest, PreservesCriticalFieldNumbersAndImportedFileShapes) {
    struct ExpectedField {
        const google::protobuf::Descriptor* message;
        const char* field_name;
        int field_number;
    };

    const std::array<ExpectedField, 41> expected_fields{{
        {bite_im::GetSingleFileReq::descriptor(), "request_id", 1},
        {bite_im::GetSingleFileReq::descriptor(), "file_id", 2},
        {bite_im::GetSingleFileReq::descriptor(), "user_id", 3},
        {bite_im::GetSingleFileReq::descriptor(), "session_id", 4},
        {bite_im::GetSingleFileRsp::descriptor(), "request_id", 1},
        {bite_im::GetSingleFileRsp::descriptor(), "success", 2},
        {bite_im::GetSingleFileRsp::descriptor(), "errmsg", 3},
        {bite_im::GetSingleFileRsp::descriptor(), "file_data", 4},
        {bite_im::GetMultiFileReq::descriptor(), "request_id", 1},
        {bite_im::GetMultiFileReq::descriptor(), "user_id", 2},
        {bite_im::GetMultiFileReq::descriptor(), "session_id", 3},
        {bite_im::GetMultiFileReq::descriptor(), "file_id_list", 4},
        {bite_im::GetMultiFileRsp::descriptor(), "request_id", 1},
        {bite_im::GetMultiFileRsp::descriptor(), "success", 2},
        {bite_im::GetMultiFileRsp::descriptor(), "errmsg", 3},
        {bite_im::GetMultiFileRsp::descriptor(), "file_data", 4},
        {bite_im::PutSingleFileReq::descriptor(), "request_id", 1},
        {bite_im::PutSingleFileReq::descriptor(), "user_id", 2},
        {bite_im::PutSingleFileReq::descriptor(), "session_id", 3},
        {bite_im::PutSingleFileReq::descriptor(), "file_data", 4},
        {bite_im::PutSingleFileRsp::descriptor(), "request_id", 1},
        {bite_im::PutSingleFileRsp::descriptor(), "success", 2},
        {bite_im::PutSingleFileRsp::descriptor(), "errmsg", 3},
        {bite_im::PutSingleFileRsp::descriptor(), "file_info", 4},
        {bite_im::PutMultiFileReq::descriptor(), "request_id", 1},
        {bite_im::PutMultiFileReq::descriptor(), "user_id", 2},
        {bite_im::PutMultiFileReq::descriptor(), "session_id", 3},
        {bite_im::PutMultiFileReq::descriptor(), "file_data", 4},
        {bite_im::PutMultiFileRsp::descriptor(), "request_id", 1},
        {bite_im::PutMultiFileRsp::descriptor(), "success", 2},
        {bite_im::PutMultiFileRsp::descriptor(), "errmsg", 3},
        {bite_im::PutMultiFileRsp::descriptor(), "file_info", 4},
        {bite_im::FileDownloadData::descriptor(), "file_id", 1},
        {bite_im::FileDownloadData::descriptor(), "file_content", 2},
        {bite_im::FileUploadData::descriptor(), "file_name", 1},
        {bite_im::FileUploadData::descriptor(), "file_size", 2},
        {bite_im::FileUploadData::descriptor(), "file_content", 3},
        {bite_im::FileMessageInfo::descriptor(), "file_id", 1},
        {bite_im::FileMessageInfo::descriptor(), "file_size", 2},
        {bite_im::FileMessageInfo::descriptor(), "file_name", 3},
        {bite_im::FileMessageInfo::descriptor(), "file_contents", 4},
    }};

    for (const auto& expected : expected_fields) {
        ASSERT_NE(expected.message, nullptr);
        const auto* field = expected.message->FindFieldByName(expected.field_name);
        ASSERT_NE(field, nullptr) << expected.message->full_name() << '.' << expected.field_name;
        EXPECT_EQ(field->number(), expected.field_number);
    }

    const auto* single_download =
        bite_im::GetSingleFileRsp::descriptor()->FindFieldByName("file_data");
    const auto* multi_download =
        bite_im::GetMultiFileRsp::descriptor()->FindFieldByName("file_data");
    const auto* single_upload =
        bite_im::PutSingleFileReq::descriptor()->FindFieldByName("file_data");
    const auto* single_upload_result =
        bite_im::PutSingleFileRsp::descriptor()->FindFieldByName("file_info");
    const auto* multi_upload =
        bite_im::PutMultiFileReq::descriptor()->FindFieldByName("file_data");
    const auto* multi_upload_result =
        bite_im::PutMultiFileRsp::descriptor()->FindFieldByName("file_info");

    ASSERT_NE(single_download, nullptr);
    ASSERT_NE(multi_download, nullptr);
    ASSERT_NE(single_upload, nullptr);
    ASSERT_NE(single_upload_result, nullptr);
    ASSERT_NE(multi_upload, nullptr);
    ASSERT_NE(multi_upload_result, nullptr);
    ASSERT_NE(single_download->message_type(), nullptr);
    ASSERT_NE(multi_download->message_type(), nullptr);
    ASSERT_NE(single_upload->message_type(), nullptr);
    ASSERT_NE(single_upload_result->message_type(), nullptr);
    ASSERT_NE(multi_upload->message_type(), nullptr);
    ASSERT_NE(multi_upload_result->message_type(), nullptr);
    EXPECT_EQ(single_download->message_type()->full_name(), "bite_im.FileDownloadData");
    EXPECT_TRUE(multi_download->is_map());
    EXPECT_EQ(single_upload->message_type()->full_name(), "bite_im.FileUploadData");
    EXPECT_EQ(single_upload_result->message_type()->full_name(), "bite_im.FileMessageInfo");
    EXPECT_TRUE(multi_upload->is_repeated());
    EXPECT_FALSE(multi_upload->is_map());
    EXPECT_EQ(multi_upload->message_type()->full_name(), "bite_im.FileUploadData");
    EXPECT_TRUE(multi_upload_result->is_repeated());
    EXPECT_FALSE(multi_upload_result->is_map());
    EXPECT_EQ(multi_upload_result->message_type()->full_name(), "bite_im.FileMessageInfo");

    const auto* map_value = multi_download->message_type()->FindFieldByName("value");
    ASSERT_NE(map_value, nullptr);
    ASSERT_NE(map_value->message_type(), nullptr);
    EXPECT_EQ(map_value->message_type()->full_name(), "bite_im.FileDownloadData");

    const auto* upload_size = bite_im::FileUploadData::descriptor()->FindFieldByName("file_size");
    const auto* upload_content =
        bite_im::FileUploadData::descriptor()->FindFieldByName("file_content");
    const auto* download_content =
        bite_im::FileDownloadData::descriptor()->FindFieldByName("file_content");
    ASSERT_NE(upload_size, nullptr);
    ASSERT_NE(upload_content, nullptr);
    ASSERT_NE(download_content, nullptr);
    EXPECT_EQ(upload_size->type(), google::protobuf::FieldDescriptor::TYPE_INT64);
    EXPECT_EQ(upload_content->type(), google::protobuf::FieldDescriptor::TYPE_BYTES);
    EXPECT_EQ(download_content->type(), google::protobuf::FieldDescriptor::TYPE_BYTES);
} // PreservesCriticalFieldNumbersAndImportedFileShapes：验证八个文件消息的关键字段编号、容器形状和公共文件类型引用

TEST(FileProtoContractTest, DistinguishesOptionalIdentityAndSingleFileDataPresence) {
    bite_im::GetSingleFileReq request;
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

    bite_im::GetMultiFileReq multi_download_request;
    EXPECT_FALSE(multi_download_request.has_user_id());
    EXPECT_FALSE(multi_download_request.has_session_id());
    multi_download_request.set_user_id("");
    multi_download_request.set_session_id("");
    EXPECT_TRUE(multi_download_request.has_user_id());
    EXPECT_TRUE(multi_download_request.has_session_id());

    bite_im::PutSingleFileReq single_upload_request;
    EXPECT_FALSE(single_upload_request.has_user_id());
    EXPECT_FALSE(single_upload_request.has_session_id());
    single_upload_request.set_user_id("");
    single_upload_request.set_session_id("");
    EXPECT_TRUE(single_upload_request.has_user_id());
    EXPECT_TRUE(single_upload_request.has_session_id());

    bite_im::PutMultiFileReq multi_upload_request;
    EXPECT_FALSE(multi_upload_request.has_user_id());
    EXPECT_FALSE(multi_upload_request.has_session_id());
    multi_upload_request.set_user_id("");
    multi_upload_request.set_session_id("");
    EXPECT_TRUE(multi_upload_request.has_user_id());
    EXPECT_TRUE(multi_upload_request.has_session_id());

    bite_im::GetSingleFileRsp response;
    EXPECT_FALSE(response.has_file_data());
    EXPECT_TRUE(response.file_data().file_content().empty());

    response.mutable_file_data();
    EXPECT_TRUE(response.has_file_data());
    EXPECT_TRUE(response.file_data().file_content().empty());
} // DistinguishesOptionalIdentityAndSingleFileDataPresence：验证身份字段的未设置状态以及缺少文件对象和零字节文件对象可以区分

TEST(FileProtoContractTest, RoundTripsSingleUploadAndDownloadIncludingEmptyFile) {
    const char raw_bytes[]{
        static_cast<char>(0x41),
        static_cast<char>(0x00),
        static_cast<char>(0x42),
        static_cast<char>(0xFF)};
    const std::string binary_content(raw_bytes, sizeof(raw_bytes));

    bite_im::PutSingleFileReq upload_request;
    upload_request.set_request_id("put-single-1");
    upload_request.set_user_id("user-1001");
    auto* upload_data = upload_request.mutable_file_data();
    upload_data->set_file_name("binary.dat");
    upload_data->set_file_size(static_cast<long long>(binary_content.size()));
    upload_data->set_file_content(binary_content);

    std::string upload_payload;
    ASSERT_TRUE(upload_request.SerializeToString(&upload_payload));

    bite_im::PutSingleFileReq parsed_upload;
    ASSERT_TRUE(parsed_upload.ParseFromString(upload_payload));
    EXPECT_TRUE(parsed_upload.has_user_id());
    ASSERT_TRUE(parsed_upload.has_file_data());
    EXPECT_EQ(parsed_upload.file_data().file_name(), "binary.dat");
    EXPECT_EQ(parsed_upload.file_data().file_size(),
              static_cast<long long>(binary_content.size()));
    EXPECT_EQ(parsed_upload.file_data().file_content(), binary_content);

    bite_im::GetSingleFileRsp download_response;
    download_response.set_request_id("get-single-1");
    download_response.set_success(true);
    auto* download_data = download_response.mutable_file_data();
    download_data->set_file_id("file-binary");
    download_data->set_file_content(binary_content);

    std::string download_payload;
    ASSERT_TRUE(download_response.SerializeToString(&download_payload));

    bite_im::GetSingleFileRsp parsed_download;
    ASSERT_TRUE(parsed_download.ParseFromString(download_payload));
    ASSERT_TRUE(parsed_download.has_file_data());
    EXPECT_EQ(parsed_download.file_data().file_id(), "file-binary");
    EXPECT_EQ(parsed_download.file_data().file_content(), binary_content);

    bite_im::PutSingleFileReq empty_upload_request;
    empty_upload_request.set_request_id("put-empty-1");
    auto* empty_upload_data = empty_upload_request.mutable_file_data();
    empty_upload_data->set_file_name("empty.dat");
    empty_upload_data->set_file_size(0);

    std::string empty_upload_payload;
    ASSERT_TRUE(empty_upload_request.SerializeToString(&empty_upload_payload));

    bite_im::PutSingleFileReq parsed_empty_upload;
    ASSERT_TRUE(parsed_empty_upload.ParseFromString(empty_upload_payload));
    ASSERT_TRUE(parsed_empty_upload.has_file_data());
    EXPECT_EQ(parsed_empty_upload.file_data().file_name(), "empty.dat");
    EXPECT_EQ(parsed_empty_upload.file_data().file_size(), 0);
    EXPECT_TRUE(parsed_empty_upload.file_data().file_content().empty());

    bite_im::GetSingleFileRsp empty_file_response;
    empty_file_response.set_request_id("get-empty-1");
    empty_file_response.set_success(true);
    empty_file_response.mutable_file_data()->set_file_id("file-empty");

    std::string empty_payload;
    ASSERT_TRUE(empty_file_response.SerializeToString(&empty_payload));

    bite_im::GetSingleFileRsp parsed_empty_file;
    ASSERT_TRUE(parsed_empty_file.ParseFromString(empty_payload));
    ASSERT_TRUE(parsed_empty_file.has_file_data());
    EXPECT_EQ(parsed_empty_file.file_data().file_id(), "file-empty");
    EXPECT_TRUE(parsed_empty_file.file_data().file_content().empty());
} // RoundTripsSingleUploadAndDownloadIncludingEmptyFile：验证含零字节的单文件上传下载以及合法空文件都能完整序列化往返

TEST(FileProtoContractTest, PreservesBatchRequestDuplicatesAndMapLookupOverwrite) {
    bite_im::GetMultiFileReq request;
    request.set_request_id("get-multi-1");
    request.add_file_id_list("file-A");
    request.add_file_id_list("file-B");
    request.add_file_id_list("file-A");

    std::string request_payload;
    ASSERT_TRUE(request.SerializeToString(&request_payload));

    bite_im::GetMultiFileReq parsed_request;
    ASSERT_TRUE(parsed_request.ParseFromString(request_payload));
    ASSERT_EQ(parsed_request.file_id_list_size(), 3);
    EXPECT_EQ(parsed_request.file_id_list(0), "file-A");
    EXPECT_EQ(parsed_request.file_id_list(1), "file-B");
    EXPECT_EQ(parsed_request.file_id_list(2), "file-A");

    bite_im::GetMultiFileRsp response;
    response.set_request_id("get-multi-1");
    response.set_success(true);
    auto& first_a = (*response.mutable_file_data())["file-A"];
    first_a.set_file_id("file-A");
    first_a.set_file_content("first");
    auto& file_b = (*response.mutable_file_data())["file-B"];
    file_b.set_file_id("file-B");
    file_b.set_file_content("second");
    auto& overwritten_a = (*response.mutable_file_data())["file-A"];
    overwritten_a.set_file_content("overwritten");

    std::string response_payload;
    ASSERT_TRUE(response.SerializeToString(&response_payload));

    bite_im::GetMultiFileRsp parsed_response;
    ASSERT_TRUE(parsed_response.ParseFromString(response_payload));
    ASSERT_EQ(parsed_response.file_data_size(), 2);
    const auto file_a_it = parsed_response.file_data().find("file-A");
    const auto file_b_it = parsed_response.file_data().find("file-B");
    ASSERT_NE(file_a_it, parsed_response.file_data().end());
    ASSERT_NE(file_b_it, parsed_response.file_data().end());
    EXPECT_EQ(file_a_it->second.file_id(), "file-A");
    EXPECT_EQ(file_a_it->second.file_content(), "overwritten");
    EXPECT_EQ(file_b_it->second.file_content(), "second");
} // PreservesBatchRequestDuplicatesAndMapLookupOverwrite：验证 repeated 保留请求顺序和重复项而 map 仅保留每个文件 ID 的最终值

TEST(FileProtoContractTest, SerializesDeclaredSizeThatDiffersFromActualBytes) {
    const char raw_bytes[]{
        static_cast<char>(0x41),
        static_cast<char>(0x00),
        static_cast<char>(0x42)};
    const std::string actual_content(raw_bytes, sizeof(raw_bytes));

    bite_im::PutSingleFileReq request;
    request.set_request_id("size-mismatch-1");
    auto* file_data = request.mutable_file_data();
    file_data->set_file_name("mismatch.dat");
    file_data->set_file_size(1024);
    file_data->set_file_content(actual_content);

    std::string payload;
    ASSERT_TRUE(request.SerializeToString(&payload));

    bite_im::PutSingleFileReq parsed;
    ASSERT_TRUE(parsed.ParseFromString(payload));
    ASSERT_TRUE(parsed.has_file_data());
    EXPECT_EQ(parsed.file_data().file_size(), 1024);
    EXPECT_EQ(parsed.file_data().file_content().size(), actual_content.size());
    EXPECT_EQ(parsed.file_data().file_content(), actual_content);
} // SerializesDeclaredSizeThatDiffersFromActualBytes：验证 Protobuf 只编码声明大小和实际字节而不会执行文件业务一致性校验

TEST(FileProtoContractTest, RejectsTruncatedNestedDownloadMapPayload) {
    const char raw_bytes[]{
        static_cast<char>(0x00),
        static_cast<char>(0x01),
        static_cast<char>(0x02),
        static_cast<char>(0x03)};

    bite_im::GetMultiFileRsp response;
    response.set_request_id("truncated-map-1");
    response.set_success(true);
    auto& file_data = (*response.mutable_file_data())["file-binary"];
    file_data.set_file_id("file-binary");
    file_data.set_file_content(std::string(raw_bytes, sizeof(raw_bytes)));

    std::string payload;
    ASSERT_TRUE(response.SerializeToString(&payload));
    ASSERT_FALSE(payload.empty());
    payload.pop_back();

    bite_im::GetMultiFileRsp parsed;
    EXPECT_FALSE(parsed.ParseFromString(payload));
} // RejectsTruncatedNestedDownloadMapPayload：验证被截断的 map 条目及其嵌套下载数据会进入 Protobuf 解析失败路径

} // namespace
