#include <httplib.h>
#include <nlohmann/json.hpp>

#include "config.hpp"
#include "handlers/tg.hpp"

namespace handlers {

httplib::Server::Handler webhook_handler(const Config& config, httplib::Client& tg_cli)
{
  return [config, &tg_cli](const httplib::Request& req, httplib::Response& res)
  {
    try
    {
      // Security stuff
      if (req.get_header_value("X-Telegram-Bot-Api-Secret-Token") != config.webhook_secret)
      {
        res.status = 403;
        return;
      }

      const nlohmann::json json_body = nlohmann::json::parse(req.body, nullptr, false);
      if (json_body.is_discarded())
      {
        res.status = 400;
        return;
      }

      if (!json_body.contains("message")) { res.status = 200; return; }
      const nlohmann::json message = json_body.at("message").get<nlohmann::json>();

      if (!message.contains("chat")) { res.status = 200; return; }
      const nlohmann::json chat = message.at("chat").get<nlohmann::json>();

      if (!chat.contains("id")) { res.status = 200; return; }
      const int64_t chat_id = chat.at("id").get<int64_t>();

      if (!message.contains("from")) { res.status = 200; return; }
      const nlohmann::json from = message.at("from").get<nlohmann::json>();

      if (!message.contains("text")) { res.status = 200; return; }
      std::string message_text = message.at("text").get<std::string>();

      if (message_text == "/start")
      {
        nlohmann::json send_message_params{
          {"chat_id", chat_id},
          {"text", "Welcome! Press the button below to open the app"},
          {"reply_markup", {
            {"inline_keyboard", {
              {
                {
                  {"text", "Open Mini App"},
                  {"web_app", {{"url", "https://netbok.mulard-albacore.ts.net/"}}}
                }
              }
            }}
          }}
        };

        tg_cli.Post("/bot" + config.bot_token + "/sendMessage", send_message_params.dump(), "application/json");
      }
    } catch (std::exception const &e)
    {
      std::cerr << "[webhook_handler] ERROR: " << e.what() << '\n';
      res.status = 500;
      nlohmann::json responseObj = {
        {"status", "server error"},
        {"message", "Internal server error"}
      };
      res.set_content(responseObj.dump(), "application/json");
      return;
    }
    res.status = 200;
    res.set_content("OK", "text/plain");
  };
}

}
