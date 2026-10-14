# parkere
Estimate and display availability of parking spaces around Tampere (and other?)

Name comes from **Park + Tampere** and **"Park 'ere"**

## Getting started CPP
for getting the project up and running

### Requirements 
* cmake
* C++ 17 

### build + run cpp dummy
```sh
cmake -B build
cmake --build build
build\Debug\app.exe
```

## Python API check
* needs requests (can use pip for installing)
    ```pip install requests```
* run script:
    ```python scripts/check_apis.py```

## TODO
- [ ] Need to decide on what map base to use
    - [ ] And how to tie it with rest of the app
- [ ] Check API functionality
- [ ] Think about how to form the estimation of available parking spaces
- [ ] Decide the UI framework
- [ ] Figure out what should be used for HTTP requests
    * curl/libcurl is the first obvious choice
    * Possibility of different platforms? -> Needs multitarget installation scripts



### Possible API Data sources
* https://www.digitraffic.fi/en/road-traffic/lam/
* https://tie.digitraffic.fi/swagger/#/
* https://www.digitraffic.fi/en/api-status/
* https://data.tampere.fi/data/fi/dataset/tampereen-keskustan-maksulliset-pysakointialueet