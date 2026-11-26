# Common types

This header-only module contains types shared by the math and backend
components:

- `Error` and `Result<T>` for success and failure values
- unit wrappers for vehicle counts, traffic rates, distances, and angles

Link the `parkere_common` CMake target to receive the `src/` include path and
C++20 requirement.
