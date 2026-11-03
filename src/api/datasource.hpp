#include "datatypes.hpp"
#include <memory>

class Datasource
{
public:
    Datasource();
    ~Datasource();

    std::unique_ptr<ParkereData> get_data();
};
