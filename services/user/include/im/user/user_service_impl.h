#pragma once

#include "im/user/password_hasher.h"
#include "im/user/user_avatar_storage.h"
#include "im/user/user_index_writer.h"
#include "im/user/user_login_state.h"
#include "im/user/user_repository.h"
#include "user.pb.h"

#include <memory>

namespace im::user {

class UserServiceImpl final : public bite_im::UserService {
public:
    explicit UserServiceImpl(
        std::shared_ptr<UserRepository> repository,
        std::shared_ptr<UserIndexWriter> user_index_writer,
        std::shared_ptr<UserLoginState> user_login_state,
        std::shared_ptr<PasswordHasher> password_hasher = nullptr,
        std::shared_ptr<UserAvatarStorage> user_avatar_storage = nullptr);

    void UserRegister(
        google::protobuf::RpcController* controller,
        const bite_im::UserRegisterReq* request,
        bite_im::UserRegisterRsp* response,
        google::protobuf::Closure* done) override;

    void UserLogin(
        google::protobuf::RpcController* controller,
        const bite_im::UserLoginReq* request,
        bite_im::UserLoginRsp* response,
        google::protobuf::Closure* done) override;

    void GetUserInfo(
        google::protobuf::RpcController* controller,
        const bite_im::GetUserInfoReq* request,
        bite_im::GetUserInfoRsp* response,
        google::protobuf::Closure* done) override;

    void GetMultiUserInfo(
        google::protobuf::RpcController* controller,
        const bite_im::GetMultiUserInfoReq* request,
        bite_im::GetMultiUserInfoRsp* response,
        google::protobuf::Closure* done) override;

    void SetUserAvatar(
        google::protobuf::RpcController* controller,
        const bite_im::SetUserAvatarReq* request,
        bite_im::SetUserAvatarRsp* response,
        google::protobuf::Closure* done) override;

    void SetUserNickname(
        google::protobuf::RpcController* controller,
        const bite_im::SetUserNicknameReq* request,
        bite_im::SetUserNicknameRsp* response,
        google::protobuf::Closure* done) override;

    void SetUserDescription(
        google::protobuf::RpcController* controller,
        const bite_im::SetUserDescriptionReq* request,
        bite_im::SetUserDescriptionRsp* response,
        google::protobuf::Closure* done) override;

private:
    std::shared_ptr<UserRepository> _repository;
    std::shared_ptr<UserIndexWriter> _user_index_writer;
    std::shared_ptr<UserLoginState> _user_login_state;
    std::shared_ptr<PasswordHasher> _password_hasher;
    std::shared_ptr<UserAvatarStorage> _user_avatar_storage;
};

} // namespace im::user
