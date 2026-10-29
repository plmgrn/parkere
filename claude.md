# Parkere – ohjeet Claude Codelle

## Projekti

Parkere on COMP.SE.110 Software Design -kurssin (Tampereen yliopisto, 2026–2027) ryhmätyö: karttasovellus, joka arvioi Tampereen keskustan pysäköintialueiden käyttöastetta yhdistämällä Tampereen pysäköintidataa (data.tampere.fi), Digitrafficin liikennedataa ja mahdollisesti Ilmatieteen laitoksen säädataa.

Tämän repositorion käyttäjä (Atte) vastaa käyttöliittymästä: sen suunnittelusta ja ensimmäisestä toteutuksesta. Datanhaku ja datan yhdistäminen ovat muiden ryhmäläisten vastuulla.

## Teknologiat

- C++17
- Qt 6.5 tai uudempi, Qt Quick (QML) käyttöliittymään
- CMake 3.21 tai uudempi
- Myöhemmin: Qt Location ja Qt Positioning (OSM-kartta)
- Kehitysympäristö: Windows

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

Qt:n asennuspolku vaihtelee koneittain. Jos polkua ei tiedetä, kysy käyttäjältä ennen kääntämistä.

```
cmake -B build -S src -DCMAKE_PREFIX_PATH=<Qt-asennuspolku, esim. C:/Qt/6.x.x/msvc2022_64>
cmake --build build
```

Muutosten jälkeen varmista, että projekti kääntyy. Pidä `README.md` ajan tasalla: kurssin assistentin täytyy pystyä asentamaan riippuvuudet, kääntämään ja ajamaan sovellus pelkän README:n perusteella.

## Aikataulu

- Välipalautus 6.11.2026: toimiva käyttöliittymä Mock-datalla (kartta, alueet, alueen valinta, tilanäyttö)
- Toteutusjärjestys: tyhjä ikkuna → OSM-kartta → datatyypit, rajapinta ja Mock → alueet kartalle → valinta ja tietopaneeli → tila- ja virhenäyttö → ajankohdan valinta
