# Dijagnostičar – korisnički priručnik

*Verzija aplikacije 0.1.0*

Dijagnostičar je Android aplikacija za dijagnostiku automobila preko OBD-II utičnice i ELM327 adaptera. Aplikacija:

- pronalazi upravljačke jedinice (ECU-ove) u autu,
- čita i briše greške (DTC kodove),
- prikazuje parametre motora uživo: okretaje, opterećenje, temperature, tlakove i drugo.

Sve funkcije koriste standardni OBD-II protokol. On je obavezan za benzinske aute od 2001. i dizelaše od 2004. godine (EU, „EOBD“).

---

## 1. Što je potrebno

| Potrebno | Napomena |
|---|---|
| Android mobitel | Android 9 ili noviji |
| ELM327 adapter | Bluetooth (najčešći) ili Wi-Fi. Jeftine kopije uglavnom rade, ali su sporije. |
| Auto s OBD-II utičnicom | Utičnica je obično ispod upravljača, iznad papučica ili iza poklopca. |

## 2. Instalacija

Aplikacija se instalira iz APK datoteke:

1. Na mobitelu u postavkama dopusti instalaciju aplikacija iz nepoznatih izvora za aplikaciju kojom otvaraš APK (npr. upravitelj datoteka).
2. Otvori `dijagnosticar.apk` i potvrdi instalaciju.

Kako se aplikacija gradi iz izvornog koda, opisano je u dokumentu *Dijagnostičar – dokumentacija koda*, poglavlje 3.

Kod prvog spajanja na Bluetooth adapter aplikacija traži dozvolu za **Uređaje u blizini** (Bluetooth). Dopusti je, inače se aplikacija ne može spojiti.

## 3. Prvi koraci

1. Utakni ELM327 adapter u OBD-II utičnicu.
2. **Uključi kontakt** (motor može biti ugašen ili upaljen).
3. Ako je adapter Bluetooth: prvi put ga **upari u Android postavkama** (Postavke → Veze → Bluetooth). PIN je obično `1234` ili `0000`.
4. Otvori Dijagnostičar i spoji se (poglavlje 4).

Aplikacija ima pet kartica na dnu ekrana:

| Kartica | Namjena |
|---|---|
| **Veza** | Spajanje na adapter |
| **ECU-ovi** | Pronalazak upravljačkih jedinica u autu |
| **Uživo** | Praćenje parametara motora u stvarnom vremenu |
| **Greške** | Čitanje i brisanje grešaka |
| **Log** | Zapis komunikacije s adapterom, za otklanjanje problema |

Gornja traka uvijek pokazuje stanje:

- **zelena** točka – spojeno,
- **žuta** – spajanje u tijeku,
- **crvena** – nije spojeno.

Desno je gumb **Odspoji**.

## 4. Kartica „Veza“

![Kartica Veza](images/veza.jpg){.phone}

**Bluetooth.** Pritisni **Traži uređaje**. U popisu će biti upareni uređaji i oni koje mobitel pronađe u blizini. Dodirni svoj adapter (obično se zove `OBDII`, `OBD2` ili `V-LINK`). Aplikacija se spoji i prebaci na karticu ECU-ovi.

**Wi-Fi.** Mobitel najprije spoji na Wi-Fi mrežu adaptera (u Android postavkama). Zatim u aplikaciji upiši IP adresu i port, pa pritisni **Spoji**. Zadane vrijednosti `192.168.0.10` i `35000` odgovaraju većini Wi-Fi adaptera.

**Demo.** Gumb **Pokreni demo** spaja se na simulirani auto ugrađen u aplikaciju. Tako se sve funkcije mogu isprobati bez auta i adaptera.

## 5. Kartica „ECU-ovi“ – pronalazak upravljačkih jedinica

![Kartica ECU-ovi nakon dubinskog skena (demo)](images/ecu.jpg){.phone}

Pritisni **Skeniraj**. Aplikacija:

1. resetira adapter i pročita njegovu verziju i napon akumulatora,
2. automatski pronađe protokol kojim auto komunicira (može potrajati do 20 sekundi),
3. pošalje standardni OBD-II upit; svaki ECU koji odgovori prikaže se u popisu,
4. od tih ECU-ova pročita VIN i naziv, ako ih podržavaju.

Uz svaki ECU prikazano je:

