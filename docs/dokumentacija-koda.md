# Dijagnostičar – dokumentacija koda

*Verzija 0.1.0 · Qt 6.12 · C++17 · QML*

Ovaj dokument opisuje arhitekturu, glavne klase i tok komunikacije aplikacije Dijagnostičar. Namijenjen je onima koji će aplikaciju razvijati dalje. Upute za korištenje su u dokumentu *Korisnički priručnik*.

---

## 1. Pregled

Dijagnostičar je Qt Quick (QML) aplikacija za Android. S automobilom razgovara preko ELM327 OBD-II adaptera. Logika je u C++, a sučelje u QML-u.

| Područje | Tehnologija |
|---|---|
| Jezik | C++17, QML |
| Okvir | Qt 6.12: Core, Gui, Qml, Quick, QuickControls2 (Material), Bluetooth, Network, opcionalno SerialPort i Test |
| Build | CMake ≥ 3.21 + Ninja, `qt_add_qml_module` |
| Platforme | Android (glavna); Linux desktop za razvoj i testove |
| Veza s adapterom | Bluetooth Classic (RFCOMM/SPP), Wi-Fi (TCP), USB serijski port (samo desktop), ugrađeni emulator |

**Imena u kodu.** Kod ne koristi „č“ u identifikatorima:

- CMake projekt i izvršna datoteka: `dijagnosticar`
- statička biblioteka: `dijagnosticar_core`
- QML modul: `Dijagnosticar`
- Android paket: `org.dijagnosticar.app`

Naziv aplikacije prikazan korisniku je „Dijagnostičar“. Tekstovi u sučelju su na hrvatskom, a komentari u kodu na engleskom.

## 2. Struktura direktorija

```
CMakeLists.txt          glavni build (core biblioteka, aplikacija, testovi)
CLAUDE.md               sažete upute za razvoj (build naredbe, arhitektura)
doc/                    ELM327 AT komande (referentni PDF)
docs/                   ova dokumentacija i korisnički priručnik
qml/                    QML stranice (modul Dijagnosticar)
src/
  transport/            Transport + Bluetooth/TCP/Serial/Emulator implementacije
  elm/                  Elm327 (red komandi), ElmJob (bazni posao), ObdMessages (parser)
  scan/                 EcuScanner, EcuInfo
  diag/                 DtcReader, Dtc (dekodiranje i opisi grešaka)
  live/                 LiveMonitor, Pids (tablica parametara)
  app/                  AppController (QML singleton), modeli, Android pomoćne funkcije
  main.cpp
tests/                  Qt Test testovi (rade s emulatorom)
```

## 3. Build i testovi

### 3.1 Što je potrebno

| Alat | Verzija | Napomena |
|---|---|---|
| Qt | 6.9 ili noviji (razvijeno i testirano s 6.12) | Qt Online Installer. Komponente: *Desktop* (gcc_64), *Android* (arm64-v8a, po želji armv7), *Qt Connectivity* (Bluetooth); opcionalno *Qt Serial Port* za USB adapter na desktopu |
| CMake + Ninja | CMake ≥ 3.21 | dolaze s Qt instalacijom (*Developer and Designer Tools*) ili iz paketa distribucije |
| C++ kompajler | GCC ili Clang s C++17 | za desktop build |
| Android SDK | platforma i build-tools | npr. preko Android Studija ili `sdkmanager` |
| Android NDK | 27.2.12479018 (r27c) | verzija koju preporučuje dokumentacija Qt-a za tvoju verziju Qt-a |
| JDK | 17 ili noviji | za Gradle (pakiranje APK-a); razvijeno s JDK 21 |

Naredbe u nastavku koriste ove varijable; prilagodi ih putanjama na svom računalu:

