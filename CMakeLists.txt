cmake_minimum_required(VERSION 3.16)
project(traffic_project LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)

file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS
    "src/*.cpp"
    "src/api/*.cpp"
)

add_executable(app ${SOURCES})
target_include_directories(app PRIVATE "src/api/")

set(OPENSSL_USE_STATIC_LIBS TRUE)
find_package(OpenSSL REQUIRED)
find_package(ZLIB REQUIRED)

target_link_libraries(app -lws2_32 OpenSSL::Crypto OpenSSL::SSL ZLIB::ZLIB)
target_compile_options(app PRIVATE -DCPPHTTPLIB_OPENSSL_SUPPORT)