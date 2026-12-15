# Warunki wydania stabilnego

Wersja 0.3.0 jest przeznaczona do testów. Źródła są dostępne w
[publicznym repozytorium](https://github.com/Majkenzik/mz-office).

## Kontrola przed publikacją

1. Sprawdź `VERSION`, licencję, autorstwo materiałów i [zależności](../THIRD_PARTY.md).
   Zweryfikuj, że archiwa nie zawierają dokumentów użytkowników, cache, kluczy
   ani lokalnych konfiguracji. Upewnij się, że prywatny kanał zgłoszeń
   bezpieczeństwa jest aktywny.
2. Uruchom `./tools/release.sh`, `./tools/verify.sh`, `python3 -I tests/picker.py`.
   Testy okna można rozdzielić przez `./tools/verify.sh --parallel`.
   Sprawdź wynik GitHub Actions w czystym środowisku. Przetestuj świeżą instalację
   CachyOS z Waylandem, także na drugim komputerze, przy 100%, 150% i 200%.
3. W repozytorium opublikuj kod, a przy wydaniu trzy archiwa i plik SHA256SUMS.
   Stronę stanowi zawartość archiwum `*-site.zip` lub katalogu `dist/site/`,
   łącznie z podkatalogiem downloads i jego osobną listą sum obu archiwów programu.
   Po publikacji ponownie zweryfikuj sumy pobranych archiwów.

## Otwarte próby

- Na pulpicie KDE przetestuj przyciąganie okna do krawędzi i kafelkowanie.
  Sprawdź przeciąganie między monitorami o różnej skali, powrót z minimalizacji
  i zamykanie dokumentu podczas wpisywania formuły. Testy automatyczne
  obejmują zmianę rozmiaru, dwuklik, przywracanie okna oraz pytanie o zapis.
- Na plikach z kilkuset stronami sprawdź płynność przewijania i zaznaczania
  między stronami, skok na ostatnią stronę, obrót PDF i zmianę skali okna
  między dwoma monitorami. Testy automatyczne obejmują krótsze dokumenty
  oraz PDF ze stronami pionowymi i poziomymi.

- Otwórz zestaw dokumentów zachowanych w Wordzie i Excelu. Po dwóch zapisach
  zweryfikuj w aplikacji źródłowej tabele, style, nagłówki, listy, obrazy,
  układ stron, daty, wykresy i formuły. Obecne próbki nie obejmują całego zakresu.
- Zweryfikuj poprzednią wersję i odzyskiwanie po utracie zasilania w maszynie
  wirtualnej. [Test zapisu](../tests/storage.sh) wymusza brak miejsca, odmowę
  zapisu i przerwanie procesu na tmpfs. Sprawdza sumy oryginału, kopii
  i ponowionego zapisu. Testy edytora obejmują ucięte archiwum ZIP,
  dowiązanie i konflikt zapisu. Po nagłym przerwaniu mogą pozostać
  tymczasowe katalogi `.mz-*` z fragmentami dokumentu.
- Na dużych plikach zbadaj blokowanie interfejsu i wzrost pamięci podczas
  wielokrotnych otwarć. Przy aktualizacji silnika sprawdź eksperymentalne
  API LOK oraz obejście problemu z zamykaniem Writera w pakiecie 26.8.3-2
  (`SVL_DISABLE_ITEM_INSTANCE_MANAGER=1` wewnątrz procesu).
- Otwórz PDF w Okularze i drugim czytniku. Zweryfikuj treść, adnotacje,
  obrót, czcionki, łącza, formularze i skany. Poppler 26.11 może zgłaszać
  ostrzeżenia dotyczące popupów i XRef w trakcie przygotowywania kopii.
  Sprawdź gotowy plik niezależnie przez `qpdf --check` i `pdftotext`.
- Oceń obsługę czytnika ekranu, metod wprowadzania znaków i pracy wyłącznie
  klawiaturą. Zweryfikuj podpis i sposób aktualizacji pakietu przed szerokim
  udostępnieniem binariów.
