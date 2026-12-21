#include <iostream>
#include <string>
#include <map>
#include <httplib.h>
#include <nlohmann/json.hpp>
#include <inja/inja.hpp>
#include <pqxx/pqxx>

#include "config.hpp"
#include "handlers/users.hpp"
#include "handlers/lines.hpp"
#include "utils.hpp"

namespace handlers {

httplib::Server::Handler app_opened_handler(const Config& config, inja::Environment& env)
{
  return [config, &env](const httplib::Request& req, httplib::Response& res)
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

      std::string init_data_str = json_body.at("initData").get<std::string>();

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
          {"message", "Your session is expired! Try reloading the app."}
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

#else

      std::int64_t telegram_id = 0;

      pqxx::connection cx(config.database_url);

      pqxx::work w{cx};

#endif

      std::int64_t user_count = w.query_value<std::int64_t>(
        "SELECT COUNT(*) FROM users"
      );

      nlohmann::json data{
        {
          "lines", handlers::get_multiple_lines(w, telegram_id)
        }
      };
      const std::string index_str = env.render_file("index.html", data);

      nlohmann::json responseObj = {
        {"status", "success"},
        {"user_count", user_count},
        {"page", index_str}
      };

      res.set_content(responseObj.dump(), "application/json");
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
