#ifndef EXTERNAL_API_H
#define EXTERNAL_API_H

#define CPPHTTPLIB_ZLIB_SUPPORT // must be defined before httplib include
#include "httplib.h"

class DigitrafficAPI
{
private:
    const std::string BASE_URL = "https://tie.digitraffic.fi";
    const httplib::Headers DEFAULT_HEADERS = {
        {"Digitraffic-User", "parkere"},
        {"Accept-Encoding", "gzip"}
    };

    httplib::Client client = httplib::Client("");
public:
    DigitrafficAPI();
    void test();
};


class TrafficlightsAPI
{
private:
    const std::string BASE_URL = "https://tie.digitraffic.fi";
    const httplib::Headers DEFAULT_HEADERS = {
        {"User-Agent", "parkere"}
    };

    httplib::Client client = httplib::Client("");
public:
    TrafficlightsAPI();
};

#endif