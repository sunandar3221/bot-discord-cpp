cmake_minimum_required(VERSION 3.16)
project(discord_bot VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/deps/include
)

link_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}/deps/lib
)

set(SOURCES
    src/main.cpp
    src/config.cpp
    src/database.cpp
    src/commands/utility_commands.cpp
    src/commands/moderation_commands.cpp
    src/commands/economy_commands.cpp
    src/commands/game_commands.cpp
    src/commands/verification_commands.cpp
    src/events/message_events.cpp
    src/events/guild_events.cpp
    src/events/interaction_events.cpp
    src/web/oauth_server.cpp
)

add_executable(discord_bot ${SOURCES})

target_link_libraries(discord_bot
    dpp
    ssl
    crypto
    pthread
)

set_target_properties(discord_bot PROPERTIES
    BUILD_RPATH "\$ORIGIN/deps/lib"
    INSTALL_RPATH "\$ORIGIN/deps/lib"
)
