#include <iostream>
#include "external_api.hpp"

namespace APIUtility
{

HTTPClientParams::HTTPClientParams(std::string base_url, httplib::Headers default_headers)
{
    this->base_url = base_url;
    this->default_headers = default_headers;
}

httplib::Client create_http_client(HTTPClientParams params)
{
    httplib::Client client(params.base_url);
    client.set_default_headers(params.default_headers);
    return client;
}

bool is_valid_response(const httplib::Result& response)
{
    return (response && response->status == 200);
}

}