```sh
export QT=$HOME/Qt/6.12.0                      # instalacija Qt-a (verzija)
export ANDROID_SDK_ROOT=$HOME/Android/Sdk
export ANDROID_NDK_ROOT=$ANDROID_SDK_ROOT/ndk/27.2.12479018
export JAVA_HOME=$HOME/jdk-21.0.2              # JDK; ne mora biti u PATH-u sustava
export PATH=$JAVA_HOME/bin:$PATH
```

### 3.2 Desktop build i testovi

Desktop verzija služi za razvoj i testove. Ima demo način (emulator) i USB serijski port, pa auto nije potreban.

```sh
cmake -S . -B build/desktop -G Ninja \
  -DCMAKE_PREFIX_PATH=$QT/gcc_64 -DCMAKE_BUILD_TYPE=Debug
cmake --build build/desktop
ctest --test-dir build/desktop --output-on-failure   # svi testovi
build/desktop/tests/tst_dtc clearThenReread           # jedna testna funkcija
build/desktop/dijagnosticar                           # pokretanje aplikacije
```

### 3.3 Android APK (debug)

Debug APK je potpisan automatskim debug ključem i odmah se može instalirati na mobitel s uključenim *USB debuggingom*.

```sh
$QT/android_arm64_v8a/bin/qt-cmake -S . -B build/android-arm64-debug -G Ninja \
  -DCMAKE_BUILD_TYPE=Debug -DQT_HOST_PATH=$QT/gcc_64 \
  -DANDROID_SDK_ROOT=$ANDROID_SDK_ROOT -DANDROID_NDK_ROOT=$ANDROID_NDK_ROOT
cmake --build build/android-arm64-debug --target apk
adb install -r build/android-arm64-debug/android-build/build/outputs/apk/debug/android-build-debug.apk
```

Debug APK ima ~70 MB. Biblioteka same aplikacije u njemu ima ~18 MB, jer sadrži informacije za ispravljanje grešaka i putanje s računala na kojem je izgrađena. Za distribuciju koristi release build.

### 3.4 Android APK (release, potpisan)

Release build je optimiziran i ne sadrži putanje s računala; biblioteka aplikacije ima ~0,9 MB. Ukupni APK je i dalje ~69 MB, jer većinu čine Qt biblioteke. Release APK mora biti potpisan vlastitim ključem. Ključ (*keystore*) se izradi jednom i **čuva izvan repozitorija**. Tko ima ključ, može objavljivati nadogradnje aplikacije pod istim imenom.

```sh
# Jednom: izrada ključa (traži lozinku i podatke o vlasniku)
keytool -genkeypair -v -keystore ~/kljucevi/dijagnosticar.jks -alias dijagnosticar \
  -keyalg RSA -keysize 4096 -validity 10000

# Svaki release build
export QT_ANDROID_KEYSTORE_PATH=~/kljucevi/dijagnosticar.jks
export QT_ANDROID_KEYSTORE_ALIAS=dijagnosticar
export QT_ANDROID_KEYSTORE_STORE_PASS='lozinka'
export QT_ANDROID_KEYSTORE_KEY_PASS='lozinka'
$QT/android_arm64_v8a/bin/qt-cmake -S . -B build/android-arm64-release -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DQT_HOST_PATH=$QT/gcc_64 \
  -DANDROID_SDK_ROOT=$ANDROID_SDK_ROOT -DANDROID_NDK_ROOT=$ANDROID_NDK_ROOT \
  -DQT_ANDROID_SIGN_APK=ON
cmake --build build/android-arm64-release --target apk
# Rezultat:
#   build/android-arm64-release/android-build/build/outputs/apk/release/android-build-release-signed.apk
```

Gotov APK objavi kao prilog uz verziju (*GitHub Releases*), a ne u git repozitoriju. Verzija aplikacije se postavlja u `CMakeLists.txt`: `project(... VERSION x.y.z)` i `QT_ANDROID_VERSION_CODE`, koji se mora povećati sa svakim izdanjem.

### 3.5 Qt Creator

