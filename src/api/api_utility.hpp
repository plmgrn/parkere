#ifndef EXTERNAL_API_H
#define EXTERNAL_API_H

#define CPPHTTPLIB_ZLIB_SUPPORT // must be defined before httplib include
//#define CPPHTTPLIB_MBEDTLS_SUPPORT // these are also supported?
//#define CPPHTTPLIB_WOLFSSL_SUPPORT

#include "httplib.h" // https://github.com/yhirose/cpp-httplib/tree/master

namespace APIUtility {

struct HTTPClientParams
{
    std::string base_url;
    httplib::Headers default_headers;
    // TODO: more if needed
    HTTPClientParams(
        std::string base_url,
        httplib::Headers default_headers
    );
};

httplib::Client create_http_client(HTTPClientParams params);
bool is_valid_response(const httplib::Result& response);

}

#endif