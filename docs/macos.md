# MZ Office na macOS

Studio działa w oknie Qt na Apple Silicon.
Wersja macOS pozostaje eksperymentalna. Nie opublikowaliśmy instalatora.

## Testy pakietu MZ Office.app

W [GitHub Actions](https://github.com/Majkenzik/mz-office/actions/runs/49642439077)
sprawdziliśmy [rewizję a999adb](https://github.com/Majkenzik/mz-office/commit/a999adbca883f589ec1328f8e3a1210a3e7374d2)
z Qt 6.12.1 i LibreOffice 26.8.3. Po odmontowaniu obrazu LibreOffice
i przeniesieniu katalogu Qt [skrypt](../.github/test-macos-app.py)
na każdym systemie dwukrotnie uruchomił zbudowany tam pakiet i sprawdził
kod zakończenia obu procesów. Pakiety miały podpis ad hoc.

| System | Silnik w osobnych procesach | Pełne okno Studio z App Sandbox |
|---|---|---|
| [macOS 15.8.3](https://github.com/Majkenzik/mz-office/actions/runs/49642439077/job/152892712022) | 5 z 5 prób | Dwa uruchomienia, dwa poprawne zamknięcia |
| [macOS 26.7.3](https://github.com/Majkenzik/mz-office/actions/runs/49642439077/job/152903553818) | 5 z 5 prób | Dwa uruchomienia, dwa poprawne zamknięcia |

W obu systemach sprawdziliśmy panel, spis treści, F8, wstawianie nagłówka
i tabeli poleceniami `/`, edycję i ponowne otwarcie ODT, DOCX, ODS i XLSX
oraz eksport, wyszukiwanie i odczyt PDF. Symulowane zdarzenia sprawdziły
ochronę niezapisanych zmian. Testy korzystały z renderowania programowego
i sztucznych danych. Nie obejmowały ręcznego użycia Findera ani paneli
uprawnień. Pakiet testowy z pełną kopią LibreOffice zajmował około 1 GiB.

Dla tej samej rewizji [zadanie Arch Linux](https://github.com/Majkenzik/mz-office/actions/runs/49642439249/job/152892712672)
wykonało po 33 testy w skalach 100%, 150% i 200%. Wszystkie przeszły.

## 1. Wcześniejsza próba silnika na Apple Silicon

[GitHub Actions](https://github.com/Majkenzik/mz-office/actions/runs/49582671027)
uruchamia [dwa zadania](../.github/workflows/macos.yml) dla rewizji
[`a57ef77`](https://github.com/Majkenzik/mz-office/commit/a57ef77b558e053c9795b431f46ab1333b1209ce).
W obu przypadkach używamy Qt Base 6.12.1 i LibreOffice 26.8.3 dla arm64.

| System | Wynik |
|---|---|
| [macOS 15.8.3](https://github.com/Majkenzik/mz-office/actions/runs/49582671027/job/152690746225) | 5 z 5 prób, Xcode 16.4 |
| [macOS 26.7.3](https://github.com/Majkenzik/mz-office/actions/runs/49582671027/job/152678087319) | 5 z 5 prób, Xcode 26.6 |

Pierwsze zadanie dla macOS 15 nie otrzymało maszyny w ciągu 15 minut.
GitHub anulował je przed uruchomieniem programu. Powtórzenie tego zadania
z tym samym kodem zakończyło się pomyślnie.

[Skrypt przygotowujący próbę](../.github/macos-probe.sh) pobiera Qt, nagłówki
LibreOfficeKit i obraz DMG do katalogu tymczasowego. Weryfikuje sumy SHA-256,
montuje obraz tylko do odczytu i korzysta z `Contents/Frameworks/libmergedlo.dylib`.
Identyfikator kompilacji z `versionrc` odpowiada
[wersji nagłówków](https://github.com/LibreOffice/core/tree/082986e0cae7a351ff1aec9515dba3c453aec5c0/include/LibreOfficeKit).
Nie wymaga instalacji systemowej ani kluczy do podpisywania.

[Samodzielny program C++](../prototype/roundtrip.cpp) powstaje przez
[osobny projekt CMake](../prototype/CMakeLists.txt). [Skrypt na Macu](../prototype/test-macos.sh)
uruchamia każdy proces silnika pod `sandbox-exec` z zakazem korzystania
z sieci i z nowym profilem. Pobieranie zależności następuje wcześniej.
[Te same scenariusze](../prototype/verify_roundtrip.py) można wykonać na
Linuksie poleceniem `./prototype/test.sh`. Wszystkie dane są syntetyczne.

- **ODT i DOCX.** Dopisujemy „Zażółć gęślą jaźń”, sprawdzamy zmianę obrazu,
  zapis kopii, treść po ponownym otwarciu w nowym procesie oraz odmowę
  nadpisania istniejącego pliku. Porównujemy SHA-256 oryginału.
- **ODS i XLSX.** Zmieniamy A1 kolejno na 7 i 9. Po każdym zapisie i otwarciu
  [sprawdzamy](../tests/check_sheet.py) sumę w A3 (10 i 12), formułę, datę
  w B1 i zawartość drugiej karty. Sprawdzamy też skróty plików źródłowych.
- **Niezależna próbka DOCX.** [Generator OOXML](../tests/ooxml.py) tworzy
  plik bez użycia LibreOffice. Po dwóch edycjach weryfikujemy tekst, tabelę,
  nagłówek i pogrubienie w XML.

Uruchomienie programu z wiersza poleceń potwierdza wykonalność portu silnika
w tym środowisku. Próbki nie pokrywają pełnej zgodności z Wordem i Excelem.
Fontconfig zgłaszał brak skonfigurowanego katalogu pamięci podręcznej.
Przed wyborem minimalnej wersji systemu i ewentualnego wsparcia Intela
sprawdzimy zgodność układu stron i czcionek w gotowej aplikacji.

## 2. Pakiet aplikacji i zachowanie plików

[Instrukcja budowania i prób ręcznych](../packaging/macos/README.md)
opisuje wariant dla Apple Silicon. [Skrypt](../packaging/macos/build.sh)
umieszcza w pakiecie Qt, moduły QML oraz LibreOffice w
`Contents/Helpers/LibreOffice.app`. Aplikacja używa [ustawień platformy](../editor/PlatformPaths.h)
do znalezienia silnika, katalogu danych i obszaru importu. Na Linuksie
nadal obowiązują ścieżki wewnątrz Bubblewrap.

[Podpis ad hoc](../packaging/macos/App.entitlements) służy do prób
[App Sandbox](https://developer.apple.com/documentation/xcode/configuring-the-macos-app-sandbox).
Program deklaruje odczyt i zapis plików wybranych przez użytkownika.
Nie żąda uprawnień do połączeń sieciowych. [Test w aplikacji](../tests/mac.cpp)
próbuje odczytać znany plik poza kontenerem i połączyć się z lokalnym portem
TCP. W obu przypadkach wymaga błędu uprawnień. Te próby dotyczą głównego
procesu i dwóch konkretnych operacji. Nie obejmują całego systemu ani
wszystkich procesów pomocniczych.

[Obsługa plików](../editor/MacPicker.cpp) przyjmuje wyłącznie zwykłe
pliki obsługiwanych typów. Otwiera roboczą kopię. Gdy w edytorze są
niezapisane zmiany, wyświetla pytanie o zapis przed przełączeniem dokumentu.
Przy jednoczesnym wyborze kilku plików otwiera pierwszy i wyświetla komunikat.

Pierwszy zapis kopii wymaga wolnej nazwy. [FileStore](../editor/FileStore.cpp)
tworzy plik tymczasowy w katalogu docelowym, sprawdza jego zawartość,
a do utworzenia pliku używa [renameatx_np z RENAME_EXCL](https://github.com/apple-oss-distributions/xnu/blob/main/bsd/man/man2/rename.2).
Jeżeli macOS nie pozwala utworzyć pliku obok kopii, aplikacja prosi
o wskazanie tego samego folderu. Kolejny zapis sprawdza SHA-256 i zachowuje
poprzednią wersję. Szkice i kopie zapasowe trafiają do kontenera aplikacji.
Kopie z różnych folderów trafiają do osobnych podkatalogów.

[Pierwszy przebieg Studio na macOS 26](https://github.com/Majkenzik/mz-office/actions/runs/49623026652/job/152823196611)
ukończył testy w oknie, po czym Writer uległ awarii podczas zwalniania
statycznego obiektu autokorekty. [Wyłączenie menedżera instancji](https://github.com/Majkenzik/mz-office/actions/runs/49625464690/job/152831906064)
zmieniło ślad awarii, ale nie rozwiązało problemu. [Kod uruchomieniowy](../editor/EngineMain.cpp)
po powrocie z edytora wywołuje `std::_Exit` z zachowaniem kodu wyjścia.
Wcześniej kończy się czas życia dokumentów, profilu, katalogu importu,
obiektu LibreOfficeKit oraz Qt. To obejście pomija statyczne destruktory
i funkcje zarejestrowane przez `atexit`, więc sprzątanie zasobów aplikacji
musi zakończyć się wewnątrz `runEditor`. Przy aktualizacji silnika
należy ponownie sprawdzić zwykłe zakończenie procesu.

[Ślad wątków z macOS 15](https://github.com/Majkenzik/mz-office/actions/runs/49632278676/job/152878813220)
ujawnił zakleszczenie przy pierwszym otwarciu dokumentu. Główny wątek
czekał w `RequestHandler::WaitForReady`, a wątek `lo_startmain` czekał na
obsługę powiadomienia z menu sprawdzania pisowni. Dlatego przed pierwszym
uruchomieniem LibreOfficeKit [inicjalizujemy](../editor/MacTextServices.mm)
[systemowy obiekt sprawdzania pisowni](https://developer.apple.com/documentation/appkit/nsspellchecker/shared)
na wątku okna. Ta operacja nie przekazuje tekstu dokumentu.

Przed wydaniem sprawdzimy na fizycznym Macu

- [ ] odmowę i cofnięcie dostępu do pliku oraz katalogu, współpracę z APFS
  i woluminem rozróżniającym wielkość liter, polskie znaki i dowiązania,
- [ ] brak miejsca, przerwanie procesu podczas zapisu i otwarcie szkicu
  po awarii, na wzór [testów w Linuksie](../tests/storage.cpp),
- [ ] zachowanie każdej biblioteki i procesu pomocniczego po podpisaniu
  pakietu przeznaczonego do dystrybucji.

## 3. Studio na Macu

Wspólny edytor zawiera [panel plików i spis treści](../editor/StudioSidebar.qml),
tryb skupienia i polecenia `/`. [Nagłówek](../editor/WindowFrame.qml)
pozostawia miejsce na systemowe przyciski macOS. W [menu aplikacji](../editor/Main.qml)
działania mają odpowiedniki na pasku narzędzi. „Znajdź i zamień”
ma skrót ⌥⌘F, aby zachować systemowe działanie ⌘H.

- [ ] Sprawdzić [systemowe menu](https://doc.qt.io/qt-6/qml-qtquick-controls-menubar.html)
  oraz ⌘O, ⌘S, ⌘Z, ⌘F, ⌥⌘F, ⌘W i ⌘Q, również podczas edycji formuły.
- [ ] Sprawdzić [otwarcie z Findera i Docka](https://doc.qt.io/qt-6/qfileopenevent.html)
  przy starcie i podczas edycji. Zdarzenie wygenerowane w teście nie sprawdza
  rejestracji typów w Launch Services ani przydzielenia dostępu przez system.
- [ ] Ocenić okna 720 × 480 i 1160 × 850 punktów, pełny ekran, wyświetlacz
  Retina i monitor zewnętrzny. Sprawdzić położenie kursora i zaznaczenia po
  zmianie skali, gładzik, polską klawiaturę, `/tab 4x3` i VoiceOver.
  Zmierzyć start, reakcję na wpisanie znaku i pamięć po 100 otwarciach.

## 4. PDF

[Wersja macOS](../editor/MacPdf.mm) używa PDFKit do wyszukiwania
i pobierania tekstu oraz Core Graphics do rysowania stron. Uwzględnia
obszar przycięcia i obrót. Kopiowanie wymaga zgody zapisanej w PDF.
Writer i Calc eksportują dokumenty do PDF przez LibreOfficeKit.
Na Macu otwarty PDF jest tylko do odczytu. W Linuksie nadal używamy
[Popplera](../editor/PdfDocument.cpp) i [PDFium](../editor/PdfEdit.cpp).

- [ ] Porównać renderowanie, wyszukiwanie i kopiowanie fragmentów na stronach
  z obrotem o 90°, 180° i 270°, na skanach i przy różnych obszarach przycięcia.
  Sprawdzić wydruk arkusza oraz eksport wielostronicowy.
- [ ] Włączyć adnotacje dopiero po weryfikacji kopii z komentarzami
  i zakreśleniami w Podglądzie oraz w drugim czytniku.
- [ ] Osobno sprawdzić zamianę istniejącego tekstu, dostępność glifów,
  pozycje sąsiednich wyrazów i odmowę zmian w skanach i podpisanych plikach.

## 5. Wydanie testowe

- [ ] Włączyć Hardened Runtime i sprawdzić
  [weryfikację bibliotek](https://developer.apple.com/documentation/bundleresources/entitlements/com.apple.security.cs.disable-library-validation).
  Jeśli ładowanie silnika podpisanego przez inny zespół będzie zablokowane,
  sprawdzić własną kompilację i podpisanie bibliotek razem z aplikacją.
- [ ] Przygotować pakiet `MZ Office.app` bez kodu testowego w obrazie DMG.
  Sprawdzić [pakowanie Qt i QML](https://doc.qt.io/qt-6/macos-deployment.html),
  [licencje zależności](../THIRD_PARTY.md), źródła i rozmiar. Podpisać kod
  Developer ID, przeprowadzić [notaryzację Apple](https://developer.apple.com/documentation/security/notarizing-macos-software-before-distribution)
  i dołączyć potwierdzenie. Pakiet nie może zawierać dokumentów użytkowników.
- [ ] Na czystym Macu bez Homebrew i LibreOffice odłączyć sieć, uruchomić
  aplikację z Findera i powtórzyć testy plików, awarii i PDF.
  Przed publikacją wskazać sprawdzone wersje systemu oraz ograniczenia.
