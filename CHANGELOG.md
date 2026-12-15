# Historia zmian

## W przygotowaniu

- [Studio](docs/studio-linux.png) łączy panel plików, wyszukiwanie i nawigację
  po nagłówkach dokumentu, kartach arkusza lub stronach PDF. Panel można
  zwinąć. F8 włącza tryb skupienia, a F1 wyświetla skróty klawiszowe.
- Edytor utrzymuje widoczny kursor przy zmianie powiększenia. Przykład
  „Plan na środę” zawiera edytowalne nagłówki, tabelę oraz ilustrację.
- Po zwolnieniu obiektów aplikacji proces pomija końcowe destruktory
  statyczne bibliotek. Obejście dla LibreOfficeKit 26.8 dotyczy zawieszenia
  po pracy z grafiką w Linuksie i awarii autokorekty przy wyjściu na Macu.
- [Port na macOS](docs/macos.md) zawiera okno Qt, obsługę plików z Findera,
  zapis kopii, podgląd i wyszukiwanie w PDF. Na Apple Silicon testujemy
  osobno silnik i aplikację z podpisem ad hoc oraz App Sandbox.
- Dodano test zapisu nowej kopii pod nazwą, którą w trakcie eksportu
  zajął inny program. Edytor ma zachować plik utworzony przez ten program.

## 0.3.0 · wydanie testowe

- Jeden nagłówek łączy nazwę dokumentu, akcje pliku i przyciski okna.
  Dwuklik maksymalizuje okno lub przywraca poprzedni rozmiar. Przesuwanie
  i zmianę rozmiaru za krawędzie oraz narożniki obsługuje KWin.
- Po `/tab` rozmiar tabeli wybierzesz na siatce. Skrót `/tab 4x3`
  wstawia cztery wiersze i trzy kolumny. Dostępne są również pola liczbowe.
- W arkuszach **Σ** oraz **Alt+=** proponują sumę zaznaczonego wiersza lub
  kolumny. W pustej komórce zakres podpowiada Calc. Możesz zmienić propozycję
  na pasku formuły lub anulować ją klawiszem Esc. Edytor chroni przed
  nadpisaniem zajętej komórki, również przy niewidocznym wyniku formuły.
- Sprawdzenie paczki obsługuje uruchamianie testów okna równolegle.
  Dodano testy wyboru rozmiaru tabeli, zapisu, cofania, ponawiania
  i szybkich zmian zaznaczenia w arkuszu.

## 0.2.0 · wydanie testowe

- Ciągłe przewijanie dokumentów i PDF, skok do numeru strony przez Ctrl+G
  i zachowanie widocznego miejsca przy zmianie powiększenia. Edytor rysuje
  fragmenty stron w oknie i niewielki margines na przewijanie.
- W tekście Ctrl+H pozwala zastąpić lub usunąć wszystkie wystąpienia jednym
  poleceniem. Dostępne są przełączniki wielkości liter i całych słów.
  Dodano licznik słów i znaków dokumentu lub zaznaczenia.
- Polecenia pod ukośnikiem rozpoznają tabelę i pozwalają wstawiać oraz
  usuwać wiersze i kolumny. Skróty obejmują nagłówki, podział strony
  i wyrównanie akapitu.
- W arkuszach Ctrl+G wybiera komórkę lub zakres. Ctrl+D i Ctrl+R wypełniają
  zaznaczenie, a pasek stanu pokazuje sumę i średnią. Dwuklik zmienia nazwę
  karty. Wprowadzanie wartości czeka na wcześniejsze polecenia nawigacji.
- Przed zmianą dokumentu można zapisać jego bieżącą wersję w tym samym
  pliku. Zapis PDF i pierwszy zapis kopii zewnętrznej wymagają nowej nazwy.
- Ograniczenia obejmują złożone dokumenty Office, szyfrowanie, makra, OCR
  i bezpośrednie drukowanie. Edycja napisu w PDF wymaga odpowiedniej
  struktury tekstu oraz dostępnych glifów i nie służy do anonimizacji.

## 0.1.0 · wydanie testowe

- Wspólny ekran startowy, otwieranie kopii z KDialog i praca offline na KDE Wayland.
- Dokumenty DOCX i ODT. Menu pod ukośnikiem, style, listy, tabele, obrazy,
  formatowanie, wyszukiwanie i zamiana pojedynczych wystąpień.
- Skoroszyty XLSX i ODS. Wpisywanie wartości i formuł, nawigacja po adresie,
  karty, podstawowe formatowanie i eksport do PDF.
- PDF z komentarzami, podświetlaniem i ograniczoną zamianą istniejącego tekstu.
- Zapis do pliku tymczasowego, kontrola zmian na dysku, poprzednia wersja
  dokumentu i lokalne szkice po awarii.

Wydanie służy do testów. Wierność złożonych dokumentów i arkuszy wymaga
weryfikacji. Nie ma obsługi haseł, makr, OCR i drukowania bezpośredniego.
Otwieranie, konwersja i zapis są synchroniczne. PDF zapisuj pod nową nazwą.
Zmiana tekstu PDF nie służy do anonimizacji.
