#include <iostream>
#include <json.hpp>
#include "external_api.hpp"


using nlohmann::json;

DigitrafficAPI::DigitrafficAPI()
{
    client = httplib::Client(BASE_URL);
    client.set_default_headers(DEFAULT_HEADERS);
}

void DigitrafficAPI::test()
{
    client.set_default_headers(DEFAULT_HEADERS);
    auto res = client.Get("/api/info/v1/update-times");
    json j = json::parse(res->body);
    std::cout << res->body << std::endl;
    std::cout << j["dataUpdatedTime"] << std::endl;
}


TrafficlightsAPI::TrafficlightsAPI()
{
    client = httplib::Client(BASE_URL);
    client.set_default_headers(DEFAULT_HEADERS);
}
