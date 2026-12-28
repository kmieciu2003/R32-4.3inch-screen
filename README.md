# Ekran 4,3" do Golfa Mk5 R32

Samodzielny ekran danych do Golfa Mk5 R32 (2008, platforma PQ35, skrzynia DSG 02E) na płytce
**Waveshare ESP32-S3-Touch-LCD-4.3**. Czyta silnik, zegary i skrzynię przez gniazdo OBD (VW TP 2.0 i KWP2000),
pokazuje i kasuje błędy, a po włożeniu karty microSD sam zapisuje log dla MegaLogViewer.

**Stan:** działa na biurku w trybie symulacji. Próba tego programu w aucie jest jeszcze przed nami.

| | |
|---|---|
| ![Bieg](docs/img/bieg-ciemny.png) | ![Zegar](docs/img/zegar-ciemny.png) |
| ![Siatka, motyw jasny](docs/img/siatka-jasny.png) | ![Błędy](docs/img/bledy-ciemny.png) |
| ![Wykres](docs/img/wykres-ciemny.png) | ![Ustawienia](docs/img/panel-ciemny.png) |
| ![Zmiana biegu z bliska](docs/img/wykres-zoom.png) | |
| ![Lista parametrów w ustawieniach](docs/img/wybor-ciemny.png) | ![Progi parametru](docs/img/parametr-ciemny.png) |
| ![Kody jednego modułu](docs/img/modul-ciemny.png) | ![Lista parametrów](docs/img/lista-ciemna.png) |

## Obsługa
- **Machnięcie w bok** zmienia stronę: Bieg, Zegar, Siatka, Wykres, Błędy.
- **Dotknięcie pola** otwiera listę 20 parametrów: obroty, prędkość, dźwignia z biegiem, bieg aktualny, bieg zadany, olej, DSG, płyn, napięcie, dolot,
  obciążenie, temperatura zewnętrzna, LAUNCH, spalanie (l/h i l/100 km), masa powietrza, korekty mieszanki obu rzędów, czas 0-100 km/h i poślizg sprzęgła.
  Listwa u góry przyjmuje tylko 15 wartości liczbowych, a wykres te same i oba biegi.
- **Przytrzymanie 3 s** otwiera ustawienia: jasność, motyw, język (polski, angielski), powrót do domyślnego układu.
  Płytka nie reguluje podświetlenia, więc suwak przyciemnia kolory.
- **Ustawienia → Parametry:** lista wszystkich parametrów. Dotknięty można wyłączyć z listy wyboru i ustawić mu próg
  dolny (min, niebieski), górny (max, pomarańczowy) i alarm (czerwony). Progi działają na każdej stronie i na wykresie.
  Wyłączony parametr zostaje w polach, które już go pokazują, i nadal trafia do logu i historii wykresu.
- **Wykres:** dwie wartości z ostatnich 10 minut, próbka co 1 s. Przyciski **−** i **+** między kafelkami zmieniają okres:
  10, 4, 2, 1 min albo 30 s; trzy najkrótsze mają próbki co 0,2 s. Kafelki są pod wykresem: lewy ma skalę po lewej i progi kreskowane,
  prawy skalę po prawej i progi kropkowane. Przerwa w linii oznacza brak danych. Historia zbiera się na każdej stronie,
  a po wyłączeniu zasilania zaczyna się od nowa.
- **Błędy:** SKANUJ odczytuje 18 modułów. KASUJ działa po przytrzymaniu przez 2 s i dotyczy jednego modułu.
- „—” oznacza brak danych. Wartość znika najpóźniej 5 s po ostatnim odczycie.
- **Spalanie** jest liczone z masy powietrza, więc przy pełnym gazie (bogata mieszanka) jest zaniżone. l/100 km od 5 km/h.
- **0-100 km/h** mierzy się samo przy każdym ruszeniu z postoju; zostaje ostatni wynik. Prędkość przychodzi co 0,2-0,5 s,
  więc chwile startu i setki są wyliczane między odczytami. Powyżej 30 s to zwykła jazda i nie jest zapisywana.
- **Poślizg sprzęgła:** obroty silnika minus obroty wałka załączonego biegu. W jeździe do ok. 50 obr/min, przy ruszaniu kilkaset.
  Na luzie i w trakcie zmiany biegu nie jest liczony. Wartość ujemna: hamowanie silnikiem.
- **Dane Haldexa:** Błędy → Haldex → ODCZYTAJ DANE czyta raz wszystkie bloki pomiarowe modułu, do pliku `.csv` i na UART.
  Działa tylko na postoju (jak ABS), bo nie wiadomo, czy taka sesja nie wyłącza napędu tylnej osi.
- LAUNCH pokazuje pierwszy niespełniony warunek startu. Progi są szacunkowe, a stanu ESP ekran nie sprawdza.

### ABS
Otwarcie diagnostyki ABS wyłącza ABS i ESP na czas połączenia. Dlatego program łączy się z tym modułem tylko wtedy,
gdy prędkość odczytana w ostatnich 0,5 s nie przekracza 2 km/h. Gdy auto ruszy albo prędkość przestanie przychodzić,
zamyka połączenie, a moduł oznacza jako „pominięty”. **Skanuj i kasuj na postoju.**

