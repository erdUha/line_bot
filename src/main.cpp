#include <iostream>
#include <string>
#include <httplib.h>
#include <nlohmann/json.hpp>
#include <inja/inja.hpp>
#include <pqxx/pqxx>

#define DEBUG 1

#include "config.hpp"
#include "handlers/all_handlers.hpp"

int main()
{
  const auto& config = Config::get();

  httplib::Client tg_cli("https://api.telegram.org/");

  httplib::Params webhook_params{
    {"url", config.server_url + "/webhook"},
    {"secret_token", config.webhook_secret}
  };

  // Setting TG webhook
  auto res = tg_cli.Post("/bot" + config.bot_token + "/setWebhook", webhook_params);

  if (res)
    std::cout << "Webhook status: " << res->body << std::endl;
  else
  {
    std::cout << "Cannot connect to https://api.telegram.org/!";
  }

  httplib::Server svr;

  // For better concurrency
  svr.new_task_queue = [] { return new httplib::ThreadPool(32); };

  svr.set_payload_max_length(1024 * 1024); // 1 MiB
  svr.set_read_timeout(5, 0);
  svr.set_write_timeout(5, 0);
  svr.set_keep_alive_timeout(5);

  try
  {
    pqxx::connection cx(config.database_url);

    pqxx::work creating_tables{cx};
    creating_tables.exec(
      "CREATE TABLE IF NOT EXISTS users ("
      "  telegram_id BIGINT PRIMARY KEY,"
      "  username VARCHAR(255) UNIQUE,"
      "  first_name VARCHAR(255) NOT NULL,"
      "  last_name VARCHAR(255)"
      ");"
    );

    creating_tables.exec(
      "CREATE TABLE IF NOT EXISTS lines ("
      "  line_id BIGINT GENERATED ALWAYS AS IDENTITY PRIMARY KEY,"
      "  course_name VARCHAR(255) NOT NULL,"
      "  line_name VARCHAR(255),"
      "  is_group_work BOOLEAN NOT NULL,"
      "  defence_date DATE NOT NULL,"
      "  creator_id BIGINT,"
      "  CONSTRAINT fk_user"
      "    FOREIGN KEY (creator_id)"
      "    REFERENCES users(telegram_id)"
      "    ON DELETE SET NULL"
      ");"
      "CREATE INDEX IF NOT EXISTS idx_lines_creator_id ON lines(creator_id);"
    );

    creating_tables.exec(
      "CREATE TABLE IF NOT EXISTS reservations ("
      "  spot_id BIGINT GENERATED ALWAYS AS IDENTITY PRIMARY KEY,"
      "  line_id BIGINT NOT NULL,"
      "  position INT NOT NULL,"
      "  reserved_by_id BIGINT NOT NULL,"
      "  CONSTRAINT fk_line"
      "    FOREIGN KEY (line_id)"
      "    REFERENCES lines(line_id)"
      "    ON DELETE CASCADE,"
      "  CONSTRAINT fk_user"
      "    FOREIGN KEY (reserved_by_id)"
      "    REFERENCES users(telegram_id)"
      "    ON DELETE CASCADE,"
      "  CONSTRAINT unique_user_reservation"
      "    UNIQUE (line_id, reserved_by_id),"
      "  CONSTRAINT positive_position"
      "    CHECK (position > 0)"
      ");"
      "CREATE INDEX IF NOT EXISTS idx_reservations_reserved_by_id ON reservations(reserved_by_id);"
    );
    creating_tables.commit();
    std::cout << "Tables were created successfully!\n";
  }
  catch (std::exception const &e)
  {
    std::cerr << "Startup DB Error: " << e.what() << '\n';
    return 1;
  }

  auto ret_styles = svr.set_mount_point("/styles", "./public/styles");
  if (!ret_styles)
  {
    std::cerr << "The './public/styles' directory doesn't exist!" << std::endl;
    return 1;
  }

  auto ret_scripts = svr.set_mount_point("/js", "./public/js");
  if (!ret_scripts)
  {
    std::cerr << "The './public/js' directory doesn't exist!" << std::endl;
    return 1;
  }

  inja::Environment env{"./templates/"};

  svr.Get("/", [](const auto& req, auto& res) {
    res.set_file_content("./public/html/loading.html");
  });

  // TODO: delete
  svr.Get("/line", [](const auto& req, auto& res) {
    res.set_file_content("./public/html/line.html");
  });

  svr.Post("/webhook",
           handlers::webhook_handler(config, tg_cli));

  svr.Post("/api/app_opened",
           handlers::app_opened_handler(config, env));

  svr.Post("/api/register",
           handlers::register_handler(config));

  svr.Post("/api/get_users",
           handlers::get_users_handler(config));

  svr.Post("/api/new_line",
           handlers::new_line_handler(config));

  svr.Post("/api/remove_line",
           handlers::remove_line_handler(config));

  svr.Post("/api/get_lines",
           handlers::get_lines_handler(config));

  svr.Post("/api/new_reservation",
           handlers::new_reservation_handler(config));

  svr.Post("/api/remove_reservation",
           handlers::remove_reservation_handler(config));

  svr.Post("/api/get_reservations",
           handlers::get_reservations_handler(config));

  std::cout << "Listening on 0.0.0.0:" << config.port << "...\n";
  svr.listen("0.0.0.0", config.port);

  return 0;
}
