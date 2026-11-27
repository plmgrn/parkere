#pragma once

/**
 * @file ICitySelector.h
 * @brief Declares the city-selection contract shared by the Controller and backend.
 */

/** @brief Cities supported by the parking API. */
enum class City {
    Helsinki,
    Tampere
};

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
     * @param city The city to select.
     */
    virtual void setCity(City city) = 0;
};
