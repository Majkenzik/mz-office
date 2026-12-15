# Bezpieczeństwo i prywatność

Przed publicznym wydaniem opiekun repozytorium powinien włączyć prywatne
zgłaszanie podatności na GitHubie. Jeżeli funkcja jest dostępna, użyj
**Security → Report a vulnerability**. Do czasu otwarcia prywatnego kanału
zgłoś publicznie jedynie potrzebę kontaktu z opiekunem. Nie publikuj
dokumentów, danych osobowych ani szczegółów umożliwiających wykorzystanie błędu.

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
