#pragma once

#include "im/storage/local_file_storage.h"

#include "file.pb.h"

namespace im::file {

// FileServiceImpl：实现文件存储 RPC 服务，存储能力通过 LocalFileStorage 抽象注入
class FileServiceImpl final : public ::bite_im::FileService {
public:
    explicit FileServiceImpl(im::storage::LocalFileStorage::ptr storage);

    void GetSingleFile(google::protobuf::RpcController* controller,
                       const ::bite_im::GetSingleFileReq* request,
                       ::bite_im::GetSingleFileRsp* response,
                       google::protobuf::Closure* done) override;
    void GetMultiFile(google::protobuf::RpcController* controller,
                      const ::bite_im::GetMultiFileReq* request,
                      ::bite_im::GetMultiFileRsp* response,
                      google::protobuf::Closure* done) override;
    void PutSingleFile(google::protobuf::RpcController* controller,
                       const ::bite_im::PutSingleFileReq* request,
                       ::bite_im::PutSingleFileRsp* response,
                       google::protobuf::Closure* done) override;
    void PutMultiFile(google::protobuf::RpcController* controller,
                      const ::bite_im::PutMultiFileReq* request,
                      ::bite_im::PutMultiFileRsp* response,
                      google::protobuf::Closure* done) override;

private:
    im::storage::LocalFileStorage::ptr _storage;
};

} // namespace im::file
