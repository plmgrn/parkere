#include <iostream>
#include "api/external_api.hpp"

int main() {
    DigitrafficAPI api;
    api.test();
    std::cout << "traffic project\n";
    return 0;
}