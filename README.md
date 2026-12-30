## Cloning

To clone the project, use `git clone --recurse-submodules https://github.com/erdUha/line_bot.git`

## Requirements

To install all needed packages run:

Fedora:
```bash
sudo dnf install -y openssl-devel cmake postgresql-server gcc gcc-c++ libpq-devel ninja-build pkgconf-pkg-config ca-certificates
```

Debian/Ubuntu
```bash
sudo apt update && sudo apt install -y libssl-dev cmake postgresql gcc g++ libpq-dev ninja-build pkg-config ca-certificates
```

## Postgres setup

### Database creation

Run:
```bash
sudo -u postgres psql
```

and then
```
postgres=# CREATE DATABASE line;
\c line
```

### Fedora fix

To configure Postgres for native build on Fedora change `pg_hba.conf`:
```
sudo nano /var/lib/pgsql/data/pg_hba.conf
```

Swap `ident` with `scram-sha-256` in:

```
# IPv4 local connections:
host    all             all             127.0.0.1/32            scram-sha-256
# IPv6 local connections:
host    all             all             ::1/128                 scram-sha-256

```

Then, save file.

## Environment setup

For configuration create `.env` file in the project root directory

Sample `.env` file for native build:

```env
PORT=8080
WEBHOOK_SECRET='[1-256_char_secret]'
SERVER_URL='[your_global_server_url]'
LINE_BOT_TOKEN=[bot_token]
DATABASE_URL='dbname=line user=[db_user] password=[db_password] host=127.0.0.1 port=5432'
ADMIN_TG_ID=[admin_telegram_id]
ADMIN_USERNAME=[admin_username]
GROUP_PASSWORD_HASH='[bcrypt_password_hash]'
```

Sample `.env-docker` file for docker-compose build:

```env
PORT=8080
WEBHOOK_SECRET='[1-256_char_secret]'
SERVER_URL='[your_global_server_url]'
LINE_BOT_TOKEN=[bot_token]
DATABASE_URL='dbname=line user=[db_user] password=[db_password] host=db port=5432'
POSTGRES_DB=line
POSTGRES_USER=[db_user]
POSTGRES_PASSWORD=[db_password]
ADMIN_TG_ID=[admin_telegram_id]
ADMIN_USERNAME=[admin_username]
GROUP_PASSWORD_HASH='[bcrypt_password_hash]'
```

### Webhook secret generation using openssl

Use `openssl` to create a unique secret for webhook security:

```bash
echo "WEBHOOK_SECRET='$(openssl rand -base64 192 | tr '+/' '-_' | tr -d '\n')'" >> .env
```

Note: the webhook will be set on runtime.

### Group password hash generation using bash

Use `htpasswd` command from `apache2-utils` package to automatically append .env file with your group password hash:

```bash
printf "GROUP_PASSWORD_HASH='%s'\n" $(htpasswd -bnBC 10 '' [group_password] | tr -d ':\n') >> .env
```

Note: Group password should not exceed 72 characters because server-side check marks long password in a request as invalid.

## Running on Debian/Ubuntu

Run:

```bash
./build.sh
```

## Docker

Install docker:

Fedora: `sudo dnf install -y docker-compose`

Debian/Ubuntu: `sudo apt update && sudo apt install -y docker.io docker-compose`

To run the project in docker mode use `docker compose`:

```bash
sudo docker compose --env-file .env-docker up --build
```
