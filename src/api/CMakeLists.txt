# need a static OpenSSL so the binary runs without OpenSSL DLLs on other machines
option(PARKERE_STATIC_OPENSSL "Link OpenSSL statically" ON)
if(PARKERE_STATIC_OPENSSL)
    # must be set before find_package(OpenSSL)
    set(OPENSSL_USE_STATIC_LIBS TRUE)
endif()

# httplib needs these two for HTTPS and gzip responses
find_package(OpenSSL REQUIRED)
find_package(ZLIB REQUIRED)

# collect the api sources, CONFIGURE_DEPENDS re-globs when files are added
file(GLOB API_SOURCES CONFIGURE_DEPENDS "*.cpp")

add_library(parkere_api STATIC ${API_SOURCES})

# consumers include "httplib.h" directly, so the include dir is public
target_include_directories(parkere_api PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")

target_link_libraries(parkere_api PUBLIC OpenSSL::SSL OpenSSL::Crypto ZLIB::ZLIB)

# PUBLIC so every translation unit including httplib.h sees the same macros (avoids ODR issues)
target_compile_definitions(parkere_api PUBLIC
    CPPHTTPLIB_OPENSSL_SUPPORT
    CPPHTTPLIB_ZLIB_SUPPORT
)

if(WIN32)
    # need Windows 10 API level for httplib
    target_compile_definitions(parkere_api PUBLIC _WIN32_WINNT=0x0A00)
    # sockets and system certificate store access
    target_link_libraries(parkere_api PUBLIC ws2_32 crypt32)
endif()