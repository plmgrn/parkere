#include "external_api.hpp"
#include <iostream>

DigitrafficAPI& DigitrafficAPI::instance() {
    static DigitrafficAPI obj;
    return obj;
}

void DigitrafficAPI::test()
{
    client.set_default_headers(
        httplib::Headers{
            {"Digitraffic-User", "parkere/0.1"},
            {"Accept", "application/json;charset=UTF-8"},
        }
    );
    auto res = client.Get("/api/maintenance/v1/tracking/tasks");
    std::cout << res->body << std::endl;
}
