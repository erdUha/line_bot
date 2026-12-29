#include <iostream>
#include <string>
#include <map>
#include <httplib.h>
#include <nlohmann/json.hpp>
#include <pqxx/pqxx>

#include "config.hpp"
#include "handlers/lines.hpp"
#include "utils.hpp"

namespace handlers {

httplib::Server::Handler remove_line_handler(const Config& config)
{
  return [config](const httplib::Request& req, httplib::Response& res)
  {
    try
    {
      auto json_body = nlohmann::json::parse(req.body, nullptr, false);

      if (json_body.is_discarded() || !json_body.is_object())
      {
        res.status = 400;
        nlohmann::json responseObj = {
          {"status", "invalid"},
          {"message", "Invalid payload"}
        };
        res.set_content(responseObj.dump(), "application/json");
        return;
      }

      if (!json_body.contains("initData"))
      {
        res.status = 400;
        nlohmann::json responseObj = {
          {"status", "invalid"},
          {"message", "No initData provided"}
        };
        res.set_content(responseObj.dump(), "application/json");
        return;
      }

      std::string init_data_str = json_body.at("initData");

      if (init_data_str.empty())
      {
        res.status = 400;
        nlohmann::json responseObj = {
          {"status", "invalid"},
          {"message", "Empty initData"}
        };
        res.set_content(responseObj.dump(), "application/json");
        return;
      }

      httplib::Params params;
      httplib::detail::parse_query_text(init_data_str, params);
      std::map<std::string, std::string> fields;
      for (const auto& [key, value] : params) {
        fields[key] = value;
      }

      int valid = utils::verify_init_data(init_data_str, fields, config.bot_token);

      if (valid == -1)
      {
        res.status = 401;
        nlohmann::json responseObj = {
          {"status", "expired"},
          {"message", "Your session is expired!"}
        };
        res.set_content(responseObj.dump(), "application/json");
        return;
      }

      if (!valid)
      {
        res.status = 401;
        nlohmann::json responseObj = {
          {"status", "failure"},
          {"message", "Your hash wasn't verified!"}
        };
        res.set_content(responseObj.dump(), "application/json");
        return;
      }

      const auto user_json = nlohmann::json::parse(fields["user"]);

      std::int64_t creator_id = user_json.at("id").get<std::int64_t>();

      pqxx::connection cx(config.database_url);

      pqxx::work w{cx};

      const auto find_line_id = json_body.find("line_id");
      if (find_line_id == json_body.end() || !find_line_id->is_number_integer())
      {
        res.status = 400;
        nlohmann::json responseObj = {
          {"status", "failure"},
          {"message", "No line_id in body or not integer!"}
        };
        res.set_content(responseObj.dump(), "application/json");
        return;
      }
      const std::int64_t line_id = find_line_id->get<std::int64_t>();

      std::string check_user = "";

      for (auto [q_fn] : w.query<std::string>(
              "SELECT u.first_name"
              "  FROM users u"
              "  JOIN lines l"
              "  ON u.telegram_id = l.creator_id"
              "  WHERE u.telegram_id = $1"
              "  AND   l.line_id = $2 LIMIT 1",
              pqxx::params{
                creator_id,
                line_id
              }
            )
          )
      {
        check_user = q_fn;
      }

      if (check_user.empty())
      {
        res.status = 403;
        nlohmann::json responseObj = {
          {"status", "forbidden"},
          {"message", "You are not authorized to remove this line!"}
        };
        res.set_content(responseObj.dump(), "application/json");
        return;
      }

      w.exec("DELETE FROM lines"
             "  WHERE creator_id = $1"
             "  AND   line_id = $2",
             pqxx::params{
                 creator_id,
                 line_id
               }
             );

      w.commit();

      std::cout << "Successfully deleted line " << line_id << std::endl;

      nlohmann::json responseObj = {
        {"status", "success"},
        {"message", "Successfully removed line!"}
      };

      res.set_content(responseObj.dump(), "application/json");
    }
    catch (std::exception const &e)
    {
      std::cerr << "[new_reservation_handler] ERROR: " << e.what() << '\n';
      res.status = 500;
      nlohmann::json responseObj = {
        {"status", "failure"},
        {"message", "Internal server error"}
      };
      res.set_content(responseObj.dump(), "application/json");
      return;
    }
  };
}

}
