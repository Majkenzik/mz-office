# Zależności i licencje

Licencją własnego kodu, ikon i strony MZ Office jest [GPL-3.0-or-later](LICENSE).
Wybór dotyczy MZ Office. Biblioteki zewnętrzne zachowują własne licencje.

- [Qt 6](https://www.qt.io/licensing/open-source-lgpl-obligations) obsługuje
  okno, grafikę i wejście. Na Linuksie używamy bibliotek współdzielonych z dystrybucji.
- [LibreOfficeKit](https://docs.libreoffice.org/libreofficekit.html)
  zapewnia silniki Writer i Calc. Używamy nagłówków z SDK i wczytujemy
  biblioteki w czasie działania. Zobacz [licencje LibreOffice](https://www.libreoffice.org/about-us/licenses/).
- [Poppler Qt 6](https://poppler.freedesktop.org/) obsługuje PDF i adnotacje na Linuksie.
  Osobny proces korzysta z [API PDFium](https://pdfium.googlesource.com/pdfium/+/main/public/)
  w bibliotece dostarczanej z LibreOffice.
- [libarchive](https://www.libarchive.org/) sprawdza strukturę pakietów.
  [Bubblewrap](https://github.com/containers/bubblewrap) izoluje edytor,
  a [KDialog](https://apps.kde.org/kdialog/) obsługuje wybór lokalnego pliku.
- Interfejs korzysta z czcionek systemowych. Zrzuty przedstawiają
  przykładowe dokumenty utworzone na potrzeby projektu.

[Próba na Macu](packaging/macos/README.md) korzysta z systemowych bibliotek
[PDFKit](https://developer.apple.com/documentation/pdfkit) i Core Graphics.
Powstający lokalnie pakiet zawiera biblioteki i wtyczki Qt, kopię LibreOffice
oraz statycznie połączoną bibliotekę libarchive. Pobrane składniki pozostają
poza repozytorium i nie są publikowane przez zadanie testowe.

Archiwa tworzone przez linuksowy skrypt wydania nie dołączają bibliotek dystrybucji,
czcionek ani pobranych pakietów. Skrypt przygotowujący pobiera je bezpośrednio
z repozytoriów Arch na komputer użytkownika. Przed zmianą sposobu dystrybucji
sprawdź warunki licencji każdego dołączanego składnika.
