#pragma once

#include <httplib.h>

#include <cstdint>
#include <memory>
#include <string>

namespace im::gateway {

class GatewayHttpProcessor;

class GatewayHttpServer {
public:
    GatewayHttpServer(
        std::shared_ptr<GatewayHttpProcessor> processor,
        std::string host,
        std::uint16_t port);

    bool Bind();
    bool Run();
    void Stop();

private:
    void RegisterRoutes();

    std::shared_ptr<GatewayHttpProcessor> _processor;
    std::string _host;
    std::uint16_t _port;
    httplib::Server _server;
    bool _bound{false};
};

} // namespace im::gateway
