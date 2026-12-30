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
      {"is_reserved_by_you", q_ir}
    });
  }

  return select_reservations;
}

nlohmann::json get_lines_update(pqxx::work& w, const std::int64_t& user_tg_id)
{
  nlohmann::json select_lines = nlohmann::json::array();

  for (auto [q_li, q_cn, q_ln, q_dd, q_dow, q_igw, q_fn, q_rc, q_ts, q_ir, q_icbm] :
        w.query<int64_t,
                std::string,
                std::string,
                std::string,
                std::string,
                bool,
                std::string,
                int,
                int,
                bool,
                bool>(
          "SELECT l.line_id,"
          "       l.course_name,"
          "       l.line_name,"
          "       l.defence_date,"
          "       TO_CHAR(l.defence_date, 'FMDay') AS day_of_week,"
          "       l.is_group_work,"
          "       u.first_name,"
          "       COUNT(r.line_id) as reservation_count,"
          "       (SELECT COUNT(*) FROM users) as total_students,"
          "       COALESCE(BOOL_OR(r.reserved_by_id = $1), false) AS is_reserved,"
          "       COALESCE(l.creator_id = $1, false) AS is_created_by_me"
          "  FROM lines l"
          "  JOIN users u"
          "    ON l.creator_id = u.telegram_id"
          "  LEFT JOIN reservations r"
          "    ON l.line_id = r.line_id"
          "  WHERE l.defence_date >= CURRENT_DATE"
          "  GROUP BY l.line_id, u.telegram_id"
          "  ORDER BY l.defence_date",
          user_tg_id
        )
      )
  {
    select_lines.push_back({
      {"line_id", q_li},
      {"course_name", q_cn},
      {"line_name", q_ln},
      {"defence_date", to_dotted_date(q_dd)},
      {"day_of_week", q_dow},
      {"is_group_work", q_igw},
      {"creator_first_name", q_fn},
      {"reservation_count", q_rc},
      {"total_students", q_ts},
      {"is_reserved", q_ir},
      {"is_created_by_me", q_icbm}
    });
  }

  return select_lines;
}

httplib::Server::Handler get_reservations_handler(const Config& config)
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
        res.status = 403;
        nlohmann::json responseObj = {
          {"status", "forbidden"},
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

      const auto find_line_id = json_body.find("line_id");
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

      const nlohmann::json select_all_reservations = get_all_reservations(w, line_id, user_telegram_id);

      const std::int64_t user_count = w.query_value<std::int64_t>(
        "SELECT COUNT(*) FROM users"
      );

      const nlohmann::json lines_update = get_lines_update(w, user_telegram_id);

      int is_group_work = -1;

      for (auto [q_igw] : w.query<bool>(
        "SELECT is_group_work"
        "  FROM lines"
        "  WHERE line_id = $1",
        line_id
      ))
      {
        is_group_work = q_igw;
      }

      if (is_group_work == -1)
      {
        res.status = 404;
        nlohmann::json responseObj = {
          {"status", "not found"},
          {"message", "Line wasn't found!"}
        };
        res.set_content(responseObj.dump(), "application/json");
        return;
      }

      nlohmann::json responseObj = {
        {"status", "success"},
        {"message", "OK"},
        {"is_group_work", is_group_work},
        {"reservations", select_all_reservations},
        {"user_count", user_count},
        {"lines_update", lines_update}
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
