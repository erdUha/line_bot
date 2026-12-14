#include <iostream>
#include <string>
#include <map>
#include <httplib.h>
#include <nlohmann/json.hpp>
#include <inja/inja.hpp>
#include <pqxx/pqxx>

#include "config.hpp"
#include "handlers/users.hpp"
#include "utils.hpp"

namespace handlers {

httplib::Server::Handler app_opened_handler(const Config& config, inja::Environment& env)
{
  return [config, &env](const httplib::Request& req, httplib::Response& res)
  {
    auto json_body = nlohmann::json::parse(req.body);

    try
    {
      std::string init_data_str = json_body.at("initData").get<std::string>();

      httplib::Params params;
      httplib::detail::parse_query_text(init_data_str, params);
      std::map<std::string, std::string> fields;
      for (const auto& [key, value] : params) {
        fields[key] = value;
      }

      bool valid = utils::verify_init_data(init_data_str, fields, config.bot_token);

      if (!valid)
      {
        res.status = 403;
        nlohmann::json responseObj = {
          {"status", "forbidden"},
          {"message", "Your hash wasn't verified or request expired!"}
        };
        res.set_content(responseObj.dump(), "application/json");
        return;
      }

      const auto user_json = nlohmann::json::parse(fields["user"]);

      std::int64_t telegram_id = user_json.at("id").get<std::int64_t>();
      std::string username = user_json.at("username").get<std::string>();
      std::string first_name = user_json.at("first_name").get<std::string>();
      std::string last_name = user_json.at("last_name").get<std::string>();

      bool is_admin = telegram_id == config.admin_tg_id;

      pqxx::connection cx(config.database_url);

      pqxx::work w{cx};

      std::string check_user = "";

      for (auto [q_fn] : w.query<std::string>(
            "SELECT first_name FROM users"
            "  WHERE telegram_id = $1 LIMIT 1", telegram_id))
      {
        check_user = q_fn;
      }

      if (check_user.empty())
      {
        res.status = 404;
        nlohmann::json responseObj = {
          {"status", "registration"},
          {"message", "You need to register in the app"},
          {"admin_username", config.admin_username}
        };
        res.set_content(responseObj.dump(), "application/json");
        return;
      }

      nlohmann::json data{
        {
          "lines", nlohmann::json::array({
            {
              {"name", "Assignment 2"},
              {"course", "ISF"},
              {"date", "01.12.2026"},
              {"day_of_day", "Friday"},
              {"student_number", "13/20"},
              {"is_enrolled", true},
            },
            {
              {"name", "Assignment 3"},
              {"course", "ISF"},
              {"date", "13.12.2026"},
              {"day_of_day", "Tuesday"},
              {"student_number", "6/20"},
              {"is_enrolled", false},
            },
          })
        }
      };
      const std::string index_str = env.render_file("index.html", data);
      res.set_content(index_str, "text/html");
    }
    catch (std::exception const &e)
    {
      std::cerr << "[app_opened_handler] ERROR: " << e.what() << '\n';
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
