# Parkere – ohjeet Claude Codelle

## Projekti

Parkere on COMP.SE.110 Software Design -kurssin (Tampereen yliopisto, 2026–2027) ryhmätyö: karttasovellus, joka arvioi Tampereen keskustan pysäköintialueiden käyttöastetta yhdistämällä Tampereen pysäköintidataa (data.tampere.fi), Digitrafficin liikennedataa ja mahdollisesti Ilmatieteen laitoksen säädataa.

Tämän repositorion käyttäjä (Atte) vastaa käyttöliittymästä: sen suunnittelusta ja ensimmäisestä toteutuksesta. Datanhaku ja datan yhdistäminen ovat muiden ryhmäläisten vastuulla.

## Teknologiat

- C++17
- Qt 6.5 tai uudempi, Qt Quick (QML) käyttöliittymään
- CMake 3.21 tai uudempi
- Qt Location ja Qt Positioning (OSM-kartta, `MapView` + `osm`-plugin)
- Kehitysympäristö: Windows, Qt 6.11.3 MinGW 64-bit, Ninja

## Arkkitehtuuri: MVC

Sovellus noudattaa Model-View-Controller-patternia. Käytä näitä nimityksiä johdonmukaisesti (Model, View, Controller), älä sekoita niitä muihin termeihin kuten ViewModel tai Presenter.

```
src/
├── CMakeLists.txt
├── main.cpp                  kokoaa ja kytkee osat yhteen
├── model/                    Model: datatyypit, rajapinta ja UI:n tila
├── controller/               Controller: käyttäjän toimintojen käsittely
├── view/                     View: QML-tiedostot
└── data/                     datapuoli (muiden ryhmäläisten vastuulla)
```

### Suunnitellut komponentit

**Model (`src/model/`)**
- `ParkingTypes.h` – jaetut datatyypit (`ParkingArea`, `OccupancyEstimate`, `OccupancyLevel`, `DataStatus`). Ei Qt-riippuvuutta.
- `IParkingDataSource.h` – rajapinta datapuolen ja UI:n välillä. Ei Qt-riippuvuutta.
- `MockParkingDataSource` – testidata, toteuttaa `IParkingDataSource`n
- `ParkingAreaListModel` – `QAbstractListModel`, alueet kartalle
- `SelectionModel` – valittu alue ja ajankohta
- `StatusModel` – lataus- ja virhetila

**Controller (`src/controller/`)**
- `MapController` – käsittelee käyttäjän toiminnot ja päivittää Modeleita datalähteen pohjalta

**View (`src/view/`)**
- `Main.qml`, `ParkingMap.qml`, `AreaDetailsPanel.qml`, `ControlBar.qml`, `StatusBanner.qml`, `OccupancyStyle.qml` (singleton)

### Riippuvuussäännöt

- View saa kutsua Controllerin `Q_INVOKABLE`-metodeja ja lukea Modelien ominaisuuksia ja signaaleja.
- Controller saa päivittää Modeleita ja käyttää `IParkingDataSource`-rajapintaa.
- Model ei saa riippua Controllerista eikä View'stä.
- Kukaan ei saa riippua View'stä.
- `ParkingTypes.h` ja `IParkingDataSource.h` pysyvät Qt-vapaina (`std::`-tyypit).
- UI-koodi ei saa viitata suoraan `src/data/`-kansion luokkiin, vaan vain `IParkingDataSource`-rajapintaan.
- Muotoilu (värit, tekstit käyttöastetasoille) kuuluu View'lle, `OccupancyStyle.qml`-tiedostoon.

## Koodikäytännöt

- Luokkien nimet PascalCase, tiedosto nimetään luokan mukaan (`MapController.h`, `MapController.cpp`)
- Jäsenmuuttujat päättyvät alaviivaan (`dataSource_`)
- Tunnisteet ja kommentit englanniksi
- Header guardeina `#pragma once`
- Uudet C++- ja QML-tiedostot lisätään `src/CMakeLists.txt`-tiedostoon
- Pidä muutokset pieninä ja yhteen asiaan rajattuina

## Rajoitukset

- **Älä muokkaa `docs/`-kansiota**, erityisesti `docs/design-document.md`. Kurssi edellyttää, että suunnitteludokumentti kirjoitetaan ilman generatiivista tekoälyä.
- **Älä muokkaa `src/data/`-kansiota** kysymättä ensin. Se on muiden ryhmäläisten vastuulla.
- **Älä commitoi, pushaa tai luo tageja** ilman erillistä pyyntöä. Kehityshaara on `userInterface`. Tagi `midterm-submission` luodaan vain käyttäjän pyynnöstä.
- Älä ylikirjoita olemassa olevia tiedostoja kysymättä.

## Kääntäminen ja ajaminen

Käännetään aina repositorion juuresta: juuren `CMakeLists.txt` ohjaa `src/`-kansioon (`add_subdirectory(src)`), ja sama tapa on README:ssä. Ohjelma syntyy polkuun `build/src/parkere.exe`.

Qt:n asennuspolku vaihtelee koneittain. Atten koneella:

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

- Välipalautus 6.11.2026: toimiva käyttöliittymä Mock-datalla (kartta, alueet, alueen valinta, tilanäyttö)
- Toteutusjärjestys: tyhjä ikkuna → OSM-kartta → datatyypit, rajapinta ja Mock → alueet kartalle → valinta ja tietopaneeli → tila- ja virhenäyttö → ajankohdan valinta
