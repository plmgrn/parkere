#ifndef EXTERNAL_API_H
#define EXTERNAL_API_H
#define CPPHTTPLIB_ZLIB_SUPPORT // must be defined before httplib include
#include "httplib.h"

class DigitrafficAPI
{
private:
    const std::string DIGITRAFFIC_URL = "https://tie.digitraffic.fi";
    httplib::Client client;

    DigitrafficAPI(): client(DIGITRAFFIC_URL) {};
public:
    static DigitrafficAPI& instance();
    void test();
    // TODO: add methods to fetch data from API endpoints as needed
};

// TODO: add more API wrapper singletons as needed
// TODO: create some http request wrapper class with libcurl or some shit or try cpp-httplib

#endif