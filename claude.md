# Parkere – ohjeet Claude Codelle

## Projekti

Parkere on COMP.SE.110 Software Design -kurssin (Tampereen yliopisto, 2026–2027) ryhmätyö: karttasovellus, joka arvioi Tampereen keskustan pysäköintialueiden käyttöastetta yhdistämällä Tampereen pysäköintidataa (data.tampere.fi), Digitrafficin liikennedataa ja mahdollisesti Ilmatieteen laitoksen säädataa.

Tämän repositorion käyttäjä (UI-kehittäjä) vastaa käyttöliittymästä: sen suunnittelusta ja ensimmäisestä toteutuksesta. Datanhaku ja datan yhdistäminen (backend) ovat muiden ryhmäläisten vastuulla.

Suunnitteludokumentti on `docs/design-document.md`. Lue sieltä luvut 2 (prototyyppi ja näkymät), 3 (käyttötapaus ja data) ja 5 (arkkitehtuuri), kun tarvitset taustaa, mutta älä muokkaa sitä.

## Teknologiat

- C++20 (pakollinen: math-kirjasto käyttää mm. `std::span`, `<numbers>` ja `std::chrono`-kalenterityyppejä, eikä käänny C++17:llä; CMake asettaa `CMAKE_CXX_STANDARD 20`)
- Qt 6.5 tai uudempi, Qt Quick (QML) käyttöliittymään
- CMake 3.21 tai uudempi
- Qt Location ja Qt Positioning (OSM-kartta, `MapView` + `osm`-plugin)
- Myöhemmin: Qt Graphs tietopaneelin kaavioon (asennettava MaintenanceToolilla ennen käyttöä)
- Kehitysympäristö: Windows, Qt 6.11.3 MinGW 64-bit, Ninja

## Arkkitehtuuri

### Backend (muiden vastuulla, suunnitteludokumentin luku 5.1)

- **ParkereAPI** on backendin facade, jonka kautta UI käyttää dataa. Toteutus: `parkere::backend::ParkereAPI` (`src/backend/api/parkere_api.hpp`), joka toteuttaa UI:n `IParkereAPI`n.
- ParkereAPI:n takana on **DataSource**-rajapinta (Strategy-pattern) ja sen konkreettiset toteutukset ulkoisille rajapinnoille. Koodissa rooli on jaettu porteiksi (`src/backend/ports/`, esim. `IPolygonSource`, `IFlowSource`, `ISensorCatalog`, `IHttpClient`) ja adaptereiksi (`src/backend/adapters/`: Tampereen WFS, Digitraffic, Nager.Date).
- Laskenta: `OccupancyEstimationService` (`src/backend/app/`) ajaa math-kirjaston moottoria (`src/math/`) ja tallentaa tulokset `InMemoryEstimateHistory`yn (`src/backend/history/`), josta ParkereAPI vastaa UI:n kyselyihin.
- HTTPS-kirjasto (cpp-httplib) ja nlohmann/json ovat `src/api/`-kansiossa (`parkere_api`-kirjasto, tarvitsee OpenSSL:n ja zlibin).
- UI ei koskaan käytä DataSource-, portti- tai adapteriluokkia suoraan.
- Nimi "DataSource" on varattu backendille. Älä käytä sitä UI:n luokkien nimissä.

### UI: MVC

UI noudattaa Model-View-Controller-patternia. Käytä näitä nimityksiä johdonmukaisesti (Model, View, Controller), älä sekoita niitä muihin termeihin kuten ViewModel tai Presenter.

```
src/
├── CMakeLists.txt
├── main.cpp                  kokoaa ja kytkee osat yhteen (UI + oikea backend)
├── model/                    Model: datatyypit, rajapinta ja UI:n tila
├── controller/               Controller: käyttäjän toimintojen käsittely
├── view/                     View: QML-tiedostot
├── domain/                   UI:n, backendin ja math-kirjaston jakamat tyypit (GeoPoint, ParkingPolygon)
├── api/                      HTTP- ja JSON-kirjastot (muiden ryhmäläisten vastuulla)
├── backend/                  ParkereAPI, portit, adapterit, laskentapalvelu (muiden vastuulla)
└── math/                     estimointikirjasto (muiden vastuulla, valinnainen: PARKERE_BUILD_MATH)
tests/                        backendin ja math-kirjaston GoogleTest-testit (PARKERE_BUILD_TESTS)
```

