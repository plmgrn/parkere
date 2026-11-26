/**
 * @file api_utility.hpp
 * @brief HTTP client helpers for API integrations.
 */

#ifndef EXTERNAL_API_H
#define EXTERNAL_API_H

//#define CPPHTTPLIB_MBEDTLS_SUPPORT // these are also supported?
//#define CPPHTTPLIB_WOLFSSL_SUPPORT

#include "httplib.h" // https://github.com/yhirose/cpp-httplib/tree/master

namespace APIUtility {

/**
 * @brief Configuration used to create an HTTP client.
 */
struct HTTPClientParams
{
    std::string base_url;
    httplib::Headers default_headers;
    // TODO: more if needed
    /**
     * @brief Constructs HTTP client configuration.
     * @param base_url Base URL used by the client.
     * @param default_headers Headers applied to client requests.
     */
    HTTPClientParams(
        std::string base_url,
        httplib::Headers default_headers
    );
};

/**
 * @brief Creates a client configured with the supplied base URL and headers.
 * @param params HTTP client configuration.
 * @return The configured HTTP client.
 */
httplib::Client create_http_client(HTTPClientParams params);

/**
 * @brief Checks whether an HTTP response has a successful status.
 * @param response Result returned by cpp-httplib.
 * @return True when a response exists and its status is in the 2xx range.
 */
bool is_valid_response(const httplib::Result& response);

}

#endif