### Log na karcie
Karta musi mieć **FAT32**. Log rusza sam po jej wykryciu (czerwona kropka w rogu) i zapisuje 20 rekordów na sekundę do
`r32_0001.mlg` i kolejnych plików. Każde włożenie karty i każde włączenie zaczyna nowy plik. Poniżej 4 MB wolnego miejsca
zapis staje, stare pliki zostają. Brak danych jest zapisywany jako 0, a pola `Engine link`, `Cluster link` i `DSG link`
mówią, czy połączenie wtedy działało.

Plik ma 36 pól: wszystkie wartości z ekranu oraz bieg przygotowany, czas wtrysku, dwie dodatkowe temperatury DSG, obroty wałków,
przepustnicę, kąt zapłonu, temperatury spalin, ciśnienie powietrza i paliwo w baku. **Jeszcze niepotwierdzone w jeździe:**
`Throttle`, `Ignition`, `Exhaust 1/2`, `Air pressure` i `Tank`. Podczas logu silnik ma więcej grup do odczytania,
więc obroty odświeżają się o ok. połowę rzadziej, a wolne pola co kilka sekund.

Obok powstaje `r32_0001.csv` z **surowymi odpowiedziami** modułów (`czas,modul,grupa,wzór/a/b;…`, format nagrań PiCAN). Są w nim
także grupy o nieznanym jeszcze znaczeniu, czytane po jednej w każdym obiegu: silnik 20 i 21 (prawdopodobnie cofanie zapłonu
sześciu cylindrów) najczęściej, reszta silnika i DSG po kolei. Służy do rozpoznawania nowych parametrów.

`python3 tools/mlgcheck.py <katalog>` sprawdza sumy kontrolne i odstępy.

## Podłączenie
| Płytka | Auto |
|---|---|
| CAN H | OBD pin 6 |
| CAN L | OBD pin 14 |
| GND (np. ze złącza Sensor) | OBD pin 4 lub 5 |
| USB-C, 5 V, ok. 450 mA | przetwornica z zacisku 15, z bezpiecznikiem i zabezpieczeniem przepięciowym |

- **Nie podawaj 12 V na żadne złącze płytki.** Pin 16 OBD ma stałe 12 V i nie nadaje się do zasilania.
- Zworka terminatora CAN w pozycji **NC** (bez 120 Ω): magistrala w aucie ma już swoje terminatory.
- CAN jest na **GPIO20 (TX) i GPIO19 (RX)**, a wyjście EXIO5 ekspandera musi być w stanie wysokim. Wiki Waveshare podaje
  GPIO15/16, ale tam jest RS-485. Te same piny obsługują natywne USB, więc program wgrywa się przez złącze **UART**.
- Silnik i zegary przyjmują jedno połączenie diagnostyczne. Odłącz VCDS i inne programy czytające auto.

## Budowanie
Potrzebne jest ESP-IDF 6.0. Jego położenie podają zmienne `R32_IDF` i `IDF_TOOLS_PATH` (domyślne: `tools/env.sh`).

```sh
tools/build.sh sim && tools/flash.sh sim   # biurko: dane udawane, napis SYM
tools/build.sh car && tools/flash.sh car   # auto
tools/log.sh 30                            # log z UART przez 30 s; restartuje płytkę
```

Port zmienia zmienna `PORT` (domyślnie `/dev/ttyACM0`).

## Testy bez płytki
```sh
bash tests/host/run.sh   # protokół, skan błędów, wartości, log: na symulowanych modułach auta
bash tests/ui/run.sh     # ekrany i dotyk; obrazy w work/ui/*.png
```

## Budowa
| Katalog | Co robi |
|---|---|
| `components/vag` | TP 2.0, KWP, kolejność odczytu, kody, skan i kasowanie; czyste C |
| `components/car` | wartości, progi, LAUNCH, teksty PL/EN, opisy kodów; czyste C |
| `components/ui` | ekrany w LVGL 9 |
| `components/board` | panel, dotyk, ekspander, gniazdo karty |
| `components/sdlog`, `components/settings` | format MLG i decyzje o zapisie, ustawienia w NVS |
| `main` | zadania i połączenie całości, symulacja |

Nowy język to kolumna w `components/car/text.h`, `text.c` i `dtc_text.c`. Brakujące znaki dodaje `tools/fonts.sh`.
Projekt i plan są w `docs/superpowers`.

## Pochodzenie i licencje
- Transport TP 2.0, wzory KWP, uruchomienie płytki i zapis MLG pochodzą z
  nDash (© 2026 Light-r4y, MIT, `LICENSES/nDash-MIT.txt`). Takie pliki mają notę w pierwszej linii.
- Mapa pól, progi i opisy błędów pochodzą z projektu [PiCAN](https://github.com/kmieciu2003/PiCAN).
- Font Inter: SIL Open Font License 1.1 (`LICENSES/Inter-OFL.txt`).