Juuren `data/`-kansio on skriptien tuottamaa, gitignoroitua dataa, ei lähdekoodia.

### UI:n ja backendin välinen rajapinta

**Tila: käytössä.** Backendin `ParkereAPI` toteuttaa rajapinnan sellaisenaan (backendin otsikossa: "existing UI-facing contract, DO NOT modify"), eikä proxyä tarvittu. Älä tee tähän muutoksia kysymättä, koska rajapinta koskee koko ryhmää.

- `IParkereAPI.h` – abstrakti rajapinta ParkereAPI:lle. Oikea ParkereAPI ja `MockParkereAPI` toteuttavat sen. Controller riippuu vain tästä rajapinnasta.
- Metodit:
  - `parkingAreas()` – kaikki pysäköintialueet
  - `trafficStations(time)` – liikenteen mittauspisteet ja niiden liikennemäärät
  - `estimateFor(areaId, time)` – käyttöastearvio, `std::optional`
  - `dailyProfile(areaId, date)` – päivän tuntikohtainen käyttöaste, liikenne ja sade kaaviota varten
  - `requestUpdate()` – käynnistää datan haun
  - `addUpdateListener(listener)` – Observer: kuuntelija saa `DataStatus`-arvon, kun haku valmistuu tai epäonnistuu

Oikean ParkereAPI:n käyttäytyminen, joka vaikuttaa UI:hin:

- `requestUpdate()` ajaa haun omassa `std::thread`issä ja kutsuu kuuntelijat siinä säikeessä, vaikka `IParkereAPI.h`:n kommentti lupaa UI-säikeen. `MapController` siirtää käsittelyn UI-säikeeseen (`QMetaObject::invokeMethod` + `Qt::QueuedConnection`), joten tätä ei saa poistaa.
- Ensimmäinen `requestUpdate()` hakee alueet ja mittauspisteet. `parkingAreas()` on tyhjä ennen sitä.
- Jokainen `requestUpdate()` laskee yhden viiden minuutin jakson: viimeisimmän päättyneen. Ajastettua päivitystä ei ole, eikä tulevaisuutta ennusteta.
- `estimateFor(areaId, time)` palauttaa arvion vain, jos historiassa on jakso, joka sisältää täsmälleen hetken `time`. Muuten tulos on `std::nullopt`, ja alue näkyy tasolla Unknown.
- `parkingAreas()`: `name` on alueen id, `zone` on tyhjä ja `paymentType` on aina `Paid`. `capacity` puuttuu niiltä alueilta, joilla WFS:n `paikkamaara` puuttuu, eikä niille synny pistemäärää.
- `dailyProfile()` rajaa vuorokauden UTC-aikana, ja `precipitation` on aina 0.

### Datatyypit (`ParkingTypes.h`)

Qt-vapaat, `std::`-tyypit. Lopulliset kentät sovitaan backendin kanssa. Osa tyypeistä tulee UI:n ja math-kirjaston jakamasta `src/domain/`-kansiosta (`ParkingTypes.h` sisällyttää `domain/parking/parking_polygon.hpp`:n).

- `TimePoint` – `std::chrono::system_clock::time_point`
- `parkere::geo::GeoPoint` (`domain/geo/geo_point.hpp`) – `lon`, `lat`. **Aina WGS84** (EPSG:4326). Lähdedata on EPSG:3878:ssa, mutta muunnos on backendin vastuulla.
- `parkere::parking::ParkingPolygon` (`domain/parking/parking_polygon.hpp`) – `id`, `centroid` (`GeoPoint`), `capacity` (`std::optional<double>`), `facilities` (`std::vector<FacilityRef>`, alueen pysäköintitalot), `vertices` (`std::vector<GeoPoint>`)
- `parkere::parking::FacilityRef` (`domain/parking/facility_ref.hpp`) – `name`, `capacity` (`std::optional<double>`)
- `PaymentType` – `Paid`, `ParkingDisc`
- `ParkingArea` – `name`, `zone` (maksuvyöhyke), `paymentType`, `polygon` (`ParkingPolygon`). Alueen tunniste, kapasiteetti ja geometria ovat `polygon`-kentässä (`polygon.id`, `polygon.capacity`, `polygon.centroid`, `polygon.vertices`).
- `TrafficStation` – `id`, `name`, `position` (`GeoPoint`), `volume` (ajon./h)
- `OccupancyLevel` – `Unknown`, `LikelyFree`, `FillingUp`, `LikelyFull`
- `OccupancyEstimate` – `areaId`, `score` (0–100), `level`, `time`
- `HourlyProfilePoint` – `hour` (0–23, paikallista aikaa), `occupancyScore` (0–100), `trafficVolume` (ajon./h), `precipitation` (mm/h)
- `DailyProfile` – `areaId`, `hours` (`std::vector<HourlyProfilePoint>`)
- `DataStatus` – `ok`, `message`

