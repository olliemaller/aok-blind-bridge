#!/usr/bin/env bash
# Host test of the whole firmware (test/test_bridge.cpp), with the framework and ArduinoJson that
# PlatformIO installed. Run a build first. Extra arguments go to the compiler (-DUSE_ETH).
set -euo pipefail
cd "$(dirname "$0")/.."
fw="$HOME/.platformio/packages/framework-arduinoespressif32"
core="$fw/cores/esp32"
srv="$fw/libraries/WebServer/src"
out="$(mktemp -d)"
trap 'rm -rf "$out"' EXIT
python3 tools/embed_ui.py > /dev/null
g++ -x c++ -std=gnu++17 -w -I test/host -I "$core" -c "$core/stdlib_noniso.c" -o "$out/noniso.o"
g++ -O1 -std=gnu++17 -w -include test/host/Arduino.h -I test/host -I include -I .pio/libdeps/hw395/ArduinoJson/src \
  -I "$srv" -I "$core" -I "$fw/tools/sdk/esp32/include/nghttp/port/include" \
  -DARDUINO=10812 -DARDUINOJSON_ENABLE_PROGMEM=0 "$@" \
  test/test_bridge.cpp "$core"/{WString,Print,Stream,IPAddress}.cpp "$srv"/{WebServer,Parsing}.cpp "$srv/detail/mimetable.cpp" \
  "$out/noniso.o" -o "$out/bridge"
"$out/bridge"
