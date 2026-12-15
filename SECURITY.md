# Bezpieczeństwo i prywatność

Podejrzenie podatności zgłoś przez [prywatny formularz GitHub](https://github.com/Majkenzik/mz-office/security/advisories/new).
Podaj wersję MZ Office i systemu oraz opisz, jak odtworzyć problem na sztucznej
próbce. Nie dołączaj prywatnych dokumentów ani danych osobowych. Nie publikuj
szczegółów umożliwiających wykorzystanie błędu w publicznych zgłoszeniach.

Uruchamiaj aplikację przez `./mz-office`. Pliki wykonywalne w `libexec/`
są elementami wewnętrznymi. Uruchomione bez skryptu nie korzystają z izolacji.
Edytor ma prawo zapisu w całym wybranym katalogu roboczym. Wybierz osobny
katalog i zachowaj własne kopie ważnych danych. Schowek i historia schowka
KDE mogą przechować skopiowaną treść. Program nie szyfruje szkiców i kopii.
Po awarii w trakcie zapisu w katalogu roboczym może zostać ukryty katalog
tymczasowy `.mz-*` zawierający fragmenty pliku. Uwzględnij go przy usuwaniu
poufnych danych.

Zamiana tekstu PDF nie gwarantuje usunięcia metadanych, warstw ani wcześniejszej
treści ze wszystkich struktur pliku. Nie używaj jej do anonimizacji.
Wersje bibliotek pochodzą z systemu lub lokalnego drzewa LibreOffice.
Po zmianie zależności wykonaj ponownie testy.