Umjesto naredbi može se koristiti Qt Creator: *File → Open File or Project* → `CMakeLists.txt`. Zatim odaberi kitove *Desktop Qt 6.x GCC* i *Android Qt 6.x arm64-v8a*. Putanje do SDK-a, NDK-a i JDK-a podešavaju se u *Preferences → Devices → Android*. Qt Creator stvara vlastite build direktorije (`build/Desktop_Qt_...` i slično).

### 3.6 Build direktorij i git

Sve što nastaje buildom nalazi se u `build/`: objektne datoteke, izvršne datoteke, generirani Gradle projekt i APK. Taj direktorij:

- **se može obrisati u bilo kojem trenutku** (`rm -rf build`). Sljedeći build ga stvara ponovo iz izvornog koda;
- **ne ide u git**: velik je, sadrži apsolutne putanje s računala na kojem je nastao i svatko ga izgradi sam;
- treba ga obrisati i nakon premještanja ili preimenovanja direktorija projekta, jer CMake pamti apsolutne putanje.

`.gitignore` iz gita isključuje `build/`, `release/` (mjesto za gotove APK-ove), `*.user` (postavke Qt Creatora) i `compile_commands.json`. Potonji je link koji editorima s clangd-om daje naredbe kompajliranja: `ln -sf build/desktop/compile_commands.json .`

U repozitorij idu samo izvorni kod i dokumentacija: `src/`, `qml/`, `tests/`, `docs/`, `CMakeLists.txt`, `CLAUDE.md` i `.gitignore`.

### 3.7 Android dozvole

Android dozvole (Bluetooth, lokacija do API 30, Internet) generiraju se automatski iz ovisnosti Qt modula. Projekt nema vlastiti `AndroidManifest.xml`.

### 3.8 PDF dokumentacija

Markdown izvori dokumentacije nalaze se u `docs/`. PDF se generira skriptom:

```sh
pip install markdown              # jednom
python3 docs/build_pdf.py         # oba dokumenta; treba Chromium, Chrome ili Brave
```

## 4. Arhitektura

Kod je podijeljen u tri sloja. Sve osim `src/app` i `qml` nalazi se u statičkoj biblioteci `dijagnosticar_core`. Na nju se povezuju i aplikacija i testovi, pa se logika komunikacije testira bez sučelja.

```
 ┌────────────────────────── QML (qml/*.qml) ──────────────────────────┐
 │  ConnectPage   ScanPage   LivePage   DtcPage   LogPage   Sparkline  │
 └──────────────────────────────┬──────────────────────────────────────┘
                                │ svojstva, signali, Q_INVOKABLE
 ┌──────────────────────────────┴──────────────────────────────────────┐
 │ src/app   AppController (singleton) · EcuListModel · LiveDataModel  │
 │           BondedDevices (JNI) · AndroidUtils (JNI)                  │
 └──────┬──────────────────────┬──────────────────────┬────────────────┘
        │ poslovi (ElmJob)     │                      │
 ┌──────┴───────┐ ┌────────────┴───┐ ┌────────────────┴──┐
 │ EcuScanner   │ │ DtcReader      │ │ LiveMonitor       │   src/scan, diag, live
 └──────┬───────┘ └────────┬───────┘ └────────┬──────────┘
        └──────────── ElmJob (koraci, initAdapter) ─────────  src/elm
                              │
                    Elm327 (red komandi, '>' prompt)          src/elm
                    ObdMessages (parser, ISO-TP)
                              │
                    Transport (bajtovi)                       src/transport
      Bluetooth · TCP · Serial · Emulator
```

**Ključno pravilo:** s adapterom u jednom trenutku razgovara samo jedan posao (`ElmJob`). `AppController::busy()` je istina dok bilo koji posao radi, a sučelje tada onemogućuje gumbe ostalih poslova.

## 5. Sloj transporta (`src/transport`)

