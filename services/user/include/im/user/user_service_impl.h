#pragma once

#include "im/user/user_repository.h"
#include "user.pb.h"

#include <memory>

namespace im::user {

class UserServiceImpl final : public im::rpc::user::UserService {
public:
    explicit UserServiceImpl(std::shared_ptr<UserRepository> repository);

    void UserRegister(
        google::protobuf::RpcController* controller,
        const im::rpc::user::UserRegisterReq* request,
        im::rpc::user::UserRegisterRsp* response,
        google::protobuf::Closure* done) override;

private:
    std::shared_ptr<UserRepository> repository_;
};

} // namespace im::user
