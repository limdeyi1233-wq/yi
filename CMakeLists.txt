cmake_minimum_required(VERSION 3.22)
project(BedrockToolboxNative LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(MOD_ID "bedrock_toolbox_native" CACHE STRING "Mod ID")
set(MOD_NAME "Bedrock Toolbox Native" CACHE STRING "Mod display name")
set(MOD_AUTHOR "Custom" CACHE STRING "Mod author")
set(MOD_VERSION "0.2.0" CACHE STRING "Mod version")
set(MOD_LIBRARY_NAME "bedrock_toolbox_native" CACHE STRING "Output .so library name")
set(MOD_MINECRAFT_VERSIONS "[\"1.21.130.*\"]" CACHE STRING "Supported MC versions JSON array")

include(FetchContent)
FetchContent_Declare(
    preloader_android
    GIT_REPOSITORY https://github.com/LiteLDev/preloader-android.git
    GIT_TAG 0.2.2
)
FetchContent_MakeAvailable(preloader_android)

add_library(${MOD_LIBRARY_NAME} SHARED
    src/main.cpp
    src/mod/Config.cpp
    src/mod/MyMod.cpp
    src/mod/MenuBridge.cpp
    src/mod/RuntimeProbe.cpp
    src/features/Zoom.cpp
    src/features/Freecam.cpp
    src/features/ElytraSwap.cpp
)

target_include_directories(${MOD_LIBRARY_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(${MOD_LIBRARY_NAME} PRIVATE
preloader
nlohmann_json::nlohmann_json
    Boost::pfr
    magic_enum::magic_enum
    log
)

configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/manifest.json.in
    ${CMAKE_CURRENT_BINARY_DIR}/manifest.json
    @ONLY
)

set(LEVIPACK_DIR ${CMAKE_CURRENT_BINARY_DIR}/levipack_staging)
set(LEVIPACK_MOD_DIR ${LEVIPACK_DIR}/${MOD_ID})
set(LEVIPACK_FILE ${CMAKE_CURRENT_BINARY_DIR}/${MOD_LIBRARY_NAME}-${MOD_VERSION}-${ANDROID_ABI}.levipack)

add_custom_target(levi_package
    DEPENDS ${MOD_LIBRARY_NAME}
    COMMAND ${CMAKE_COMMAND} -E rm -rf ${LEVIPACK_DIR}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${LEVIPACK_MOD_DIR}
    COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_BINARY_DIR}/manifest.json ${LEVIPACK_MOD_DIR}/manifest.json
    COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:${MOD_LIBRARY_NAME}> ${LEVIPACK_MOD_DIR}/$<TARGET_FILE_NAME:${MOD_LIBRARY_NAME}>
    COMMAND ${CMAKE_COMMAND} -E chdir ${LEVIPACK_DIR} ${CMAKE_COMMAND} -E tar cf ${LEVIPACK_FILE} --format=zip .
    COMMENT "Packaging ${LEVIPACK_FILE}"
)
