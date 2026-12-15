# Współpraca

Opisz przypadek użycia i najmniejszy sposób odtworzenia problemu.
Nie dołączaj prywatnych dokumentów. Najlepszy test używa wygenerowanej próbki.

Kod C++17 jest w `editor/`, a interfejs w plikach QML obok adaptera.
Logikę przechowywania plików sprawdzaj osobno od renderowania. Dla każdej zmiany
formatu sprawdź zapis, ponowne otwarcie i niezmienność oryginału.
Dla interfejsu użyj rzeczywistych zdarzeń Qt i skal 100%, 150% oraz 200%.

Przed zgłoszeniem zmiany uruchom `./mz-office --test`, `./prototype/test.sh`
i `python3 -I tests/picker.py`. Na KDE wykonaj również `./mz-office --test-wayland`.
Przy zmianach wyglądu obejrzyj zrzuty z `./mz-office --gallery`.

Do repozytorium trafiają wyłącznie pliki źródłowe i sprawdzone materiały
demonstracyjne. Wkład w projekt powinien być dostępny na GPL-3.0-or-later.