| Podatak | Značenje |
|---|---|
| **7E8 ← 7E0** | Adresa na koju ECU odgovara i adresa na koju prima upite |
| **Motor (ECM)** | Naziv ECU-a ili pretpostavka prema adresi |
| **OBD-II / UDS** | Kojim je načinom ECU pronađen |
| **Podržano PID-ova** | Koliko parametara iz prvog skupa (01–20) ECU daje |

> **Važno:** OBD-II standard obvezuje samo module vezane uz emisije ispušnih plinova, tj. motor i ponekad mjenjač. Ako se pronađe samo motor, to je normalno. Na Peugeotu 407 2.0 HDi pronađen je samo motorni ECU (`7E8`).

**Dubinski sken** (samo CAN protokol) šalje upit na svaku moguću adresu i tako pokušava pronaći i ostale module (ABS, airbag, instrumente). Upit je bezopasan: „otvori standardnu sesiju“, koja ništa ne mijenja u ECU-u. Sken traje 1 do 2 minute, a **Prekini** ga zaustavlja u bilo kojem trenutku.

> Neki jeftini adapteri ne podržavaju promjenu adrese (`ATSH`). S takvim adapterom dubinski sken ne daje pouzdane rezultate: isti ECU tada izgleda kao da odgovara na svaku adresu.

## 6. Kartica „Uživo“ – praćenje parametara

![Praćenje uživo na Peugeotu 407](images/uzivo.jpg){.phone} ![Odabir parametara](images/uzivo-odabir.jpg){.phone}

1. Pritisni **Pokreni praćenje**. Aplikacija od ECU-a sazna koje parametre podržava. Taj popis ovisi o autu.
2. Odabrani parametri prikazuju se kao pločice s:
    - velikom trenutnom vrijednošću i jedinicom,
    - najmanjom i najvećom vrijednošću od početka praćenja (min/max),
    - trakom koja pokazuje vrijednost u odnosu na uobičajeni raspon,
    - grafom zadnjih ~120 očitanja.
3. **Odaberi** otvara popis svih podržanih parametara s kvačicama. **Gotovo** se vraća na pločice. Odabir se pamti za sljedeći put.
4. **Zaustavi** prekida praćenje.

Gore desno piše **brzina osvježavanja** u Hz, tj. koliko očitanja aplikacija dobiva u sekundi, ukupno za sve parametre. Parametri se čitaju jedan po jedan. Primjer: s 8 odabranih parametara i 8 Hz svaki se osvježi otprilike jednom u sekundi. Što manje parametara odabereš, svaki se brže osvježava.

Dok praćenje traje, ekran mobitela se ne gasi.

**Parametri koje aplikacija zna prikazati** (ako ih auto podržava):

| Skupina | Parametri |
|---|---|
| Motor | okretaji, opterećenje, apsolutno opterećenje, stvarni / zahtijevani / referentni moment, vrijeme rada |
| Gas | položaj papučice gasa D i E, položaj zaklopke (apsolutni, relativni, zadani) |
| Zrak | tlak usisa (MAP), protok zraka (MAF), temperatura usisnog zraka, atmosferski tlak |
| Gorivo | tlak goriva u rampi, tlak goriva, potrošnja (L/h), razina goriva, kratkoročna i dugoročna korekcija |
| Temperature | rashladna tekućina, ulje, okolina |
| Ostalo | brzina, zadani EGR i greška EGR-a, napon ECU-a, km i vrijeme od brisanja grešaka ili s upaljenom lampicom |
| Adapter | napon akumulatora (mjeri ga sam ELM327, radi na svakom autu) |

Napomena *„+N koje aplikacija još ne prikazuje“* znači da ECU podržava još N parametara koje aplikacija ne zna dekodirati. Uglavnom su to statusni podaci, a ne mjerenja.

> Podaci poput stvarnog tlaka turba, zapunjenosti DPF-a, položaja EGR ventila ili korekcija brizgaljki nisu dio OBD-II standarda za većinu auta iz tog razdoblja. Proizvođač ih daje samo kroz svoj servisni protokol.

## 7. Kartica „Greške“ – čitanje i brisanje grešaka

![Pročitane greške (demo)](images/greske.jpg){.phone} ![Potvrda brisanja (demo)](images/greske-brisanje.jpg){.phone}

### Čitanje

Pritisni **Pročitaj greške**. Za svaki ECU koji odgovori prikazuje se:

