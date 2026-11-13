#ifndef EXTERNAL_API_H
#define EXTERNAL_API_H

#define CPPHTTPLIB_ZLIB_SUPPORT // must be defined before httplib include

#include "httplib.h"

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