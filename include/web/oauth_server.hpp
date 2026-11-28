#pragma once

#include <string>
#include <cstdint>

namespace WebServer {
    void start(uint16_t port);
    void stop();
    bool is_running_status();
}
