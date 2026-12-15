# Czas reakcji i pamięć

## Studio · wersja rozwojowa

Pomiar na CachyOS 15 grudnia 2026 r. dla rewizji `e737eb1`, Qt 6.12.1
i LibreOffice 26.8.3-2. [Test](../tests/benchmark.cpp) otwiera „Plan na środę”
z ilustracją, tabelą i panelem Studio. Start obejmuje czas do wyświetlenia
okna i kursora. Reakcja na literę to mediana 15 pomiarów do wyrenderowania
znaku w pustym dokumencie. Qt rysuje programowo, bez fizycznego monitora.

| Skala Qt | Start | Reakcja na literę | RSS jednego okna | RSS po 1. i 100. ponownym otwarciu |
|---|---:|---:|---:|---:|
| 100% | 290 ms | 5,6 ms | 337,0 MiB | 350,4 → 361,5 MiB |
| 150% | 282 ms | 9,4 ms | 346,0 MiB | 365,9 → 372,2 MiB |
| 200% | 284 ms | 9,7 ms | 361,0 MiB | 372,8 → 379,1 MiB |

Po 12 przesunięciach kursora silnik nie musiał ponownie rysować tekstu.
RSS uwzględnia biblioteki współdzielone. Przy skali 100% PSS pierwszego
okna wynosił 259,3 MiB. W tym pojedynczym przebiegu RSS wzrósł o 6,3–11,1 MiB
między pierwszym a setnym ponownym otwarciem. Dalsza ocena wymaga dłuższych
sesji i większych plików. Zmieniła się też treść próbki względem wersji 0.2.0.

## MZ Office 0.2.0

Lokalny pomiar 15 grudnia 2026 r. na CachyOS, kompilacja Release ze źródeł.
`./mz-office --benchmark` używa programowego renderowania Qt bez monitora.
Start oznacza czas od uruchomienia procesu Qt do pojawienia się okna
i kursora w przykładowym dokumencie. Kolumna „Litera” podaje medianę
z 15 naciśnięć klawisza do wykrycia znaku w obrazie pustego dokumentu.

| Skala Qt | Start | Litera | RSS jednego okna | RSS po 1. i 100. ponownym otwarciu |
|---|---:|---:|---:|---:|
| 100% | 254 ms | 5,6 ms | 329,2 MiB | 337,5 → 340,5 MiB |
| 150% | 254 ms | 8,1 ms | 338,8 MiB | 350,3 → 352,8 MiB |
| 200% | 256 ms | 9,2 ms | 353,7 MiB | 371,8 → 373,1 MiB |

W każdej skali 12 kolejnych przesunięć kursora odbyło się bez ponownego
rysowania treści przez silnik. RSS uwzględnia współdzielone biblioteki.
Przy 100% PSS jednego okna wyniósł 254,7 MiB. To pojedynczy przebieg
na krótkim dokumencie. Nie mierzy pracy z dużym arkuszem, czasu reakcji
monitora ani przewijania wielostronicowego PDF.

## MZ Office 0.1.0

Jeden lokalny przebieg `./mz-office --benchmark` z rozpakowanego wydania
na CachyOS. Programowe renderowanie Qt, przykładowy dokument, bez ekranu.
W tle działały testy wydania. Czas startu liczony jest od uruchomienia
procesu Qt. Czas wpisywania to mediana z 15 liter do zmiany obrazu w oknie.

| Skala Qt | Start | Litera | RSS jednego okna | RSS po 1. i 100. ponownym otwarciu |
|---|---:|---:|---:|---:|
| 100% | 292 ms | 5,7 ms | 329,4 MiB | 339,3 → 340,7 MiB |
| 150% | 269 ms | 8,6 ms | 338,2 MiB | 356,7 → 357,9 MiB |
| 200% | 275 ms | 9,9 ms | 352,6 MiB | 383,2 → 384,4 MiB |

W każdej skali 12 ruchów kursora obyło się bez ponownego renderowania
dokumentu. RSS obejmuje współdzielone biblioteki. Pomiary nie obejmują
opóźnienia fizycznego monitora i klawiatury, dużych plików ani kosztu kompilacji.

## Wcześniejszy edytor tekstu

Poniższe odczyty pochodzą z wcześniejszej wersji widoku Writer na CachyOS.
Dotyczą dokumentu demonstracyjnego. Do powtórzenia testu w bieżącym wydaniu służy
`./mz-office --benchmark`.

### Płynność i pamięć

[Pomiar](../tests/benchmark.cpp) uruchamia edytor bez ekranu z programowym
renderowaniem Qt. Po każdym z 15 naciśnięć klawisza sprawdza, kiedy w obrazie
okna pojawi się litera. Czas obejmuje odczyt obrazu, pomija monitor i fizyczną
klawiaturę. Poniżej są mediany z trzech uruchomień na tym samym komputerze.
W kolumnie czasu każde uruchomienie daje medianę z 15 znaków.

| Skala Qt | Renderowanie | Czas do widocznej litery | Wywołania `paintTile` po 12 ruchach kursora | RSS przy powiększeniu strony do 200% |
|---|---|---:|---:|---:|
| 100% | Cała strona | 20,3 ms | 12 | 345,9 MiB |
| 100% | Widoczny fragment | 5,7 ms | 0 | 324,9 MiB |
| 150% | Cała strona | 24,8 ms | 12 | 389,3 MiB |
| 150% | Widoczny fragment | 9,0 ms | 0 | 340,7 MiB |

Przy skali Qt 100% od uruchomienia do pojawienia się okna i kursora upłynęło
255 ms. Jeden edytor z przykładem zajmował 317,2 MiB RSS i 241,0 MiB PSS.
Trzy osobne procesy z tym samym dokumentem zajmowały łącznie 949,6 MiB RSS
i 458,8 MiB PSS. PSS rozdziela koszt współdzielonych stron pamięci między
procesy. Pomiary korzystają z `/proc/<pid>/smaps_rollup`.

**Pamięć przy zmianie dokumentu wymaga dalszej pracy.** Pomiar kończy się
stu otwarciami przykładu w jednym procesie. Po pierwszych dziesięciu zmienia
powiększenie strony na przemian między 200% i 100%. W jednym takim przebiegu
RSS przy skali Qt 100% wynosił 326,8 MiB po pierwszym i 336,1 MiB po setnym
otwarciu. Przy skali Qt 150% było to 346,0 i 356,2 MiB. Wszystkie odczyty
wykonano przy powiększeniu strony 100%.

W osobnej próbie samo otwieranie i zamykanie tego samego pliku przez
LibreOfficeKit bez okna i renderowania również zwiększało ilość przydzielonej
pamięci. Między 10. a 80. otwarciem przybyło około 4,9 MiB zarówno dla ODT,
jak i DOCX (suma `uordblks` i `hblkhd` z `mallinfo2`). To inna miara niż RSS.
Sam wzrost nie przesądza o wycieku.
