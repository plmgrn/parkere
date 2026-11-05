#include "datatypes.hpp"

class DataSource
{
public:
    DataSource();
    ~DataSource();

    virtual ParkereData get_data();
};