### Suunnitellut komponentit

**Model (`src/model/`)**
- `ParkingTypes.h` – jaetut datatyypit
- `IParkereAPI.h` – rajapinta backendiin
- `MockParkereAPI` – testidata, toteuttaa `IParkereAPI`n. Käännetään edelleen, mutta `main.cpp` käyttää oikeaa ParkereAPI:a.
- `ParkingAreaListModel` – `QAbstractListModel`, kaikki alueet arvioineen
- `ParkingAreaFilterModel` – `QSortFilterProxyModel` `ParkingAreaListModel`in päällä: suodatus nimellä, maksuvyöhykkeellä ja maksutavalla. Sekä kartta että lista käyttävät tätä.
- `TrafficStationListModel` – `QAbstractListModel`, liikenteen mittauspisteet
- `SelectionModel` – valittu alue, valittu ajankohta ja valitun alueen päivän profiili
- `MapLayersModel` – kerrosten näkyvyys (liikennekerros päälle/pois)
- `StatusModel` – lataus- ja virhetila

**Controller (`src/controller/`)**
- `MapController` – käsittelee käyttäjän toiminnot (alueen valinta, ajankohdan vaihto, suodatus, kerrosten näkyvyys, päivitys) ja päivittää Modeleita `IParkereAPI`n pohjalta

**View (`src/view/`)**
- `Main.qml` – pääikkuna ja asettelu
- `ParkingMap.qml` – OSM-kartta, alueet `MapPolygon`eina käyttöasteen värillä
- `TrafficLayer.qml` – liikenteen mittauspisteet kartalla
- `AreaDetailsPanel.qml` – valitun alueen tiedot
- `OccupancyChart.qml` – käyttöaste päivän mittaan, liikenne ja sade (Qt Graphs)
- `ParkingAreaList.qml` – suodatettu lista alueista
- `FilterPanel.qml` – hakukenttä ja suodattimet
- `ControlBar.qml` – ajankohdan valinta, päivitys, kerrosten näkyvyys
- `StatusBanner.qml` – lataus ja virheet (ei vielä omana tiedostonaan: tilarivi on toistaiseksi `Main.qml`:ssä)
- `OccupancyStyle.qml` (singleton, toteutettu) – värit ja tekstit tasoille (`color(level)`, `text(level)`; "NO ESTIMATE", "LIKELY FREE", "FILLING UP", "LIKELY FULL"). Taso on `ParkingAreaListModel`in `level`-rooli (0 = Unknown … 3 = LikelyFull).
  - Singleton on merkitty `src/CMakeLists.txt`:ssä `QT_QML_SINGLETON_TYPE TRUE` -ominaisuudella.
  - Käyttävä QML-tiedosto tarvitsee rivin `import Parkere`: tiedostot ovat `view/`-alikansiossa, eikä singleton näy niille implisiittisen importin kautta.
  - Älä kopioi tasojen värejä tai tekstejä muihin tiedostoihin.

### Riippuvuussäännöt

- View saa kutsua Controllerin `Q_INVOKABLE`-metodeja ja lukea Modelien ominaisuuksia ja signaaleja.
- Controller saa päivittää Modeleita ja käyttää `IParkereAPI`-rajapintaa.
- Model ei saa riippua Controllerista eikä View'stä.
- Kukaan ei saa riippua View'stä.
- `ParkingTypes.h` ja `IParkereAPI.h` pysyvät Qt-vapaina (`std::`-tyypit).
- UI-koodi (`model/`, `controller/`, `view/`) ei saa viitata suoraan konkreettiseen ParkereAPI-luokkaan eikä muihin `src/backend/`-, `src/api/`- tai `src/math/`-kansion luokkiin. Ainoa poikkeus on `main.cpp`, jossa toteutus valitaan ja kytketään. Jaettuja `src/domain/`-tyyppejä saa käyttää.
- Muotoilu (värit, tekstit käyttöastetasoille) kuuluu View'lle, `OccupancyStyle.qml`-tiedostoon.