`Transport` je apstraktna cijev za bajtove. Ne zna ništa o ELM327 protokolu.

```cpp
virtual void open();  virtual void close();
virtual void write(const QByteArray &);  virtual bool isOpen() const;
virtual QString description() const;
signals: opened(), closed(), dataReceived(QByteArray), errorOccurred(QString)
```

| Klasa | Opis |
|---|---|
| `BluetoothTransport` | `QBluetoothSocket`, RFCOMM, servis *SerialPort* UUID (SPP). Većina ELM327 kopija. |
| `TcpTransport` | `QTcpSocket` za Wi-Fi adaptere. Uključen `LowDelayOption` (bez Nagleovog algoritma). |
| `SerialTransport` | `QSerialPort`, samo desktop, iza makroa `DIJAGNOSTICAR_HAVE_SERIALPORT`. |
| `EmulatorTransport` | Simulirani ELM327 v1.5 i auto. Opisan u poglavlju 13. |

## 6. ELM327 sloj (`src/elm/Elm327`)

`Elm327` pretvara tok bajtova u parove komanda → odgovor:

- Komande čekaju u redu (`QQueue`) i šalju se jedna po jedna, s `\r` na kraju.
- Odgovor je sve do znaka `>` (prompt).
- Iz odgovora se uklanjaju jeka komande (ako je `ATE1`), `SEARCHING...`, `BUS INIT: ...OK` i neispisivi znakovi.
- `send(cmd, callback, timeoutMs)` poziva callback s `ElmResponse { command, lines, error }`.
- `Elm327::classifyError()` postavlja `error` kad se odgovor sastoji **samo** od poruka o grešci: `NO DATA`, `?`, `CAN ERROR`, `UNABLE TO CONNECT`, `BUS INIT: ...ERROR`, `STOPPED` itd. Ako je barem jedna linija podatak (npr. jedan ECU odgovorio, drugi nije), `error` ostaje prazan.

**Timeout i „drain“.** Ako `>` ne stigne na vrijeme, callback dobiva `error = "TIMEOUT"`. Prije sljedeće komande `Elm327` zatim još do 1 s čeka zakašnjeli odgovor (`kDrainMs`) i odbaci ga. Bez toga bi zakašnjeli odgovor bio pripisan sljedećoj komandi i svi odgovori bi se „pomaknuli“.

Signal `traffic(direction, text)` puni karticu Log (`TX` / `RX`).

## 7. Parsiranje odgovora (`src/elm/ObdMessages`)

Funkcije su čiste (bez stanja i I/O), pa ih je lako testirati. **Parser pretpostavlja `ATH1` (zaglavlja uključena) i `ATS1` (razmaci uključeni).** Te postavke uvijek šalje `ElmJob::initAdapter()`.

| Obitelj protokola (`ATDPN`) | Format linije | ID ECU-a |
|---|---|---|
| CAN 11-bit (6, 8) | `7E8 06 41 00 BE 3E A8 13` | prvi token (3 hex znaka) |
| CAN 29-bit (7, 9) | `18 DA F1 10 06 41 00 …` ili `18DAF110 …` | 4 bajta zaglavlja |
| J1850 (1, 2), ISO 9141 (3), KWP (4, 5) | `48 6B 10 41 00 BE 1F B8 10 AA` | 3. bajt (izvorna adresa); zadnji bajt je checksum i odbacuje se |

- `parseFrames()` vraća okvire (ID + bajtovi).
- `decodeMessages()` na CAN-u spaja **ISO-TP** okvire u poruke, posebno za svaki ID pošiljatelja:
    - jednostruki okvir `0x`,
    - prvi okvir `1x` s duljinom,
    - nastavni okviri `2x`,
    - okviri kontrole toka `3x` se preskaču.
- Pomoćne funkcije: `decodeVin()` (servis 09 PID 02), `decodeEcuName()` (09 PID 0A), `formatId()` (prikaz adrese), `familyFromDpn()` (obitelj protokola iz odgovora na `ATDPN`).

