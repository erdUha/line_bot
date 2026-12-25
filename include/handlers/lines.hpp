#pragma once

#include <string>
#include <httplib.h>

namespace handlers {

  httplib::Server::Handler new_line_handler(const Config& config);

  httplib::Server::Handler remove_line_handler(const Config& config);

  std::string to_dotted_date(std::string_view iso);
  nlohmann::json get_multiple_lines(pqxx::work& w, int64_t user_telegram_id);
  httplib::Server::Handler get_lines_handler(const Config& config);

}
