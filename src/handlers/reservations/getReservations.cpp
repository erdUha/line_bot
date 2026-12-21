#include <iostream>
#include <string>
#include <httplib.h>
#include <nlohmann/json.hpp>
#include <pqxx/pqxx>

#include "config.hpp"
#include "handlers/lines.hpp"
#include "utils.hpp"

namespace handlers {

nlohmann::json get_all_reservations(pqxx::work& w, const std::int64_t& line_id, const std::int64_t& user_tg_id)
{
  nlohmann::json select_reservations = nlohmann::json::array();

  for (auto [q_p, q_rb, q_ir] : w.query<int, std::string, bool>(
          "SELECT r.position,"
          "       CASE"
          "         WHEN COALESCE(u.last_name, '') = '' THEN u.first_name"
          "         ELSE u.first_name || ' ' || LEFT(u.last_name, 1) || '.'"
          "       END AS reserved_by,"
          "       (r.reserved_by_id = $2) AS is_reserved"
          "  FROM reservations r"
          "  JOIN users u"
          "  ON r.reserved_by_id = u.telegram_id"
          "  WHERE r.line_id = $1"
          "  GROUP BY r.position, r.reserved_by_id, u.first_name, u.last_name"
          "  ORDER BY r.position",
          pqxx::params{
            line_id,
            user_tg_id
          }
        )
      )
  {
    select_reservations.push_back({
      {"position", q_p},
      {"reserved_by", q_rb},
      {"is_reserved", q_ir}
    });
  }

  return select_reservations;
}

httplib::Server::Handler get_reservations_handler(const Config& config)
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
          {"status", "forbidden"},
          {"message", "Invalid payload"}
        };
        res.set_content(responseObj.dump(), "application/json");
        return;
      }

#ifndef DEBUG

      if (!json_body.contains("initData"))
      {
        res.status = 400;
        nlohmann::json responseObj = {
          {"status", "forbidden"},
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
          {"status", "forbidden"},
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

      std::int64_t user_telegram_id = user_json.at("id").get<std::int64_t>();

      pqxx::connection cx(config.database_url);

      pqxx::work w{cx};

      std::string check_user = "";

      for (auto [q_fn] : w.query<std::string>(
              "SELECT first_name FROM users"
              "  WHERE telegram_id = $1 LIMIT 1",
              user_telegram_id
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
          {"message", "You are not authorized to view users!"}
        };
        res.set_content(responseObj.dump(), "application/json");
        return;
      }
#else

      std::int64_t user_telegram_id = 0;

      pqxx::connection cx(config.database_url);

      pqxx::work w{cx};

#endif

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

      nlohmann::json select_all_reservations = get_all_reservations(w, line_id, user_telegram_id);

      std::int64_t user_count = w.query_value<std::int64_t>(
        "SELECT COUNT(*) FROM users"
      );

      nlohmann::json responseObj = {
        {"status", "success"},
        {"message", "OK"},
        {"reservations", select_all_reservations},
        {"user_count", user_count}
      };

      res.set_content(responseObj.dump(), "application/json");
    }
    catch (std::exception const &e)
    {
      std::cerr << "[get_reservations_handler] ERROR: " << e.what() << '\n';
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
