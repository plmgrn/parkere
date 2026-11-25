#pragma once

#include <string>

class ICitySelector {
public:
    virtual ~ICitySelector() = default;
    virtual void setCity(const std::string& city) = 0;
};
