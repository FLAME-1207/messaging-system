#pragma once

#include "im/user/user_repository.h"
#include "user.pb.h"

#include <memory>

namespace im::user {

class UserServiceImpl final : public bite_im::UserService {
public:
    explicit UserServiceImpl(std::shared_ptr<UserRepository> repository);

    void UserRegister(
        google::protobuf::RpcController* controller,
        const bite_im::UserRegisterReq* request,
        bite_im::UserRegisterRsp* response,
        google::protobuf::Closure* done) override;

private:
    std::shared_ptr<UserRepository> _repository;
};

} // namespace im::user
