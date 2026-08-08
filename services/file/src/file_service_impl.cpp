#include "im/file/file_service_impl.h"

#include "im/logging/logger.h"

#include <brpc/closure_guard.h>

#include <utility>

namespace im::file {

FileServiceImpl::FileServiceImpl(im::storage::LocalFileStorage::ptr storage)
    : _storage(std::move(storage)) {
} // FileServiceImpl：保存注入的文件存储客户端

void FileServiceImpl::GetSingleFile(google::protobuf::RpcController* controller,
                                    const ::bite_im::GetSingleFileReq* request,
                                    ::bite_im::GetSingleFileRsp* response,
                                    google::protobuf::Closure* done) {
    static_cast<void>(controller);
    brpc::ClosureGuard done_guard(done);
    response->set_request_id(request->request_id());

    std::string content;
    std::string err;
    const bool ok = _storage->Get(request->file_id(), content, err);
    if (!ok) {
        response->set_success(false);
        response->set_errmsg("读取文件数据失败:" + err);
        IM_LOG_ERROR("{} 读取文件数据失败：{}", request->request_id(), err);
        return;
    }
    response->set_success(true);
    response->mutable_file_data()->set_file_id(request->file_id());
    response->mutable_file_data()->set_file_content(content);
} // GetSingleFile：按文件 ID 从存储读取文件数据，失败返回错误信息，成功返回文件内容

void FileServiceImpl::GetMultiFile(google::protobuf::RpcController* controller,
                                   const ::bite_im::GetMultiFileReq* request,
                                   ::bite_im::GetMultiFileRsp* response,
                                   google::protobuf::Closure* done) {
    static_cast<void>(controller);
    brpc::ClosureGuard done_guard(done);
    response->set_request_id(request->request_id());

    for (int i = 0; i < request->file_id_list_size(); ++i) {
        const std::string& fid = request->file_id_list(i);
        std::string content;
        std::string err;
        const bool ok = _storage->Get(fid, content, err);
        if (!ok) {
            response->set_success(false);
            response->set_errmsg("读取文件数据失败:" + err);
            IM_LOG_ERROR("{} 读取文件数据失败：{}", request->request_id(), err);
            return;
        }
        ::bite_im::FileDownloadData data;
        data.set_file_id(fid);
        data.set_file_content(content);
        (*response->mutable_file_data())[fid] = data;
    }
    response->set_success(true);
} // GetMultiFile：循环读取批量文件，任一失败则整体失败，成功按文件 ID 组织 map 响应

void FileServiceImpl::PutSingleFile(google::protobuf::RpcController* controller,
                                    const ::bite_im::PutSingleFileReq* request,
                                    ::bite_im::PutSingleFileRsp* response,
                                    google::protobuf::Closure* done) {
    static_cast<void>(controller);
    brpc::ClosureGuard done_guard(done);
    response->set_request_id(request->request_id());

    std::string err;
    const std::string fid = _storage->Put(request->file_data().file_content(), err);
    if (fid.empty()) {
        response->set_success(false);
        response->set_errmsg("写入文件数据失败:" + err);
        IM_LOG_ERROR("{} 写入文件数据失败：{}", request->request_id(), err);
        return;
    }
    response->set_success(true);
    response->mutable_file_info()->set_file_id(fid);
    response->mutable_file_info()->set_file_size(request->file_data().file_size());
    response->mutable_file_info()->set_file_name(request->file_data().file_name());
} // PutSingleFile：写入文件内容并生成文件 ID，成功返回文件元信息，失败返回错误信息

void FileServiceImpl::PutMultiFile(google::protobuf::RpcController* controller,
                                   const ::bite_im::PutMultiFileReq* request,
                                   ::bite_im::PutMultiFileRsp* response,
                                   google::protobuf::Closure* done) {
    static_cast<void>(controller);
    brpc::ClosureGuard done_guard(done);
    response->set_request_id(request->request_id());

    for (int i = 0; i < request->file_data_size(); ++i) {
        std::string err;
        const std::string fid = _storage->Put(request->file_data(i).file_content(), err);
        if (fid.empty()) {
            response->set_success(false);
            response->set_errmsg("写入文件数据失败:" + err);
            IM_LOG_ERROR("{} 写入文件数据失败：{}", request->request_id(), err);
            return;
        }
        ::bite_im::FileMessageInfo* info = response->add_file_info();
        info->set_file_id(fid);
        info->set_file_size(request->file_data(i).file_size());
        info->set_file_name(request->file_data(i).file_name());
    }
    response->set_success(true);
} // PutMultiFile：循环写入批量文件，任一失败则整体失败，成功按序追加文件元信息

} // namespace im::file
