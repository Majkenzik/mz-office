# MZ Office 0.3.0 dla CachyOS i KDE Wayland

To testowe wydanie binarne x86-64. Pracuj na kopiach ważnych plików.
W rozpakowanym katalogu uruchom `./mz-office`. Możesz również podać
ścieżkę do dokumentu. Opcjonalny skrypt `./tools/desktop.sh` dodaje
skrót użytkownika. Nie przenoś po tym katalogu aplikacji.

Program korzysta z Qt 6 Quick i Wayland, Qt SVG, Poppler Qt 6, libarchive,
Bubblewrap, Pythona 3 i LibreOffice. KDialog obsługuje wybór plików.
Archiwum nie zawiera tych bibliotek. Jeśli brakuje LibreOffice,
uruchom `./prototype/prepare.sh`. Skrypt może pobrać pakiety przez HTTPS
i rozpakowuje je w `.build/runtime/`. Nie zmienia instalacji systemowej.
Jeśli system ma inne wersje bibliotek, skompiluj archiwum źródłowe.

## Praca

- Przeciągnij nazwę pliku lub puste miejsce w nagłówku, aby przenieść
  okno. Dwuklik maksymalizuje je lub przywraca do poprzedniego rozmiaru.
  Możesz też przeciągać krawędzie i narożniki okna.
- Wpisz `/` na początku akapitu lub po spacji. Wypróbuj `/nagl` lub `/tab`.
  Wskaż rozmiar na siatce albo wpisz `/tab 4x3` i wciśnij Enter.
  W tabeli dodasz wiersz lub kolumnę przez **Ctrl+/**. **Ctrl+Enter**
  wstawia podział strony. **Ctrl+F** wyszukuje tekst, **Ctrl+H** pozwala
  zastąpić jeden wynik lub wszystkie wystąpienia w dokumencie tekstowym.
- **Ctrl+G** przenosi do strony w tekście lub PDF, a w arkuszu do adresu
  lub zakresu. Dla `C1:C10` skrót **Ctrl+D** wypełnia komórki w dół od C1.
  **Ctrl+R** działa w prawo. Dwuklik nazwy karty umożliwia jej zmianę.
- Zaznacz liczby w jednej kolumnie lub wierszu. **Σ** lub **Alt+=** proponuje
  sumę w pustej komórce za zaznaczeniem. Enter zatwierdza, Esc anuluje.
- **Ctrl+N** tworzy dokument, **Ctrl+Shift+N** arkusz. W arkuszu
  **F2** edytuje bieżącą komórkę. **Ctrl+Shift+E** eksportuje PDF.
- **Ctrl+O** otwiera plik. **Ctrl+S** zapisuje w katalogu roboczym.
  **Ctrl+Shift+S** tworzy plik pod inną nazwą. Zapis PDF wymaga nowej nazwy.
  Zamiana tekstu PDF działa tylko dla wybranych obiektów. Nie używaj jej
  do usuwania danych poufnych.
- Katalogiem roboczym jest domyślnie `~/Documents/MZ Office/`.
  Możesz wskazać inny przez `MZ_DOCUMENTS`. Poprzednie wersje i szkice
  znajdują się w podkatalogach `.mz-backup/` oraz `.mz-recovery/`.
  Pozostają na dysku bez szyfrowania. Plik wskazany spoza katalogu
  otwierasz przez kopię. **Ctrl+W** wraca do ekranu startowego.

`./mz-office --test` sprawdza aplikację na danych testowych.
Kod źródłowy jest dostępny w archiwum źródeł z tym samym numerem wersji.
Zobacz [licencję](LICENSE), [zależności](THIRD_PARTY.md) i [ograniczenia](CHANGELOG.md).
