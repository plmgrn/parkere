#include <utility>

#include "http_utility.hpp"

namespace parkere::http
{

HTTPClientParams::HTTPClientParams(std::string base_url, httplib::Headers default_headers)
    : base_url(std::move(base_url)),
      default_headers(std::move(default_headers))
{
}

httplib::Client create_http_client(HTTPClientParams params)
{
    httplib::Client client(params.base_url);
    client.set_default_headers(std::move(params.default_headers));
    return client;
}

bool is_valid_response(const httplib::Result& response)
{
    return response && response->status >= 200 && response->status < 300;
}

}