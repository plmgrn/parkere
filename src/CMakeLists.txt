
add_subdirectory(domain)

option(PARKERE_BUILD_MATH "Build the optional parkere_math component" ON)

if(PARKERE_BUILD_MATH)
    add_subdirectory(math)
endif()
