#!/bin/bash
set -euo pipefail

if [ -f .env ]; then
  set -a
  source .env
  set +a
fi

cmake -B ./build -G Ninja \
    -DCMAKE_CXX_STANDARD=20
cmake --build ./build --parallel

echo
./build/line_bot
