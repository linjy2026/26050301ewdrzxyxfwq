cmake_minimum_required(VERSION 3.16)
project(MMOServer VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    add_compile_options(/W4 /WX-)
    add_compile_definitions(_WIN32_WINNT=0x0601)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
    set(THREADS_PREFER_PTHREAD_FLAG ON)
    find_package(Threads REQUIRED)
endif()

include_directories(
    ${CMAKE_SOURCE_DIR}/include
    ${CMAKE_SOURCE_DIR}/src
)

set(SOURCES
    src/main.cpp
    src/common/Logger.cpp
    src/common/Config.cpp
    src/network/UDPNetwork.cpp
    src/network/Packet.cpp
    src/network/SessionManager.cpp
    src/game/Player.cpp
    src/game/Attribute.cpp
    src/game/Scene.cpp
    src/game/AOI.cpp
    src/game/Skill.cpp
    src/game/Buff.cpp
    src/game/GameEngine.cpp
    src/storage/FileStorage.cpp
    src/core/MessageQueue.cpp
    src/core/ThreadPool.cpp
)

set(HEADERS
    include/common/Logger.hpp
    include/common/Config.hpp
    include/common/Types.hpp
    include/network/UDPNetwork.hpp
    include/network/Packet.hpp
    include/network/Session.hpp
    include/network/SessionManager.hpp
    include/game/Player.hpp
    include/game/Attribute.hpp
    include/game/Scene.hpp
    include/game/AOI.hpp
    include/game/Skill.hpp
    include/game/Buff.hpp
    include/game/GameEngine.hpp
    include/storage/FileStorage.hpp
    include/core/MessageQueue.hpp
    include/core/ThreadPool.hpp
    include/core/NonCopyable.hpp
)

add_executable(MMOServer ${SOURCES} ${HEADERS})

if(WIN32)
    target_link_libraries(MMOServer ws2_32)
    target_compile_definitions(MMOServer PRIVATE _WIN32_WINNT=0x0601)
else()
    target_link_libraries(MMOServer Threads::Threads)
endif()

if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    target_compile_definitions(MMOServer PRIVATE DEBUG)
else()
    target_compile_definitions(MMOServer PRIVATE NDEBUG)
endif()