## 8. Bazni posao (`src/elm/ElmJob`)

Svaki razgovor s autom je podklasa klase `ElmJob`. Ona pruža:

- **izvršavanje koraka:** `run(QList<Step>, done)`, gdje je `Step = { command, timeoutMs, handler }`. Koraci se šalju redom, handler obrađuje odgovor, a nakon zadnjeg koraka poziva se `done`. Handler može prekinuti posao pozivom `fail()`.
- **upravljanje životnim ciklusom:**
    - `begin()` – početak posla,
    - `finish(success, message)` – završetak,
    - `cancel()` – uredno zaustavljanje: prije sljedećeg koraka poziva se virtualna `handleCancel()`,
    - `abort(reason)` – trenutni prekid, npr. kad se veza izgubi.
- **`initAdapter(done)`** – zajednička inicijalizacija:

| Korak | Svrha |
|---|---|
| `ATZ` (5 s) | reset adaptera; iz odgovora se čita verzija (npr. `ELM327 v1.5`) |
| `ATE0 ATL0 ATS1 ATH1 ATAT1 ATSP0` | bez jeke i novih redova, s razmacima i zaglavljima, adaptivni timeout, automatski izbor protokola |
| `ATI`, `ATRV` | verzija (ako je `ATZ` nije dao) i napon akumulatora |
| `0100` (20 s) | prvi OBD upit, pokreće traženje protokola; svi OBD ECU-ovi odgovore |
| `ATDPN`, `ATDP` | broj i naziv pronađenog protokola → `m_family` |

**Svaki posao počinje punim `initAdapter()`.** Zato nijedan posao ne ovisi o stanju u kojem je prethodni, možda prekinuti, posao ostavio adapter.

Signali: `statusChanged`, `progressChanged`, `adapterInfoChanged`, `finished(success, message)`.

## 9. Pronalazak ECU-ova (`src/scan/EcuScanner`)

1. `initAdapter()`.
2. Svaki ECU koji je odgovorio na `0100` s `41 00 …` je OBD ECU. Broje se podržani PID-ovi 01–20.
3. Funkcionalni upiti `0902` (VIN) i `090A` (naziv ECU-a); odgovori se razvrstavaju po ID-u pošiljatelja.
4. **Dubinski sken** (opcionalan, samo CAN):
    - **11-bit:** zahtjevi na adrese 700–7FF, ili 600–7FF s proširenim rasponom. Prijemni filtar `ATCF`/`ATCM` je `700`/`700`, odnosno `600`/`600`.
    - **29-bit:** zahtjevi na `18DAxxF1`, uz `ATCP 18` i filtar `ATCF 18DAF100` / `ATCM 1FFFFF00`.
    - Fiksni timeout `ATAT0` + `ATST 19` (100 ms).
    - Za svaku adresu šalje se `ATSH <adresa>` i zatim `1001` (UDS DiagnosticSessionControl, default session).
    - ECU je pronađen ako odgovori pozitivno (`50 01 …`) ili negativno (`7F 10 xx`). KWP2000 ECU-ovi odbijaju UDS podfunkciju s `7F 10 12`, ali time potvrđuju da postoje.
    - Preskaču se adrese koje su već poznate kao adrese odgovora nekog ECU-a.
5. **Vraćanje postavki adaptera** (`ATCRA`, `ATAR`, `ATST 32`, `ATAT1`, `ATSH 7DF`). Izvodi se i nakon prekida skena (`handleCancel()`).

Rezultat je `EcuList` (`src/scan/EcuInfo.h`). `addressHint()` daje opis prema standardnim adresama: 7E8 motor, 7E9 mjenjač; SAE J2178 rasponi za K-line.

