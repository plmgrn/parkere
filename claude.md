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

- **ParkereAPI** on backendin facade, jonka kautta UI käyttää dataa.
- ParkereAPI:n takana on **DataSource**-rajapinta (Strategy-pattern) ja sen konkreettiset toteutukset ulkoisille rajapinnoille.
- UI ei koskaan käytä DataSource-luokkia suoraan.
- Nimi "DataSource" on varattu backendille. Älä käytä sitä UI:n luokkien nimissä.

### UI: MVC

UI noudattaa Model-View-Controller-patternia. Käytä näitä nimityksiä johdonmukaisesti (Model, View, Controller), älä sekoita niitä muihin termeihin kuten ViewModel tai Presenter.

```
src/
├── CMakeLists.txt
├── main.cpp                  kokoaa ja kytkee osat yhteen
├── model/                    Model: datatyypit, rajapinta ja UI:n tila
├── controller/               Controller: käyttäjän toimintojen käsittely
├── view/                     View: QML-tiedostot
└── data/                     backend (muiden ryhmäläisten vastuulla)
```

### UI:n ja backendin välinen rajapinta

**Tila: suunniteltu, ei vielä sovittu ryhmän kanssa.** Älä tee tähän muutoksia kysymättä, koska rajapinta koskee koko ryhmää.

- `IParkereAPI.h` – abstrakti rajapinta ParkereAPI:lle. Oikea ParkereAPI ja `MockParkereAPI` toteuttavat sen. Controller riippuu vain tästä rajapinnasta.
- Suunnitellut metodit:
  - `parkingAreas()` – kaikki pysäköintialueet
  - `trafficStations(time)` – liikenteen mittauspisteet ja niiden liikennemäärät
  - `estimateFor(areaId, time)` – käyttöastearvio, `std::optional`
  - `dailyProfile(areaId, date)` – päivän tuntikohtainen käyttöaste, liikenne ja sade kaaviota varten
  - `requestUpdate()` – käynnistää datan haun
  - `addUpdateListener(listener)` – Observer: kuuntelija saa `DataStatus`-arvon, kun haku valmistuu tai epäonnistuu
- Jos ParkereAPI:n lopullinen rajapinta ei sovi UI:lle suoraan, väliin tehdään proxy (suunnitteludokumentin luku 5.1). Päätös on vielä auki.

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
- `MockParkereAPI` – testidata, toteuttaa `IParkereAPI`n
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
- `StatusBanner.qml` – lataus ja virheet
- `OccupancyStyle.qml` (singleton) – värit ja tekstit tasoille ("LIKELY FREE", "FILLING UP", "LIKELY FULL")

### Riippuvuussäännöt

- View saa kutsua Controllerin `Q_INVOKABLE`-metodeja ja lukea Modelien ominaisuuksia ja signaaleja.
- Controller saa päivittää Modeleita ja käyttää `IParkereAPI`-rajapintaa.
- Model ei saa riippua Controllerista eikä View'stä.
- Kukaan ei saa riippua View'stä.
- `ParkingTypes.h` ja `IParkereAPI.h` pysyvät Qt-vapaina (`std::`-tyypit).
- UI-koodi ei saa viitata suoraan konkreettiseen ParkereAPI-luokkaan, DataSource-luokkiin eikä muihin `src/data/`-kansion luokkiin. Ainoa poikkeus on `main.cpp`, jossa toteutus valitaan ja kytketään.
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
- **Älä muokkaa `src/data/`-kansiota** kysymättä ensin. Se on muiden ryhmäläisten vastuulla.
- **Älä muuta `IParkereAPI.h`:n tai `ParkingTypes.h`:n rajapintaa** kysymättä ensin. Se koskee koko ryhmää.
- **Älä commitoi, pushaa tai luo tageja** ilman erillistä pyyntöä. Kehityshaara on `userInterface`. Tagi `midterm-submission` luodaan vain käyttäjän pyynnöstä.
- Älä ylikirjoita olemassa olevia tiedostoja kysymättä.

## Kääntäminen ja ajaminen

Käännetään aina repositorion juuresta: juuren `CMakeLists.txt` ohjaa `src/`-kansioon (`add_subdirectory(src)`), ja sama tapa on README:ssä. Ohjelma syntyy polkuun `build/src/parkere.exe`.

Qt:n asennuspolku vaihtelee koneittain. Käyttöliittymää kehittäneen ja testanneen kehittäjän koneella:

- Qt-kitti: `C:/Qt/6.11.3/mingw_64`
- Kääntäjä: `C:/Qt/Tools/mingw1310_64/bin`
- CMake: `C:/Qt/Tools/CMake_64/bin`
- Ninja: `C:/Qt/Tools/Ninja`

Jos polut eivät löydy, kysy käyttäjältä ennen kääntämistä. Työkalut eivät ole Windowsin PATHissa, joten lisää ne komennon alkuun. Älä käytä muita PATHista löytyviä kääntäjiä (esim. winlibs MinGW), koska ne eivät vastaa Qt-kittiä.

Bash-työkalulla:

```sh
export PATH="/c/Qt/6.11.3/mingw_64/bin:/c/Qt/Tools/mingw1310_64/bin:/c/Qt/Tools/CMake_64/bin:/c/Qt/Tools/Ninja:$PATH"
cmake -B build -G Ninja -DCMAKE_PREFIX_PATH=C:/Qt/6.11.3/mingw_64
cmake --build build
./build/src/parkere.exe
```

Jos `build/` on konfiguroitu eri lähdekansiolla (esim. `-S src`) tai eri generaattorilla, poista se ja konfiguroi uudelleen.

Ajonaikainen tarkistus:

- Sovellus on `WIN32_EXECUTABLE`, joten lokit näkyvät vain ympäristömuuttujalla `QT_FORCE_STDERR_LOGGING=1`. Ohjaa stderr tiedostoon ja etsi QML-virheet sieltä.
- Älä simuloi hiiren tai näppäimistön syötettä ikkunaan. Windows ei välttämättä nosta sovellusta etualalle, jolloin syöte menee käyttäjän muihin ikkunoihin. Pyydä käyttäjää kokeilemaan interaktiot (zoomaus, panorointi, klikkaukset) itse.

Muutosten jälkeen varmista, että projekti kääntyy. Pidä `README.md` ajan tasalla: kurssin assistentin täytyy pystyä asentamaan riippuvuudet, kääntämään ja ajamaan sovellus pelkän README:n perusteella.

## Aikataulu

### Välipalautus 6.11.2026

Toimiva käyttöliittymä, dataa ei tarvitse vielä näkyä: 

1. OSM-kartta Tampereen keskustaan
2. `ParkingTypes.h`, `IParkereAPI.h`
3. `ParkingAreaListModel` ja alueet kartalle polygoneina käyttöasteen värillä
4. `SelectionModel`, `MapController` ja `AreaDetailsPanel` (alueen valinta)
5. `StatusModel` ja `StatusBanner`
6. `ControlBar` ja ajankohdan vaihto

### Välipalautuksen jälkeen

Suunniteltu, mutta ei toteuteta ennen välipalautusta ellei erikseen pyydetä:

- `ParkingAreaFilterModel`, `FilterPanel.qml`, `ParkingAreaList.qml`
- `TrafficStationListModel`, `TrafficLayer.qml`, `MapLayersModel`
- `OccupancyChart.qml` (Qt Graphs)
- `MockParkereAPI`n korvaaminen oikealla ParkereAPI:lla