## Koodikäytännöt

- Luokkien nimet PascalCase, tiedosto nimetään luokan mukaan (`MapController.h`, `MapController.cpp`)
- Jäsenmuuttujat päättyvät alaviivaan (`api_`)
- Tunnisteet ja kommentit englanniksi
- Header guardeina `#pragma once`
- Uudet C++- ja QML-tiedostot lisätään `src/CMakeLists.txt`-tiedostoon
- Pidä muutokset pieninä ja yhteen asiaan rajattuina

## Rajoitukset

- **Älä muokkaa `docs/`-kansiota**, erityisesti `docs/design-document.md`. Kurssi edellyttää, että suunnitteludokumentti kirjoitetaan ilman generatiivista tekoälyä.
- **Älä muokkaa `src/backend/`-, `src/api/`-, `src/math/`- tai `tests/`-kansiota** kysymättä ensin. Ne ovat muiden ryhmäläisten vastuulla. Sama koskee `main.cpp`:n backendin kytkentäosaa ja `src/domain/`-tyyppejä, joita math-kirjasto käyttää.
- **Älä muuta `IParkereAPI.h`:n tai `ParkingTypes.h`:n rajapintaa** kysymättä ensin. Se koskee koko ryhmää, ja backend toteuttaa sen.
- **Älä commitoi, pushaa tai luo tageja** ilman erillistä pyyntöä. Ryhmän yhteinen haara on `develop`, ja UI:lla on oma haara `userInterface`. Tagi `midterm-submission` on jo luotu.
- Älä ylikirjoita olemassa olevia tiedostoja kysymättä.

## Kääntäminen ja ajaminen

Käännetään aina repositorion juuresta: juuren `CMakeLists.txt` ohjaa `src/`-kansioon (`add_subdirectory(src)`). Build tarvitsee OpenSSL:n ja zlibin (`src/api/CMakeLists.txt`: `find_package(OpenSSL REQUIRED)`, `find_package(ZLIB REQUIRED)`).

README:n virallinen tapa on vcpkg ja preset `basic-release`. Se vaatii, että `third_party/vcpkg` on kloonattu ja `QT_DIR` asetettu, ja ohjelma syntyy polkuun `build/basic-release/src/parkere.exe`. Käyttöliittymän kehittäjän koneella vcpkg:tä ei ole asennettu. Siellä käytetään Qt Creatorin buildia `build/Desktop_Qt_6_11_3_MinGW_64_bit_Debug`, joka on konfiguroitu msys2:n OpenSSL:llä ja zlibillä (`C:/msys64/ucrt64`). Vanha `build/`-juurikonfiguraatio on vanhentunut: siinä ei ole OpenSSL:ää, joten älä käytä sitä.

Kehittäjän koneen polut:

- Qt-kitti: `C:/Qt/6.11.3/mingw_64`
- Kääntäjä: `C:/Qt/Tools/mingw1310_64/bin`
- CMake: `C:/Qt/Tools/CMake_64/bin`
- Ninja: `C:/Qt/Tools/Ninja`
- OpenSSL ja zlib: `C:/msys64/ucrt64`. zlib linkitetään dynaamisesti, joten `zlib1.dll` tarvitaan ajossa PATHista.

Jos polut eivät löydy, kysy käyttäjältä ennen kääntämistä. Työkalut eivät ole Windowsin PATHissa, joten lisää ne komennon alkuun. Älä käytä muita PATHista löytyviä kääntäjiä (esim. winlibs MinGW tai msys2:n gcc), koska ne eivät vastaa Qt-kittiä. msys2:sta käytetään vain OpenSSL:ää ja zlibiä.

Bash-työkalulla (kehittäjän kone, Qt Creatorin konfiguroima build):

