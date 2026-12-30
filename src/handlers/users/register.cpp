#include <algorithm>
#include <cctype>
#include <iostream>
#include <string>
#include <map>
#include <optional>
#include <httplib.h>
#include <nlohmann/json.hpp>
#include <pqxx/pqxx>

#include "config.hpp"
#include "handlers/users.hpp"
#include "utils.hpp"

namespace {

std::string trim_copy(std::string s)
{
  auto not_space = [](unsigned char ch) { return !std::isspace(ch); };
  s.erase(s.begin(), std::find_if(s.begin(), s.end(), not_space));
  s.erase(std::find_if(s.rbegin(), s.rend(), not_space).base(), s.end());
  return s;
}

bool has_forbidden_name_chars(const std::string& s)
{
  for (unsigned char ch : s)
  {
    if (ch < 0x20 || ch == 0x7F || ch == '<' || ch == '>' || ch == '"' || ch == '\'' || ch == '&')
      return true;
  }
  return false;
}

// Counts UTF-8 code points rather than raw bytes so Cyrillic/Unicode names aren't penalized.
std::size_t utf8_codepoint_len(const std::string& s)
{
  std::size_t count = 0;
  for (unsigned char ch : s)
  {
    if ((ch & 0xC0) != 0x80)
      ++count;
  }
  return count;
}

void send_json(httplib::Response& res, int status, const std::string& status_str, const std::string& msg)
{
  res.status = status;
  nlohmann::json body = {
    {"status", status_str},
    {"message", msg}
  };
  res.set_content(body.dump(), "application/json");
}

} // namespace

namespace handlers {

httplib::Server::Handler register_handler(const Config& config)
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

      std::int64_t telegram_id = user_json.at("id").get<std::int64_t>();

      std::optional<std::string> username;
      if (user_json.contains("username") && user_json["username"].is_string())
      {
        const auto u = user_json["username"].get<std::string>();
        if (!u.empty())
          username = u;
      }

      const auto find_group_password = json_body.find("group_password");
      if (find_group_password == json_body.end() || !find_group_password->is_string())
      {
        res.status = 400;
        nlohmann::json responseObj = {
          {"status", "invalid"},
          {"message", "No group_password in body or not string!"}
        };
        res.set_content(responseObj.dump(), "application/json");
        return;
      }
      const std::string group_password = find_group_password->get<std::string>();

      if (group_password.empty() || group_password.size() > 72)
      {
        res.status = 401;
        nlohmann::json responseObj = {
          {"status", "unauthenticated"},
          {"message", "Group password is empty or too long"}
        };
        res.set_content(responseObj.dump(), "application/json");
        return;
      }

      const auto find_first_name = json_body.find("first_name");
      if (find_first_name == json_body.end() || !find_first_name->is_string())
      {
        res.status = 400;
        nlohmann::json responseObj = {
          {"status", "invalid"},
          {"message", "No first_name in body or not string!"}
        };
        res.set_content(responseObj.dump(), "application/json");
        return;
      }
      const std::string first_name = trim_copy(find_first_name->get<std::string>());

      const auto find_last_name = json_body.find("last_name");
      if (find_last_name == json_body.end() || !find_last_name->is_string())
      {
        res.status = 400;
        nlohmann::json responseObj = {
          {"status", "invalid"},
          {"message", "No last_name in body or not string!"}
        };
        res.set_content(responseObj.dump(), "application/json");
        return;
      }
      const std::string last_name = trim_copy(find_last_name->get<std::string>());

      const std::size_t fn_len = utf8_codepoint_len(first_name);
      const std::size_t ln_len = utf8_codepoint_len(last_name);

      bool is_input_fail = false;
      std::string fail_message;

      if (fn_len < 2)
      {
        is_input_fail = true;
        fail_message = "First name is too short! It's should be 2 characters or more!";
      }
      else if (fn_len > 16)
      {
        is_input_fail = true;
        fail_message = "First name is too long! It's shouldn't exceed 16 characters!";
      }
      else if (!last_name.empty() && ln_len < 2)
      {
        is_input_fail = true;
        fail_message = "Last name is too short! It's should be 2 characters or more!";
      }
      else if (ln_len > 16)
      {
        is_input_fail = true;
        fail_message = "Last name is too long! It's shouldn't exceed 16 characters!";
      }
      else if (has_forbidden_name_chars(first_name) || has_forbidden_name_chars(last_name))
      {
        is_input_fail = true;
        fail_message = "Name contains invalid characters!";
      }

      if (is_input_fail)
      {
        res.status = 400;
        nlohmann::json responseObj = {
          {"status", "failure"},
          {"message", fail_message}
        };
        res.set_content(responseObj.dump(), "application/json");
        return;
      }

      if (!utils::verify_bcrypt_hash(group_password, config.group_password_hash))
      {
        res.status = 401;
        nlohmann::json responseObj = {
          {"status", "unauthenticated"},
          {"message", "Wrong group password!"}
        };
        res.set_content(responseObj.dump(), "application/json");
        return;
      }

      pqxx::connection cx(config.database_url);

      pqxx::work w{cx};

      const pqxx::result r = w.exec("INSERT INTO users"
             "  (telegram_id, username, first_name, last_name)"
             "  VALUES ($1, $2, $3, $4)"
             "  ON CONFLICT (telegram_id) DO NOTHING",
             pqxx::params{
                 telegram_id,
                 username,
                 first_name,
                 last_name
               }
             );

      if (r.affected_rows() == 0)
      {
        res.status = 409;
        nlohmann::json responseObj = {
          {"status", "failure"},
          {"message", "User is already in the Database!"}
        };
        res.set_content(responseObj.dump(), "application/json");
        return;
      }

      w.commit();

      nlohmann::json responseObj = {
        {"status", "success"},
        {"message", "Registered successfully!"}
      };

      res.set_content(responseObj.dump(), "application/json");
    }
    catch (std::exception const &e)
    {
      std::cerr << "[new_user_handler] ERROR: " << e.what() << '\n';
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
