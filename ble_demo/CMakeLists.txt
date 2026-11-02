cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(deepsick_ble_demo)
# Application UI, business semantics, radio transport and role validation.
target_sources(app PRIVATE src/main.c src/ble_transport.c src/app_commands.c src/peer_identity.c)
target_sources_ifdef(CONFIG_CLIMBLINK_FOTA app PRIVATE src/fota_support.c)