```sh
export PATH="/c/Qt/6.11.3/mingw_64/bin:/c/Qt/Tools/mingw1310_64/bin:/c/Qt/Tools/CMake_64/bin:/c/Qt/Tools/Ninja:$PATH"
cmake --build build/Desktop_Qt_6_11_3_MinGW_64_bit_Debug

# Ajo: zlib1.dll löytyy msys2:sta
export PATH="$PATH:/c/msys64/ucrt64/bin"
QT_FORCE_STDERR_LOGGING=1 ./build/Desktop_Qt_6_11_3_MinGW_64_bit_Debug/src/parkere.exe 2> <scratchpad>/run.log
```

Pysäytä ajo komennolla `taskkill //F //IM parkere.exe`. Jos buildikansio puuttuu, kysy käyttäjältä, konfiguroidaanko se Qt Creatorilla vai README:n vcpkg-ohjeella.

Ajonaikainen tarkistus:

- Sovellus on `WIN32_EXECUTABLE`, joten lokit näkyvät vain ympäristömuuttujalla `QT_FORCE_STDERR_LOGGING=1`. Ohjaa stderr tiedostoon ja etsi QML-virheet (`TypeError`, `ReferenceError`, `is not defined`) sieltä.
- Sovellus hakee käynnistyessään dataa verkosta (Tampereen WFS, Digitraffic, Nager.Date), joten anna sen käydä noin 30–40 sekuntia ennen lokin tarkistamista.
- FilterPanelin varoitus "The current style does not support customization" on tunnettu, eikä se ole virhe.
- Älä simuloi hiiren tai näppäimistön syötettä ikkunaan. Windows ei välttämättä nosta sovellusta etualalle, jolloin syöte menee käyttäjän muihin ikkunoihin. Pyydä käyttäjää kokeilemaan interaktiot (zoomaus, panorointi, klikkaukset) itse.

Muutosten jälkeen varmista, että projekti kääntyy. Pidä `README.md` ajan tasalla: kurssin assistentin täytyy pystyä asentamaan riippuvuudet, kääntämään ja ajamaan sovellus pelkän README:n perusteella.

## Aikataulu

### Välipalautus 6.11.2026 (palautettu, tagi `midterm-submission`)

Toimiva käyttöliittymä, dataa ei tarvitse vielä näkyä:

1. OSM-kartta Tampereen keskustaan
2. `ParkingTypes.h`, `IParkereAPI.h`
3. `ParkingAreaListModel` ja alueet kartalle polygoneina käyttöasteen värillä
4. `SelectionModel`, `MapController` ja `AreaDetailsPanel` (alueen valinta)
5. `StatusModel` ja `StatusBanner`
6. `ControlBar` ja ajankohdan vaihto

### Välipalautuksen jälkeen

Tehty:

- `MockParkereAPI`n korvaaminen oikealla ParkereAPI:lla (backendin commit `027a94f`)
- `OccupancyStyle.qml`-singleton

Suunniteltu, ei vielä toteutettu:

- `ParkingAreaFilterModel` ja suodatus. `FilterPanel.qml` ja `ParkingAreaList.qml` ovat olemassa, mutta suodatus ei vielä toimi.
- `TrafficStationListModel`, `TrafficLayer.qml`, `MapLayersModel`
- `OccupancyChart.qml` (Qt Graphs) `dailyProfile()`-datalla
- `StatusBanner.qml` omaksi tiedostokseen

### Tunnetut avoimet asiat (sovittava ryhmän kanssa)

- **Arviot eivät näy.** `MapController::start()` valitsee tasatunnin (esim. 14:00), mutta historiassa on vain Refresh-painalluksilla lasketut viiden minuutin jaksot. Siksi `estimateFor` palauttaa `nullopt`, ja kaikki alueet näkyvät "NO ESTIMATE" -tilassa. Ratkaisu vaatii rajapinnan merkityksen sopimista: joko `estimateFor` palauttaa viimeisimmän arvion annetulta ajalta tai sitä ennen, tai UI kysyy hetkeä "nyt".
- Backendissä ei ole ajastettua päivitystä eikä ennustetta, joten ajankohdan valinta (`ControlBar`) lupaa enemmän kuin data tarjoaa.
- Laskenta alkaa joka käynnistyksellä nollasta, koska perustaulukko on tyhjä.
- Alueiden nimet ja maksuvyöhykkeet puuttuvat backendin datasta.