> Na stvarnom autu (Peugeot 407 2.0 HDi, jeftin ELM327 v1.5) isti ECU je odgovarao na svaku ispitanu adresu. To upućuje na to da adapter ignorira `ATSH`, pa dubinski sken s takvim adapterima nije pouzdan.

## 10. Greške (`src/diag`)

**`DtcReader`** šalje funkcionalne upite, pa odgovaraju svi OBD ECU-ovi:

| Servis | Odgovor | Sadržaj |
|---|---|---|
| `0101` | `41 01 A B C D` | `A & 0x80` = lampica (MIL), `A & 0x7F` = broj potvrđenih grešaka |
| `03` | `43 …` | zapisane greške |
| `07` | `47 …` | greške na čekanju |
| `0A` | `4A …` | trajne greške (šalje se samo na CAN-u) |
| `04` | `44` / `7F 04 NRC` | brisanje; nakon uspjeha se odmah ponovno čitaju greške |

Negativni odgovori na brisanje prevode se u poruke. Primjer: NRC `0x22` (uvjeti nisu ispunjeni) znači da je motor vjerojatno upaljen.

**`Dtc`** (prostor imena `dtc`):

- `decode(a, b)`: gornja dva bita bajta `a` daju slovo (P/C/B/U), sljedeća dva bita prvu znamenku, a ostatak heksadekadske znamenke. Primjer: `04 01` → `P0401`, `C1 00` → `U0100`.
- `parseResponse()`:
    - na **CAN-u** je prvi bajt iza SID-a broj kodova;
    - na **K-line/J1850** svaka poruka ima točno tri mjesta za kodove, a prazna su `00 00`.
- `isManufacturerSpecific()`: P1xxx, P30–P33, te C/B/U s drugom znamenkom 1 ili 2.
- `description()`: hrvatski opisi **samo za generičke SAE J2012 kodove**. Kodovi proizvođača nemaju opis i aplikacija to tako i prikazuje. Opis se ne izmišlja.

## 11. Praćenje uživo (`src/live`)

**`Pids`** je tablica parametara servisa 01 (`PidDef`):

- broj PID-a i broj bajtova odgovora,
- hrvatski naziv, jedinica, broj decimala,
- raspon za traku u sučelju,
- funkcija dekodiranja (formula prema SAE J1979).

Primjeri formula:

| PID | Parametar | Formula |
|---|---|---|
| `0C` | okretaji | `(256·A + B) / 4` |
| `05` | rashladna tekućina | `A − 40` °C |
| `0B` | tlak usisa (MAP) | `A` kPa |
| `10` | MAF | `(256·A + B) / 100` g/s |
| `23` | tlak goriva u rampi | `10·(256·A + B)` kPa, prikaz u barima |
| `42` | napon ECU-a | `(256·A + B) / 1000` V |

Pseudo-PID `kAdapterVoltage` (0x100) čita napon komandom `ATRV`, a ne iz auta. `decodeSupported(base, bitmap)` pretvara bitmapu podržanih PID-ova u popis.

**`LiveMonitor`**:

1. `initAdapter()`, zatim izbor **ciljnog ECU-a**: onaj s najviše podržanih PID-ova u odgovoru na `0100` (obično motor).
2. Otkrivanje podržanih PID-ova: `0120`, `0140`, … sve dok prethodna bitmapa ima postavljen zadnji bit („sljedeći raspon postoji“). Nepoznati PID-ovi se samo prebrojavaju (`unknownSupportedCount`).
3. `ATAT2` (agresivniji adaptivni timeout, od verzije v1.2) – to je najveće ubrzanje.
4. Beskonačna petlja: odabrani PID-ovi čitaju se redom (`setSelection()` se može mijenjati u hodu). Koristi se samo odgovor ciljnog ECU-a. Brzina u Hz računa se svake sekunde.
5. `cancel()` uredno završava posao, i to se računa kao uspjeh. Nakon 20 uzastopnih timeouta posao završava s greškom.