- stanje **lampice motora (MIL)**: uključena ili isključena, i broj potvrđenih grešaka,
- popis grešaka. Svaka ima kod (npr. `P0401`), opis i vrstu:

| Vrsta | Boja | Značenje |
|---|---|---|
| **Zapisana** | crvena | Potvrđen kvar; zbog nje lampica obično gori |
| **Na čekanju** | narančasta | Kvar je otkriven jednom, ali još nije potvrđen. Korisno za rano otkrivanje problema. |
| **Trajna** | ljubičasta | Ne može se obrisati; nestaje tek kad ECU sam potvrdi da je kvar otklonjen (samo CAN auti) |

**Kako čitati kod**, npr. `P0401`:

- prvo slovo je sustav: **P** – pogon (motor, mjenjač), **C** – šasija, **B** – karoserija, **U** – mreža/komunikacija;
- druga znamenka **0** znači generički kod, isti za sve proizvođače. Aplikacija ima opis za najčešće generičke kodove.
- druga znamenka **1** znači kod specifičan za proizvođača (npr. `P1351`). Za takve kodove aplikacija nema opis; potraži ga u servisnoj dokumentaciji ili na internetu uz marku auta.

### Brisanje

Pritisni **Obriši greške** i potvrdi. **Prije brisanja:**

- **motor mora biti ugašen**, a kontakt uključen. Mnogi ECU-ovi s upaljenim motorom odbijaju brisanje.
- brisanje gasi lampicu motora i briše zamrznute podatke (freeze frame);
- brisanje **resetira monitore spremnosti** (readiness). Dok se oni ponovno ne završe vožnjom (obično nekoliko dana normalne vožnje), auto može pasti na **EKO testu na tehničkom pregledu**;
- ako kvar još postoji, greška će se vratiti;
- trajne greške se ne brišu.

Nakon brisanja aplikacija odmah ponovno pročita greške, pa se vidi što je stvarno obrisano. Ako ECU odbije brisanje, aplikacija prikaže razlog.

> Čitanje i brisanje grešaka preko OBD-II radi samo za module vezane uz emisije (motor, mjenjač). Greške ABS-a, airbaga ili BSI-ja traže protokol proizvođača.

## 8. Kartica „Log“

![Kartica Log](images/log.jpg){.phone}

Log prikazuje svaku komandu poslanu adapteru (`TX`) i svaki odgovor (`RX`) s vremenom. Kad nešto ne radi, snimka Loga pokazuje gdje je zapelo.

- **Prati kraj** – automatski se pomiče na najnoviji red.
- **Očisti** – briše zapis.

## 9. Rješavanje problema

| Problem | Što napraviti |
|---|---|
| Adapter se ne pojavljuje u popisu | Upari ga u Android postavkama i provjeri je li utaknut. Na nekim adapterima svijetli lampica kad imaju napajanje. |
| „Greška veze“ kod spajanja | Adapter je možda spojen s drugom aplikacijom ili drugim mobitelom. Zatvori ostale OBD aplikacije i pokušaj ponovno. |
| „Adapter ne odgovara na ATZ“ | Izvuci adapter iz utičnice na nekoliko sekundi i ponovno se spoji. |
| „Vozilo ne odgovara. Je li kontakt uključen?“ | Uključi kontakt. Ako je kontakt uključen, auto možda koristi protokol koji adapter ne podržava. |
| Bluetooth dozvola je odbijena | Postavke → Aplikacije → Dijagnostičar → Dozvole → Uređaji u blizini → Dopusti. |
| Sporo osvježavanje uživo | Odaberi manje parametara. Kvalitetniji adapteri (npr. vLinker, OBDLink) su osjetno brži od jeftinih kopija. |
| Brisanje grešaka ne uspijeva | Ugasi motor, ostavi kontakt uključen i pokušaj ponovno. |

## 10. Sigurnost

- Ne gledaj u mobitel dok voziš. Za praćenje uživo za vrijeme vožnje mobitel treba biti u držaču, a još je bolje da ekran prati suvozač.
- Adapter s uključenim kontaktom i ugašenim motorom troši akumulator. Ne ostavljaj kontakt uključen satima.
- Aplikacija ne mijenja postavke ni softver ECU-a. Jedina radnja koja mijenja stanje auta je brisanje grešaka.
