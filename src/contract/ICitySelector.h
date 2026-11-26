#pragma once

/**
 * @file ICitySelector.h
 * @brief Declares the city-selection contract shared by the Controller and backend.
 */

#include <string>

/**
 * @brief Selects which city's data the backend provides.
 */
class ICitySelector {
public:
    ICitySelector() = default;
    ICitySelector(const ICitySelector&) = default;
    ICitySelector& operator=(const ICitySelector&) = default;
    ICitySelector(ICitySelector&&) = default;
    ICitySelector& operator=(ICitySelector&&) = default;

    /**
     * @brief Destroys the city selector.
     */
    virtual ~ICitySelector() = default;

    /**
     * @brief Selects a city.
     * @param city The city name.
     */
    virtual void setCity(const std::string& city) = 0;
};