Na stvarnom autu (Bluetooth, jeftin ELM327) izmjereno je oko **7,8 Hz** ukupno. Moguće ubrzanje: više PID-ova u jednom zahtjevu (na CAN-u do 6). To još nije napravljeno.

## 12. Aplikacijski sloj (`src/app`) i QML

**`AppController`** je QML singleton (`import Dijagnosticar`). Posjeduje `Transport`, `Elm327`, sva tri posla, Bluetooth pretragu, model Loga i modele podataka.

| Svojstva | Namjena |
|---|---|
| `connectionState`, `connectionDescription`, `statusText` | stanje veze i tekst u gornjoj traci |
| `bluetoothDevices`, `discovering`, `serialSupported`, `serialPorts` | kartica Veza |
| `busy`, `scanning`, `dtcBusy`, `liveRunning`, `progress` | stanje poslova |
| `elmVersion`, `protocolName`, `voltage`, `vin` | podaci o adapteru i vozilu (iz zadnjeg pokrenutog posla) |
| `ecuModel` | `EcuListModel` – rezultati skena |
| `dtcResults`, `dtcHasResults` | rezultati grešaka kao `QVariantList` (ECU → popis kodova) |
| `liveModel`, `livePolling`, `liveRate`, `liveTarget`, `liveUnknownCount` | praćenje uživo |
| `logModel` | `QStringListModel`, najviše 2000 redova |

Metode (`Q_INVOKABLE`):

- spajanje: `connectBluetooth`, `connectWifi`, `connectSerial`, `connectDemo`, `disconnectAdapter`;
- poslovi: `startScan`, `cancelScan`, `readDtcs`, `clearDtcs`, `startLive`, `stopLive`, `setLiveSelected`;
- ostalo: `refreshBluetoothDevices`, `refreshSerialPorts`, `clearLog`.

Ostali dijelovi:

- **`LiveDataModel`** – jedan red po podržanom parametru: vrijednost, min/max, povijest od 120 očitanja za graf, odabir. Odabir se sprema u `QSettings` (`live/selection`).
- **Dozvole:** prije Bluetooth pretrage i spajanja traži se `QBluetoothPermission` (Qt permission API).
- **`BondedDevices.cpp`** (JNI): `BluetoothAdapter.getBondedDevices()`. Qt-ova pretraga ne prikazuje već uparene uređaje, a ELM327 je najčešće uparen u postavkama.
- **`AndroidUtils.cpp`** (JNI): `FLAG_KEEP_SCREEN_ON` dok traje praćenje uživo.

**QML** (`qml/`):

- `Main.qml`: `ApplicationWindow` s gornjom trakom statusa (`ToolBar`), `StackLayout` za stranice i `TabBar` na dnu.
- Stranice: `ConnectPage`, `ScanPage`, `LivePage` (pločice i `Sparkline` graf na `Canvas`), `DtcPage` (s dijalogom potvrde brisanja), `LogPage`.

Napomene o sučelju:

- Android 15+ crta aplikaciju od ruba do ruba ekrana. `ToolBar` sam poštuje `SafeArea`, a `TabBar` je dobio `bottomPadding: SafeArea.margins.bottom`.
- Širina Material `Dialog`-a ne smije ovisiti o širini stranice, jer to pri pokretanju izaziva binding loop. Zato je širina fiksna (320).
- Dijalog ima vlastite gumbe, jer `standardButtons` prikazuju neprevedene „Yes“/„Cancel“.
- U offscreen snimkama (`QT_QPA_PLATFORM=offscreen`) Material istaknuti gumbi nemaju pozadinu. To je artefakt iscrtavanja, ne greška u aplikaciji.

## 13. Emulator (`EmulatorTransport`)

Simulira ELM327 v1.5 na CAN 11-bit/500k:

| ECU (zahtjev → odgovor) | Ponašanje |
|---|---|
| `7E0 → 7E8` motor | OBD; VIN `VF1EMUL4T0R000001`, naziv `ECM-EngineControl`. Zapisane greške P0401, P2002, P1351; na čekanju P0087; trajna P0401. Dizelski PID-ovi s vrijednostima koje se mijenjaju u vremenu. |
| `7E1 → 7E9` mjenjač | OBD; zapisana greška U0100 |
| `713/714/715 → 77D/77E/77F` | samo UDS (`50 01 …`) |
| `760 → 768` | UDS negativno (`7F 10 22`) |
| `6A8 → 688` | KWP u PSA stilu (`7F 10 12`), nalazi ga samo prošireni raspon |

Emulator podržava jeku, zaglavlja, razmake, `ATSH`, CAN filtar (`ATCF`/`ATCM`), ISO-TP višeokvirne odgovore i `SEARCHING...` kod prvog upita. Servis `04` briše zapisane greške i greške na čekanju; trajne ostaju, kao na pravom autu. Bitmape podržanih PID-ova izračunavaju se iz popisa `pids` svakog simuliranog ECU-a.

**Svaku novu komandu koju neki posao šalje treba podržati i emulator.** Na njemu rade i testovi i demo način u aplikaciji.

## 14. Testovi (`tests/`)

| Test | Pokriva |
|---|---|
| `tst_obdmessages` | `familyFromDpn`, parsiranje CAN 11/29 i J1850 formata, ISO-TP (i isprepleteni odgovori dva ECU-a), VIN preko K-line, `classifyError` |
| `tst_ecuscanner` | OBD sken, dubinski sken, prošireni raspon (PSA modul), prekid uz vraćanje postavki, adapter bez veze |
| `tst_dtc` | dekodiranje kodova, CAN i K-line formati, kodovi proizvođača, čitanje i brisanje na emulatoru |
| `tst_live` | formule PID-ova, bitmape, otkrivanje rasponova, izbor ciljnog ECU-a, čitanje vrijednosti, zaustavljanje |

Testovi koriste emulator s kašnjenjem 0 ms i rade bez ekrana i Bluetootha (`QT_QPA_PLATFORM=offscreen`).

## 15. Česta proširenja

- **Novi parametar uživo:**
    1. dodaj red u `pids::table()` (`src/live/Pids.cpp`);
    2. dodaj vrijednost u `EmulatorTransport::pidValue()` i PID u popis `pids` motora;
    3. po potrebi proširi test u `tst_live`.
- **Novi opis greške:** dodaj u tablicu u `dtc::description()`. Samo provjerena generička značenja.
- **Novi posao** (npr. freeze frame):
    1. napiši podklasu `ElmJob` koja u `start()` poziva `begin()` i `initAdapter()`;
    2. u `AppController` je spoji s `connectJob()`, dodaj je u `busy()` i u `dropTransport()` (prekid);
    3. dodaj QML stranicu u `qt_add_qml_module` i u `Main.qml`.
- **Nova komanda adaptera:** provjeri u `doc/ELM327_AT_Commands.pdf` od koje je verzije podržana. Kopije koje se predstavljaju kao v1.5 često nemaju komande uvedene nakon v1.4.

## 16. Poznata ograničenja

- OBD-II servisi dopiru samo do modula vezanih uz emisije. ABS, airbag i BSI traže protokol proizvođača; za PSA je to KWP2000 s nedokumentiranim identifikatorima i, vjerojatno, CAN na OBD pinovima 3/8.
- Jeftini adapteri mogu ignorirati `ATSH`. Tada dubinski sken nije pouzdan, a izravno adresiranje ECU-a ne radi.
- Dubinski sken postoji samo za CAN, ne za K-line/J1850.
- Praćenje uživo čita jedan PID po zahtjevu (nema višestrukih PID zahtjeva).
- Freeze frame (servis 02) i monitori spremnosti (01 01 bajtovi B–D) se ne prikazuju.
