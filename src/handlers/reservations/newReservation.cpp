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

httplib::Server::Handler new_reservation_handler(const Config& config)
{
  return [config](const httplib::Request& req, httplib::Response& res)
  {
    try
    {
      auto json_body = nlohmann::json::parse(req.body, nullptr, false);

#ifndef DEBUG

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

      std::uint64_t creator_id = user_json.at("id").get<std::int64_t>();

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
        res.status = 403;
        nlohmann::json responseObj = {
          {"status", "forbidden"},
          {"message", "You are not authorized to reserve spots!"}
        };
        res.set_content(responseObj.dump(), "application/json");
        return;
      }

#else

      pqxx::connection cx(config.database_url);

      pqxx::work w{cx};

      std::int64_t creator_id = 0;

#endif

      auto find_line_id = json_body.find("line_id");
      if (find_line_id == json_body.end() || !find_line_id->is_number_integer())
      {
        res.status = 400;
        nlohmann::json responseObj = {
          {"status", "invalid"},
          {"message", "No line_id in body or not integer!"}
        };
        res.set_content(responseObj.dump(), "application/json");
        return;
      }

      const std::int64_t line_id = find_line_id->get<std::int64_t>();

      auto find_position = json_body.find("position");
      if (find_position == json_body.end() || !find_position->is_number_integer())
      {
        res.status = 400;
        nlohmann::json responseObj = {
          {"status", "invalid"},
          {"message", "No position in body or not integer!"}
        };
        res.set_content(responseObj.dump(), "application/json");
        return;
      }

      const int position = find_position->get<int>();

      bool is_line_exists = false;
      bool is_group_work = false;

      // Locking
      for (auto [group_work] : w.query<bool>(
        "SELECT is_group_work FROM lines "
        "WHERE line_id = $1 FOR UPDATE",
        line_id
      ))
      {
        is_line_exists = true;
        is_group_work = group_work;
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

      const std::int64_t user_count = w.query_value<std::int64_t>(
        "SELECT COUNT(*) FROM users"
      );

      if (position < 1)
      {
        res.status = 400;
        nlohmann::json responseObj = {
          {"status", "invalid"},
          {"message", "Spot number is out of range! It cannot be 0 or negative."}
        };
        res.set_content(responseObj.dump(), "application/json");
        return;
      }
      else if (position > user_count)
      {
        res.status = 400;
        nlohmann::json responseObj = {
          {"status", "invalid"},
          {"message", "Spot number is out of range! It cannot exceed number of users."}
        };
        res.set_content(responseObj.dump(), "application/json");
        return;
      }

      if (!is_group_work)
      {
        for (auto&& unused : w.query<int>(
          "SELECT position FROM reservations"
          "  WHERE position = $1"
          "  AND line_id = $2",
          pqxx::params{
            position,
            line_id
          }
        ))
        {
          res.status = 409;
          nlohmann::json responseObj = {
            {"status", "conflict"},
            {"message", "It's not a group work! Please, pick a free spot."}
          };
          res.set_content(responseObj.dump(), "application/json");
          return;
        }
      }

      w.exec("INSERT INTO reservations"
             "  (line_id, position, reserved_by_id)"
             "  VALUES ($1, $2, $3)"
             "  ON CONFLICT (line_id, reserved_by_id)"
             "  DO UPDATE SET"
             "    position = EXCLUDED.position"
             "  WHERE reservations.line_id = EXCLUDED.line_id"
             "  AND   reservations.reserved_by_id = EXCLUDED.reserved_by_id",
             pqxx::params{
               line_id,
               position,
               creator_id
             });

      w.commit();

      nlohmann::json responseObj = {
        {"status", "success"},
        {"message", "Successfully reserved the spot!"}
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
