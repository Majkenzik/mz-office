# MZ Office na macOS

[Studio w wersji linuksowej](studio-linux.png) jest punktem wyjścia dla
interfejsu na Macu. Na Apple Silicon potwierdziliśmy edycję i zapis dokumentów
przez LibreOfficeKit w programie bez okna. Pakiet `.app`, integracja
z Finderem i PDF wymagają osobnych testów.

## 1. Próba silnika na Apple Silicon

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

**Następnym etapem jest powtórzenie prób w podpisanym pakiecie `.app`**
z włączonymi Hardened Runtime i App Sandbox.
[Weryfikacja bibliotek Apple](https://developer.apple.com/documentation/bundleresources/entitlements/com.apple.security.cs.disable-library-validation)
może zablokować ładowanie kodu podpisanego przez inny zespół. Jeśli tak się
stanie, sprawdzimy własną kompilację silnika podpisaną razem z aplikacją,
z zachowaniem weryfikacji bibliotek.

## 2. Wspólny edytor i lokalne pliki

- [ ] Wydzielić z [OfficePage](../editor/OfficePage.cpp) i [FileStore](../editor/FileStore.cpp)
  ustawienia ścieżek do silnika, dokumentów i importowanych obrazów. Zachować
  izolację Bubblewrap na Linuksie. Na Macu zastąpić [komunikację z KDialog](../editor/main.cpp)
  systemowym wyborem plików i uruchamiać aplikację bezpośrednio z Findera.
- [ ] Na Macu otwierać wybrany plik jako kopię. Pierwszy zapis przez
  [systemowe okno plików](https://doc.qt.io/qt-6/qml-qtquick-dialogs-filedialog.html)
  wymaga nowej nazwy. Kolejne zapisy aktualizują tę kopię. Szkice i poprzednie
  wersje przechowywać w [lokalnym katalogu danych](https://doc.qt.io/qt-6/qstandardpaths.html)
  wewnątrz kontenera aplikacji. Sprawdzić odmowę odczytu niewskazanego pliku
  prywatnego oraz brak dostępu do sieci dla aplikacji i procesów pomocniczych w
  [App Sandbox](https://developer.apple.com/documentation/xcode/configuring-the-macos-app-sandbox).
- [ ] Zachować kontrolę konfliktu, walidację archiwum i kopię zapasową.
  Dla tworzenia pliku bez nadpisania przetestować na APFS
  [`renameatx_np` z `RENAME_EXCL`](https://github.com/apple-oss-distributions/xnu/blob/main/bsd/man/man2/rename.2)
  w miejsce linuksowego `renameat2`. Sprawdzić, czy uprawnienia do wybranego
  pliku pozwalają utworzyć obok niego plik tymczasowy. Jeśli bezpieczny zapis
  jest niemożliwy, zachować szkic i poprosić o inne miejsce.
- [ ] Powtórzyć [próby awarii zapisu](../tests/storage.cpp) oraz sprawdzić
  równoczesny zapis, nazwy różniące się wielkością liter i polskie znaki.
  Po błędzie oryginał musi być niezmieniony. Po awarii otworzyć ostatni szkic.

## 3. Studio na Macu

Wykorzystamy wspólny kod C++ i QML z wersji linuksowej, w tym [panel plików
i spisu treści](../editor/StudioSidebar.qml), pasek narzędzi, tryb skupienia
i polecenia `/`. Przy zmianie pliku aplikacja zapyta o zapis zmian.
Jednoczesna edycja wielu plików to osobny etap.

- [ ] Zintegrować nagłówek z systemowymi przyciskami po lewej. W prototypie
  sprawdzić [flagi okna Qt](https://doc.qt.io/qt-6/qt.html#WindowType-enum)
  `ExpandedClientAreaHint` i `NoTitleBarBackgroundHint` oraz marginesy
  [SafeArea](https://doc.qt.io/qt-6/qml-qtquick-safearea.html). Zachować
  [własną ramkę KDE](../editor/WindowFrame.qml) w wersji linuksowej.
- [ ] Podłączyć [menu systemowe](https://doc.qt.io/qt-6/qml-qtquick-controls-menubar.html)
  do tych samych akcji co pasek. Wyświetlać [skróty platformy](https://doc.qt.io/qt-6/qkeysequence.html).
  Sprawdzić ⌘O, ⌘S, ⌘Z i ⌘F. Przenieść „Znajdź i zamień” do ⌥⌘F, aby
  [⌘H nadal ukrywało aplikację](https://support.apple.com/en-us/102650).
- [ ] Sprawdzić [otwarcie z Findera i Docka](https://doc.qt.io/qt-6/qfileopenevent.html)
  przy starcie i podczas edycji. Przetestować anulowanie zamknięcia przez
  ⌘W i zakończenia przez ⌘Q, także w trakcie wpisywania formuły.
- [ ] Na fizycznym Macu sprawdzić okna 720 × 480 i 1160 × 850 punktów,
  pełny ekran, wyświetlacz Retina i monitor zewnętrzny. Sprawdzić położenie
  kursora i zaznaczenia po zmianie skali, gładzik, polską klawiaturę, `/tab 4x3`
  i VoiceOver. Zmierzyć start, reakcję na wpisanie znaku i pamięć po 100 otwarciach.

## 4. PDF

- [ ] Najpierw uruchomić podgląd, wyszukiwanie i kopiowanie z
  [Poppler Qt 6](https://formulae.brew.sh/formula/poppler-qt6). Sprawdzić oddzielnie
  eksport dokumentu i arkusza do PDF przez LibreOfficeKit.
- [ ] [Zapis adnotacji](../editor/PdfDocument.cpp) również używa
  [pdf-edit](../editor/PdfEdit.cpp) z PDFium w trybie `--rewrite`.
  Zastąpić stałe ścieżki `/pdf-edit` i `libpdfiumlo.so` lokalizacjami wewnątrz
  pakietu. Sprawdzić funkcje PDFium na arm64 oraz [podpis i izolację procesu](https://developer.apple.com/documentation/xcode/embedding-a-helper-tool-in-a-sandboxed-app).
  Do tego czasu udostępnić PDF tylko do odczytu. Po zapisie kopii sprawdzić
  komentarze, zakreślenia i obrót w Podglądzie i drugim czytniku.
- [ ] Osobno dopuścić zamianę istniejącego tekstu po sprawdzeniu glifów,
  pozycji sąsiednich wyrazów i odmowy zmian w skanach i podpisanych plikach.

## 5. Wydanie testowe

- [ ] Rozszerzyć testy arm64 o podpisaną aplikację obok [zadania Arch](../.github/workflows/check.yml).
  W testach zmian używać próbek z repozytorium i nie udostępniać kluczy wydania.
- [ ] Przygotować samodzielny pakiet `MZ Office.app` w obrazie `.dmg` do GitHub Releases.
  Sprawdzić [pakowanie Qt i QML](https://doc.qt.io/qt-6/macos-deployment.html),
  biblioteki i ich [licencje](../THIRD_PARTY.md), źródła oraz wielkość paczki.
  Podpisać kod Developer ID, przeprowadzić [notaryzację Apple](https://developer.apple.com/documentation/security/notarizing-macos-software-before-distribution)
  i dołączyć potwierdzenie. Do notaryzacji wysyłać pakiet bez dokumentów użytkowników.
- [ ] Na czystym Macu bez Homebrew i LibreOffice po pobraniu odłączyć sieć.
  Uruchomić aplikację z Findera, powtórzyć testy plików, awarii i PDF.
  Opublikować dopiero po podaniu sprawdzonych wersji systemu i ograniczeń.
