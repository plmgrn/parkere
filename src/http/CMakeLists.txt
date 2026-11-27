# need a static OpenSSL so the binary runs without OpenSSL DLLs on other machines
option(PARKERE_STATIC_OPENSSL "Link OpenSSL statically" ON)
if(PARKERE_STATIC_OPENSSL)
    # must be set before find_package(OpenSSL)
    set(OPENSSL_USE_STATIC_LIBS TRUE)
endif()

# httplib needs these two for HTTPS and gzip responses
find_package(OpenSSL REQUIRED)
find_package(ZLIB REQUIRED)

# Collect the HTTP helper sources and re-glob when files are added.
file(GLOB HTTP_SOURCES CONFIGURE_DEPENDS "*.cpp")

add_library(parkere_http STATIC ${HTTP_SOURCES})

# consumers include "httplib.h" directly, so the include dir is public
target_include_directories(parkere_http PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(parkere_http PRIVATE parkere_build_options)

target_link_libraries(parkere_http PUBLIC
    parkere_vendor_headers
    OpenSSL::SSL
    OpenSSL::Crypto
    ZLIB::ZLIB
)

# PUBLIC so every translation unit including httplib.h sees the same macros (avoids ODR issues)
target_compile_definitions(parkere_http PUBLIC
    CPPHTTPLIB_OPENSSL_SUPPORT
    CPPHTTPLIB_ZLIB_SUPPORT
)

if(WIN32)
    # need Windows 10 API level for httplib
    target_compile_definitions(parkere_http PUBLIC _WIN32_WINNT=0x0A00)
    # sockets and system certificate store access
    target_link_libraries(parkere_http PUBLIC ws2_32 crypt32)
endif()