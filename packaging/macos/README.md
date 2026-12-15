# MZ Office na Macu z Apple Silicon

To eksperymentalna wersja dla programistów. Do pracy używaj kopii plików.
Pakiet ma podpis ad hoc na potrzeby testu App Sandbox. Publiczne wydanie
wymaga jeszcze sprawdzenia bibliotek, podpisania kodu Developer ID,
weryfikacji Hardened Runtime i notaryzacji.

## Próba na czystej maszynie

[Zadanie GitHub Actions](../../.github/workflows/macos.yml) uruchamia
[skrypt](../../.github/macos-probe.sh) na macOS 15 i 26. Na jednorazowej
maszynie arm64 z Xcode, CMake, Pythonem 3 i narzędziem 7zz można go
powtórzyć z katalogu projektu.

```bash
RUNNER_TEMP="$TMPDIR" ./.github/macos-probe.sh
```

Skrypt pobiera do katalogu tymczasowego Qt, libarchive, nagłówki
LibreOfficeKit i obraz DMG LibreOffice. Sprawdza SHA-256 każdego pobranego
pliku. Nie używa instalatora ani uprawnień administratora. Testuje silnik
w osobnych procesach i buduje [pakiet aplikacji](build.sh) z włączonym
testem okna. Przed startem aplikacji odmontowuje obraz LibreOffice
i przenosi katalog Qt. Uruchamia aplikację dwukrotnie i za każdym
razem czeka na zakończenie procesu z kodem zero. Po zakończeniu
usuwa katalog kompilacji.
System może zachować kontener aplikacji z danymi testowymi.

[Test w aplikacji](../../tests/mac.cpp) sprawdza między innymi

- odmowę odczytu przygotowanego pliku poza kontenerem oraz połączenia TCP
  z adresem pętli zwrotnej. Sam brak usługi na porcie nie wystarcza do zaliczenia próby,
- okno Cocoa w dwóch rozmiarach, panel Studio, przejście do nagłówka i tryb
  skupienia pod F8,
- wstawienie nagłówka i tabeli przez `/nagl` i `/tab 4x3`, zapis DOCX,
  tytuł w spisie treści i zawartość komórki po ponownym otwarciu,
- edycję i ponowne otwarcie DOCX, ODT, XLSX i ODS, polskie znaki
  oraz wynik formuły po zmianie komórki,
- eksport dokumentu do PDF, rysowanie, wyszukiwanie i odczyt tekstu przez PDFKit,
- obsługę zdarzeń otwarcia pliku i zakończenia programu, zachowanie szkicu,
  konflikt nazwy podczas zapisu nowej kopii oraz kopię zapasową po edycji.

Próby posługują się wyłącznie sztucznymi danymi. Zdarzenia systemowe
są symulowane w procesie aplikacji. Ręcznego sprawdzenia wymagają Finder,
Dock, uprawnienia nadawane przez okna wyboru pliku i folderu oraz skróty w menu.

## Budowanie pakietu do lokalnych prób

Na Macu z przygotowanymi zależnościami ustaw `CMAKE_PREFIX_PATH` na katalog
Qt zawierający `bin/macdeployqt`, `LO_APP` na ścieżkę do LibreOffice.app
oraz `LOK_INCLUDE_DIR` na katalog zawierający `LibreOfficeKit/LibreOfficeKit.hxx`.
Potrzebne są moduły Qt Base, Declarative, SVG i Shader Tools oraz libarchive
z obsługą ZIP i zlib. Wskaż statyczną bibliotekę i jej nagłówki.

```bash
build=$(mktemp -d "$TMPDIR/mz-build.XXXXXXXX")
./packaging/macos/build.sh "$build" -DBUILD_TESTING=OFF \
    -DLibArchive_INCLUDE_DIR="$ARCHIVE_INCLUDE" -DLibArchive_LIBRARY="$ARCHIVE_STATIC"
```

W katalogu kompilacji powstaje `MZ Office.app`. Skrypt kopiuje do niego
cały pakiet LibreOffice oraz biblioteki i moduły QML potrzebne aplikacji.
Ta wersja nie zawiera funkcji `--self-test`. Nie udostępniaj jej jako wydania.

## Ręczne sprawdzenie plików

1. Otwórz w Finderze próbną kopię dokumentu. Zmień tekst i użyj ⌘S.
   Wybierz wolną nazwę. Jeśli system wymaga dodatkowego uprawnienia do
   zapisu, potwierdź dokładnie folder docelowy. Anulowanie powinno
   zachować zmiany w edytorze.
2. Zmień tekst ponownie i zapisz. Sprawdź treść kopii, sumę SHA-256
   oryginału i zachowanie poprzedniej wersji. Zmień kopię poza edytorem
   i sprawdź, czy kolejny zapis zgłasza konflikt.
3. Zacznij wpisywać formułę w arkuszu. Otwórz przez Finder inny plik,
   anuluj przełączenie, potem anuluj ⌘Q. Sprawdź wpisaną wartość.
4. Wyeksportuj dokument do PDF i otwórz go w aplikacji Podgląd oraz
   w MZ Office. Porównaj położenie tekstu z wynikami wyszukiwania
   przy różnych powiększeniach. Na Macu PDF jest tylko do odczytu.
