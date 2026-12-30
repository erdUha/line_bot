#include <iostream>
#include <string>
#include <map>
#include <httplib.h>
#include <nlohmann/json.hpp>
#include <pqxx/pqxx>

#include "config.hpp"
#include "handlers/reservations.hpp"
#include "utils.hpp"

namespace handlers {

httplib::Server::Handler remove_reservation_handler(const Config& config)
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

      if (!json_body.contains("initData") || !json_body["initData"].is_string())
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
          {"status", "unauthenticated"},
          {"message", "Your hash wasn't verified!"}
        };
        res.set_content(responseObj.dump(), "application/json");
        return;
      }

      const auto user_json = nlohmann::json::parse(fields["user"]);

      std::int64_t creator_id = user_json.at("id").get<std::int64_t>();

      pqxx::connection cx(config.database_url);

      pqxx::work w{cx};

      std::string check_user = "";

      for (auto [q_fn] : w.query<std::string>(
              "SELECT first_name FROM users "
              "WHERE telegram_id = $1 LIMIT 1",
              creator_id
            )
          )
      {
        check_user = q_fn;
      }

      if (check_user.empty())
      {
        res.status = 401;
        nlohmann::json responseObj = {
          {"status", "failure"},
          {"message", "You are not authorized to remove a reservation!"}
        };
        res.set_content(responseObj.dump(), "application/json");
        return;
      }

      auto find_line_id = json_body.find("line_id");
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

      bool is_line_exists = false;

      for (auto [group_work] : w.query<bool>(
        "SELECT is_group_work FROM lines "
        "WHERE line_id = $1",
        line_id
      ))
      {
        is_line_exists = true;
      }

      if (!is_line_exists)
      {
        res.status = 404;
        nlohmann::json responseObj = {
          {"status", "not found"},
          {"message", "Line ID was not found!"}
        };
        res.set_content(responseObj.dump(), "application/json");
        return;
      }

      int check_if_reserved = 0;

      for (auto [q_p] : w.query<int>(
            "SELECT position FROM reservations"
            "  WHERE reserved_by_id = $1"
            "  AND   line_id = $2",
            pqxx::params{
              creator_id,
              line_id
            }
          )
        )
      {
        check_if_reserved = q_p;
      }

      if (!check_if_reserved)
      {
        res.status = 401;
        nlohmann::json responseObj = {
          {"status", "failure"},
          {"message", "No reservations to delete!"}
        };
        res.set_content(responseObj.dump(), "application/json");
        return;
      }

      w.exec("DELETE FROM reservations"
             "  WHERE reserved_by_id = $1"
             "  AND   line_id = $2",
             pqxx::params{
                 creator_id,
                 line_id
               }
             );

      w.commit();

      nlohmann::json responseObj = {
        {"status", "success"},
        {"message", "Successfully removed your reservation!"}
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
