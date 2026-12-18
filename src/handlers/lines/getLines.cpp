#include <iostream>
#include <chrono>
#include <format>
#include <string>
#include <string_view>
#include <httplib.h>
#include <nlohmann/json.hpp>
#include <pqxx/pqxx>

#include "config.hpp"
#include "handlers/lines.hpp"
#include "utils.hpp"

namespace handlers {

std::string to_dotted_date(std::string_view iso) {
  if (iso.size() < 10) return std::string(iso);
  return std::format("{}.{}.{}", iso.substr(8, 2), iso.substr(5, 2), iso.substr(0, 4));
}

nlohmann::json get_one_line(pqxx::work& w, const std::int64_t line_id)
{
  nlohmann::json select_line;

  for (auto [q_li, q_cn, q_lin, q_dd, q_igw, q_ti, q_fn, q_ln] :
        w.query<int64_t,
                std::string,
                std::string,
                std::string,
                bool,
                std::int64_t,
                std::string,
                std::string>(
          "SELECT l.line_id, l.course_name,"
          "  l.line_name, l.defence_date, l.is_group_work,"
          "  u.telegram_id, u.first_name, u.last_name"
          "  FROM lines l"
          "  JOIN users u"
          "  ON l.creator_id = u.telegram_id"
          "  WHERE l.line_id = $1 LIMIT 1",
          line_id
        )
      )
  {
    select_line = {
      {"line_id", q_li},
      {"course_name", q_cn},
      {"line_name", q_lin},
      {"defence_date", to_dotted_date(q_dd)},
      {"is_group_work", q_igw},
      {"creator_id", q_ti},
      {"creator_first_name", q_fn},
      {"creator_last_name", q_ln}
    };
  }

  return select_line;
}

nlohmann::json get_multiple_lines(pqxx::work& w, int64_t user_telegram_id)
{
  nlohmann::json select_lines = nlohmann::json::array();

  for (auto [q_li, q_cn, q_ln, q_dd, q_dow, q_igw, q_fn, q_rc, q_ts, q_ir] :
        w.query<int64_t,
                std::string,
                std::string,
                std::string,
                std::string,
                bool,
                std::string,
                int,
                int,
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
          "       COALESCE(BOOL_OR(r.reserved_by_id = $1), false) AS is_reserved"
          "  FROM lines l"
          "  JOIN users u"
          "  ON l.creator_id = u.telegram_id"
          "  LEFT JOIN reservations r"
          "  ON l.line_id = r.line_id"
          "  WHERE l.defence_date >= CURRENT_DATE"
          "  GROUP BY l.line_id, u.telegram_id"
          "  ORDER BY l.defence_date",
          user_telegram_id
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
      {"is_reserved", q_ir}
    });
  }

  return select_lines;
}

httplib::Server::Handler get_lines_handler(const Config& config)
{
  return [config](const httplib::Request& req, httplib::Response& res)
  {
    try
    {
      auto json_body = nlohmann::json::parse(req.body, nullptr, false);

      if (json_body.is_discarded() || !json_body.is_object())
      {
        res.status = 403;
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
        res.status = 403;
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
        res.status = 403;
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

      const int64_t user_telegram_id = user_json.at("id").get<std::int64_t>();

      pqxx::connection cx(config.database_url);

      pqxx::work w{cx};

      std::string check_user = "";

      for (auto [q_fn] : w.query<std::string>(
              "SELECT first_name FROM users WHERE telegram_id = $1 LIMIT 1",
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
          {"message", "You are not authorized to view lines!"}
        };
        res.set_content(responseObj.dump(), "application/json");
        return;
      }

#else

      const int64_t user_telegram_id = 0;

      pqxx::connection cx(config.database_url);

      pqxx::work w{cx};

#endif

      nlohmann::json responseObj;

      if (json_body.contains("line_id"))
      {
        nlohmann::json select_one_line = get_one_line(
          w,
          json_body.at("line_id").get<std::int64_t>()
        );

        responseObj = {
          {"status", "success"},
          {"message", "OK"},
          {"line", select_one_line}
        };
      }
      else
      {
        nlohmann::json select_multiple_lines = get_multiple_lines(w, user_telegram_id);

        responseObj = {
          {"status", "success"},
          {"message", "OK"},
          {"lines", select_multiple_lines}
        };
      }

      res.set_content(responseObj.dump(), "application/json");
    }
    catch (std::exception const &e)
    {
      std::cerr << "[get_lines_handler] ERROR: " << e.what() << '\n';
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
