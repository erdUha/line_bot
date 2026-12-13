#pragma once

#include <string>
#include <httplib.h>

namespace handlers {

  httplib::Server::Handler webhook_handler(const Config& config, httplib::Client& tg_cli);

}
