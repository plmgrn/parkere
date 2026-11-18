#pragma once

#include <map>
#include <string>

#include "backend/common/existing_types.hpp"

namespace parkere::backend {

using HeaderMap = std::map<std::string, std::string>;

/**
 * @brief Minimal HTTP GET abstraction.
 *
 * Adapters depend on this instead of Qt or libcurl, so they can be tested
 * with canned responses and the transport can be swapped freely.
 */
class IHttpClient {
public:
    virtual ~IHttpClient() = default;

    /**
     * @brief Performs a blocking GET request.
     * @param url full URL including the query string
     * @param headers extra request headers, e.g. "Digitraffic-User"
     * @return response body on HTTP 2xx, an Error otherwise (transport failure or bad status)
     */
    virtual Result<std::string> get(const std::string& url, const HeaderMap& headers = {}) = 0;
};

} // namespace parkere::backend
