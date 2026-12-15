<p align="center"><img src="assets/icon.svg" width="72" alt=""></p>

# MZ Office

**Dokumenty, arkusze i PDF w jednym oknie na CachyOS z KDE Plasma.** Wpisz
`/` w tekście, wybierz „Tabela” lub „Nagłówek” i pisz dalej. Pliki edytujesz
lokalnie. Konto i dostęp do internetu nie są potrzebne do pracy.

**0.3.0 · wydanie testowe · x86-64 · Wayland · [GPLv3 lub nowsza](LICENSE)**

[Pobierz wydanie testowe](https://github.com/Majkenzik/mz-office/releases) ·
[Wyniki testów](https://github.com/Majkenzik/mz-office/actions/workflows/check.yml) ·
[Zgłoś błąd](https://github.com/Majkenzik/mz-office/issues/new/choose)

![Edytor Studio na Linuksie z przykładowym dokumentem](docs/studio-linux.png)

## Wersja rozwojowa

Studio działa w edytorze na Linuksie. Powyżej widać okno aplikacji 1160 × 850
z przykładem „Plan na środę”. Zachowaliśmy też [pierwotną makietę](docs/studio-kde.png).
Wydanie 0.3.0 zawiera wcześniejszy interfejs.

[Studio na Macu](docs/macos.md) przeszło testy na Apple Silicon
z macOS 15.8.3 i 26.7.3. Edytor otwiera i zapisuje ODT, DOCX, ODS i XLSX.
Na Macu PDF można przeglądać, przeszukiwać i kopiować z niego tekst.
[Instrukcja dla programistów](packaging/macos/README.md) opisuje kompilację
oraz sposób testowania. Nie ma jeszcze wydania dla macOS. Poniższe instrukcje
i lista funkcji dotyczą Linuksa.

## Zacznij pracę

Z katalogu projektu lub rozpakowanej paczki uruchom

```bash
./mz-office
```

Jeśli brakuje LibreOffice lub SDK, najpierw uruchom `./prototype/prepare.sh`.
Skrypt odczytuje indeks pacmana, korzysta z pamięci podręcznej lub pobiera
pakiety przez HTTPS i weryfikuje sumy SHA-256. Rozpakowuje zależności
LibreOffice w `.build/runtime/`. Nie zmienia instalacji systemowej. Stary
indeks może wskazać pliki usunięte z serwera. Można wskazać gotowe drzewo
z katalogami `usr/` i `etc/` przez `LO_ROOT`.

Wybierz na ekranie startowym **Dokument**, **Arkusz** lub **Otwórz PDF**.
Wbudowane przykłady to „Plan na środę” oraz „Budżet pracowni”.
Możesz otworzyć kopię pliku również z terminala.

```bash
./mz-office "$HOME/Documents/Oferta.docx"
```

### Wymagania

- CachyOS lub środowisko zgodne z układem pakietów Arch Linux, KDE Wayland
  i Bubblewrap z dostępnymi przestrzeniami nazw użytkownika.
- Qt 6.9+ z Quick, Quick Controls, SVG i Waylandem, Poppler Qt 6,
  libarchive, Bash, Python 3 i standardowe narzędzia GNU. Przydatne są
  czcionki Adwaita i Liberation. KDialog umożliwia wybór pliku spoza
  katalogu roboczego i wstawianie obrazów z dysku.
- LibreOffice z LibreOfficeKit i biblioteką PDFium. Budowanie ze źródeł
  wymaga też SDK, CMake, Ninja, g++ z C++17 oraz pkg-config. Skrypt
  przygotowania bibliotek używa pacmana, bsdtar i curl.
- Binarne archiwum wymaga zgodnych wersji bibliotek systemowych.
  Na innym zestawie bibliotek skorzystaj z archiwum źródeł.
  Sprawdzone lokalnie z Qt 6.12.1, LibreOffice 26.8.3-2 i Poppler 26.11.0.

## Codzienna praca

**Okno.** Przyciski minimalizacji, maksymalizacji i zamykania znajdziesz
w prawym rogu nagłówka. Przeciągnij nazwę dokumentu lub puste miejsce
na pasku, aby przenieść okno. Dwuklik maksymalizuje je lub przywraca do
poprzednich wymiarów. Rozmiar zmienisz, przeciągając krawędź albo narożnik.
Przy zamykaniu dokumentu z niezapisanymi zmianami program zapyta o zapis.

**Panel Studio.** Przycisk obok logo lub `Ctrl+\` pokazuje i ukrywa panel.
W oknie węższym niż 980 pikseli panel otwiera się nad treścią. Znajdziesz
w nim aktywny plik, do dwóch ostatnio zmienionych plików z katalogu roboczego
oraz spis treści, karty arkusza lub strony PDF. **F8** włącza tryb skupienia.
**F1** otwiera listę skrótów dla bieżącego typu pliku. Opcje „Zapisz jako”
i „Eksportuj PDF” są w menu **…** obok przycisku „Zapisz”.

Spis treści odświeża się przy otwieraniu, zapisie i utworzeniu szkicu.
Rozpoznaje nagłówki ODT oraz typowe style Heading i poziomy konspektu DOCX.
Niestandardowe style mogą zostać pominięte. Przy powtarzających się tytułach
silnik może przejść do pierwszego wystąpienia. Aby ograniczyć koszt odczytu,
panel pokazuje do 500 nagłówków o długości do 512 znaków i pomija dokumenty,
których główna część XML przekracza 8 MiB. Nadal można je edytować.

| Widok w wydaniu 0.3.0 | Dostępne funkcje |
|---|---|
| [Tekst](site/images/writer.png) | ODT i DOCX, style, czcionki, kolory, wyrównanie, listy, edycja tabel, obrazy, licznik słów i znaków, wyszukiwanie i zamiana, eksport PDF |
| [Arkusz](site/images/sheet.png) | ODS i XLSX, pasek formuły, przeliczanie, wypełnianie zakresów, suma i średnia zaznaczenia, zarządzanie kartami, wiersze, kolumny, formaty liczb i eksport PDF |
| [PDF](site/images/pdf.png) | Podgląd, wyszukiwanie, kopiowanie tekstu, komentarze, podświetlanie i usuwanie adnotacji, ograniczona zamiana istniejącego tekstu |

**Polecenia w tekście.** Wpisz `/` na początku akapitu lub po spacji.
Możesz pominąć polskie znaki, np. `/nagl`. Strzałkami wybierasz działanie,
a Enterem je zatwierdzasz. Po `/tab` wskaż myszą rozmiar tabeli na siatce
i kliknij. Możesz też wpisać od razu **`/tab 4x3`** i nacisnąć Enter, aby
wstawić cztery wiersze i trzy kolumny. Siatka pokazuje pierwsze osiem
wierszy. Pola liczbowe i skrót obsługują do 30 wierszy i 12 kolumn. Backspace
w pustym menu je zamyka, Esc zachowuje wpisany ukośnik. **Ctrl+/**
wywołuje menu bez wstawiania znaku. W komórce tabeli wpisz `/wiersz` lub
`/kolumna`, aby dodać wiersz lub kolumnę. Menu pozwala je też usuwać.

**Dłuższe dokumenty.** Przewijaj strony tekstu lub PDF w jednym widoku.
Kliknij numer strony na dole okna lub użyj **Ctrl+G**. W dokumencie tekstowym
skok przenosi również kursor. Na szerszym ekranie pasek stanu pokazuje liczbę
słów i znaków w tekście lub zaznaczeniu. **Ctrl+H** pozwala zmienić jeden
wynik albo wszystkie wystąpienia. Włącz „Aa”, żeby uwzględnić wielkość liter,
lub ogranicz wyszukiwanie do całych słów. Puste pole „Zamień na…” usuwa
dopasowania. **Ctrl+Z** cofa całą zamianę w jednym kroku.

**Arkusz.** Wpisz np. `E10` lub `A1:A3` w polu adresu. Wpisywanie zastępuje
zawartość komórki. **F2** edytuje bieżącą wartość. Enter przenosi w dół,
Tab w prawo, Esc anuluje. Przykładowa formuła to `=SUM(A1:A2)`.
Silnik korzysta z angielskich nazw funkcji. Kopiowanie i wklejanie działa
w trybie tekstowym. Aby skopiować formułę z `C1` do kolejnych komórek,
zaznacz `C1:C10` i użyj **Ctrl+D**. Odwołania względne przesuną się o kolejne
wiersze. Zaznaczenie wartości liczbowych pokazuje sumę i średnią na dole okna.
Dwuklik nazwy karty pozwala ją zmienić. Dla zgodności z XLSX aplikacja
ogranicza nazwę do 31 znaków i wymaga unikalności w obrębie skoroszytu.

**Autosumowanie.** Zaznacz `A1:A3` i naciśnij **Alt+=** lub kliknij **Σ**.
W pustej komórce A4 zobaczysz propozycję `=SUM(A1:A3)`. Przy zaznaczeniu
jednego wiersza wynik trafi po prawej. Gdy komórka docelowa jest zajęta,
operacja zostanie przerwana. W pustej komórce Calc zaproponuje zakres na
podstawie sąsiednich danych. Sprawdź propozycję na pasku formuły, szczególnie
przy sumach częściowych. Enter zatwierdza, Esc anuluje.

**PDF.** Zaznacz obszar do skopiowania lub podświetlenia. Przy komentarzu
wskaż punkt na stronie. „Zmień tekst” wymaga unikalnego fragmentu w jednym
obiekcie bieżącej strony. Program sprawdza tekst po zmianie oraz pozycje
sąsiednich wyrazów. Brak glifów, skan lub podział napisu na kilka obiektów
może uniemożliwić zmianę. Zapis PDF zawsze tworzy osobny plik. Sprawdź jego
wygląd przed udostępnieniem. Narzędzie nie służy do anonimizacji.

| Skrót | Działanie |
|---|---|
| F1, F8, `Ctrl+\` | Skróty klawiszowe, tryb skupienia, panel boczny w Studio |
| Ctrl+N, Ctrl+Shift+N | Nowy dokument, nowy arkusz |
| Ctrl+O, Ctrl+W | Otwórz plik, wróć na ekran startowy |
| Ctrl+S, Ctrl+Shift+S | Zapisz, zapisz jako |
| Ctrl+Shift+E | Eksport do PDF |
| Ctrl+Z, Ctrl+Shift+Z | Cofnij, ponów w tekście lub arkuszu |
| Ctrl+F, Enter, Shift+Enter | Znajdź, następny lub poprzedni wynik |
| Ctrl+H | Znajdź i zamień w tekście |
| Ctrl+G | Przejdź do strony, komórki lub zakresu |
| Ctrl+/, Ctrl+Enter | Pokaż polecenia w tekście, wstaw podział strony |
| Ctrl+Alt+1, 2 lub 3 | Nadaj akapitowi styl nagłówka |
| Ctrl+L, Ctrl+E, Ctrl+R, Ctrl+J | Wyrównaj akapit do lewej, do środka, do prawej lub wyjustuj |
| Ctrl+D, Ctrl+R w arkuszu | Wypełnij zaznaczony zakres w dół lub w prawo |
| Alt+= w arkuszu | Zaproponuj formułę sumy |
| Ctrl+PageUp, Ctrl+PageDown | Poprzednia lub następna strona albo karta |
| Ctrl z plusem, minusem lub 0 | Powiększenie, pomniejszenie lub skala 100% |

## Pliki i prywatność

Przy pracy ze źródeł katalogiem roboczym jest `documents/`. W rozpakowanej
wersji binarnej domyślnie jest nim `~/Documents/MZ Office/`. Ustaw
`MZ_DOCUMENTS`, aby wskazać osobny katalog. Edytor uruchomiony przez
[skrypt](prototype/editor.sh) korzysta z [Bubblewrap](prototype/sandbox.sh),
bez sieci. Widzi katalog roboczy z prawem zapisu, tymczasową kopię pliku
wybranego przez [KDialog](prototype/choose.py), fonty, biblioteki i gniazdo
Waylanda. Korzysta ze schowka systemowego. Nie ma integracji AI ani telemetrii.

- **Ctrl+S** aktualizuje bieżący dokument lub arkusz w katalogu roboczym.
  Program czeka na przetworzenie wpisanego tekstu, sprawdza SHA-256 i odczytuje
  zawartość przygotowanego archiwum. Zachowuje poprzednią wersję w `.mz-backup/`
  i zastępuje plik przez zmianę nazwy. Zmiana pliku przez inną
  aplikację powoduje odmowę zapisu. Użyj wtedy **Zapisz jako**.
- Przy otwarciu z innego katalogu pracujesz na kopii. Pierwszy zapis
  wymaga nadania jej nazwy. **Zapisz jako** nie zastępuje istniejących plików.
- Po zmianach edytor próbuje zapisać szkic po 20 sekundach. Po przerwaniu
  pracy szukaj go na ekranie startowym. Zapis i świadome porzucenie zmian
  usuwają aktywny szkic. Pliki w `.mz-recovery/` i `.mz-backup/` są lokalne
  i niezaszyfrowane. Pamiętaj o nich przy usuwaniu poufnych dokumentów.
  Nie używaj katalogu synchronizowanego z chmurą, jeśli dane mają pozostać lokalne.

## Testy i wydanie

```bash
./mz-office --test
./mz-office --test-wayland
./prototype/test.sh
./tests/storage.sh
python3 -I tests/picker.py
./mz-office --benchmark
```

Testy korzystają z syntetycznych dokumentów i prywatnych katalogów tymczasowych.
[Testy okna](tests/editor.cpp) używają skal Qt 100%, 150% i 200%. Próba Wayland
wymaga KWin i dbus-run-session. Test silnika sprawdza dodatkowo
[niezależną próbkę OOXML](tests/ooxml.py). [Test zapisu](tests/storage.cpp)
sprawdza brak miejsca, odmowę zapisu i przerwanie procesu. Używa osobnego
systemu plików w pamięci o rozmiarze 1 MiB. [Pomiary](docs/measurements.md)
opisują czas reakcji i zużycie pamięci.

```bash
./tools/release.sh
./tools/verify.sh
```

Pierwszy skrypt buduje program, archiwa z kodem i binariami, sumy SHA-256
oraz gotową do hostowania stronę w `dist/site/` i archiwum `*-site.zip`.
Drugi sprawdza rozpakowane archiwa, uruchamia testy w wirtualnej sesji
i kompiluje kod z czystej kopii. Opcja `./tools/verify.sh --parallel`
uruchamia trzy niezależne zestawy testów okna równocześnie.
Wymaga dodatkowo qdbus6 i desktop-file-validate. [Strona źródłowa](site/index.html)
działa też bez serwera. `./mz-office --gallery` generuje zrzuty przykładów
w `.build/gallery/`. Przed ich publikacją sprawdź wygląd i skopiuj wybrane
pliki do `site/images/`.

Opcjonalny skrypt `./tools/desktop.sh` tworzy skrót w menu użytkownika.
Uruchom go dopiero po wyborze stałego położenia katalogu aplikacji.

## Zakres wydania testowego

Nie gwarantujemy pełnej zgodności z Wordem i Excelem. Złożone style, wykresy,
pola, obiekty osadzone i zmiany śledzone wymagają prób na kopiach. Brakuje
obsługi makr, plików chronionych hasłem, OCR, wspólnej edycji i bezpośredniego
drukowania. Adnotacja PDF musi mieścić się na jednej stronie. Duże pliki mogą wstrzymać
interfejs. Zużycie pamięci rośnie przy wielokrotnym otwieraniu dokumentów.
[Lista sprawdzeń wydania](docs/release.md) opisuje dalsze próby.

Kod MZ Office udostępniamy na licencji [GPL-3.0-or-later](LICENSE).
Zobacz [zależności](THIRD_PARTY.md), [zasady współpracy](CONTRIBUTING.md),
[zgłaszanie problemów](SECURITY.md) oraz [historię zmian](CHANGELOG.md).
