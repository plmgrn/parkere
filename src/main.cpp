#include <iostream>
#include <json.hpp> // https://github.com/nlohmann/json
#include "api/api_utility.hpp" 

using nlohmann::json;

const APIUtility::HTTPClientParams DIGITRAFFIC_PARAMS(
    "https://tie.digitraffic.fi",
    {{"Digitraffic-User", "parkere"}, {"Accept-Encoding", "gzip"}}
);

int main() {
    auto cli = APIUtility::create_http_client(DIGITRAFFIC_PARAMS);
    auto res = cli.Get("/api/info/v1/update-times");
    if (APIUtility::is_valid_response(res)) {
        std::cout << "request success" << std::endl;
        std::cout << json::parse(res->body)["dataUpdatedTime"] << std::endl;
    } else {
        std::cout << "request failed" << std::endl;
    }
    return 0;
}