#pragma once

/**
 * @file httplib_http_client.hpp
 * @brief Declares an HTTPS IHttpClient implementation using cpp-httplib.
 */

#include <cstddef>
#include <optional>
#include <string>

// httplib triggers -Wconversion-null on MinGW (NULL passed to a HANDLE-typed
// parameter); suppress it locally so real warnings in our code stay visible
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wconversion-null"
#endif

#include "httplib.h"

#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

#include "backend/ports/i_http_client.hpp"

namespace parkere::backend {

/**
 * @brief IHttpClient implementation on top of cpp-httplib (HTTPS only).
 *
 * Calls are synchronous, so callers must not invoke get() from the GUI thread
 * for anything that can take long.
 */
class HttplibHttpClient final : public IHttpClient {
public:
    /**
     * @brief Performs an HTTPS GET.
     * @param url     absolute https:// URL
     * @param headers extra request headers
     * @return response body for 2xx answers, otherwise an Error describing the failure
     */
    Result<std::string> get(const std::string& url, const HeaderMap& headers = {}) override {
        //need the host and path separately because httplib::Client takes them apart
        const auto parts = splitHttpsUrl(url);
        if (!parts) {
            return Error{Error::Code::InvalidArgument, "Unsupported or malformed HTTPS URL: " + url};
        }

        httplib::Client client("https://" + parts->authority);
        client.set_connection_timeout(kConnectTimeoutSeconds); //fail fast when the host is unreachable
        client.set_read_timeout(kReadTimeoutSeconds);          //upper bound for slow responses

        //httplib uses a multimap, so copy our header map into it
        httplib::Headers requestHeaders;
        for (const auto& [name, value] : headers) {
            requestHeaders.emplace(name, value);
        }

        const httplib::Result response = client.Get(parts->path, requestHeaders);
        if (!response) {
            return Error{Error::Code::MissingData,
                         "HTTPS GET failed for " + url + ": " + httplib::to_string(response.error())};
        }
        if (response->status < 200 || response->status >= 300) {
            return Error{Error::Code::MissingData,
                         "HTTPS GET returned status " + std::to_string(response->status) + " for " + url};
        }
        return response->body;
    }

private:
    static constexpr int kConnectTimeoutSeconds = 5;
    static constexpr int kReadTimeoutSeconds = 15;

    /**
     * @brief Host and path components extracted from a URL.
     */
    struct UrlParts {
        std::string authority;
        std::string path;
    };

    /**
     * @brief Splits an HTTPS URL into authority and path.
     * @param url Absolute URL to split.
     * @return The parts, or empty when the scheme is not HTTPS or there is no host.
     */
    static std::optional<UrlParts> splitHttpsUrl(const std::string& url) {
        const std::size_t schemeEnd = url.find("://");
        if (schemeEnd == std::string::npos || url.compare(0, schemeEnd, "https") != 0) {
            return std::nullopt;
        }

        //authority runs from after "://" to the first '/', or to the end when there is no path
        const std::size_t authorityStart = schemeEnd + 3;
        const std::size_t pathStart = url.find('/', authorityStart);
        const std::size_t authorityLength =
            pathStart == std::string::npos ? std::string::npos : pathStart - authorityStart;

        UrlParts parts;
        parts.authority = url.substr(authorityStart, authorityLength);
        if (parts.authority.empty()) {
            return std::nullopt;
        }
        parts.path = pathStart == std::string::npos ? "/" : url.substr(pathStart); //bare host means root
        return parts;
    }
};

} // namespace parkere::backend
