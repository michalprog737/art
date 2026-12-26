# Lico

Program do obróbki portretów RAW (Sony a6300, a7R II). Gotowe: odczyt RAW, podgląd na GPU, wywołanie i eksport (etap 1), eksplorator (etap 2), warstwy z maskami i historia (etap 3), dodge & burn makro/mikro i nacisk pióra (etap 4), retusz i separacja częstotliwości (etap 5), synchronizacja, presety i eksport wielu zdjęć (etap 6), dane aparatu w eksporcie, PSD z warstwami i instalator (etap 7), warstwy z grafiką: wstawianie, wklejanie, ustawianie, maski i malowanie (0.10).

**Potok:** RAW → retusz → dodge & burn → wywołanie → warstwy → eksport.

- `shaders/develop_math.glsl` i `layers_math.glsl`: wzory wywołania i warstw, wspólne dla GPU (podgląd) i C++ (eksport).
- `src/Retouch.*`: korekta, klonowanie i faktura to lista pociągnięć odtwarzana z oryginału, wynik leży w kaflach. Ton to maska i mapa EV z wygładzania bilateralnego, więc pory zachowują kontrast, a kontury się nie rozlewają.
- `src/Pack.*`: wybrane grupy ustawień, wspólne dla synchronizacji i presetów. Malowanie zostaje przy zdjęciu, a każdą synchronizację można cofnąć. `src/Batch.*`: praca na wielu zdjęciach w tle.
- `src/Picture.*`: grafika na warstwie (kafle 16-bit RGBA w przestrzeni roboczej, pomniejszenia, malowanie, plik `.lico-grafika`).
- `src/Psd.*`: PSD 16-bit z natywnymi warstwami dopasowań Photoshopa; `src/Exif.*`: dane aparatu. `win/`: ikona i instalator Inno Setup.
- `src/DodgeBurn.*`: dwa niezależne poziomy. Makro liczy EV z wygładzonej jasności (faktura bez zmian), mikro odejmuje swoją rozmytą część (bryła bez zmian).
- `src/`: odczyt RAW, kolor, eksport, okno. `qml/`: interfejs. `tests/`: testy i generator sztucznego RAW.
- Ustawienia i oceny zapisują się obok zdjęcia jako `NAZWA.ARW.lico`. Maski leżą w `NAZWA.ARW.lico-maski`, a wstawiona grafika w `NAZWA.ARW.lico-grafika` (oryginalny plik i zamalowane fragmenty). Oryginał nigdy nie jest zmieniany. Presety to pliki `*.lico-preset` w folderze danych programu.

**Windows:** w zakładce Actions na GitHubie powstają `Lico-instalator` (zalecany, bez uprawnień administratora) i `Lico-Windows` (wersja bez instalacji: rozpakuj i uruchom `Lico.exe`).

**Budowa:** `cmake -G Ninja -S app -B build && ninja -C build` (Qt 6.8+, LibRaw, lcms2, libtiff). Testy: `python app/tests/make_dng.py t.dng`, a potem `LICO_TEST_RAW=$PWD/t.dng ctest --test-dir build`.

**Okno:** na dole jest tylko pasek zdjęć. Po prawej: histogram, narzędzia z maską i pędzlem (`qml/ToolBox.qml`, wspólne dla retuszu, dodge & burn i edycji), ustawienia, warstwy. Uchwyty (`qml/Grip.qml`) pod histogramem i nad warstwami zmieniają wysokość części, dwuklik ją przywraca. Suwaki (`qml/Slide.qml`): Shift = 10 razy dokładniej, dwuklik = wartość początkowa.

**Skróty (F1 pokazuje je w programie):** G przeglądaj, Enter lub dwuklik otwórz, PgUp / PgDn poprzednie / następne, 0–5 ocena zaznaczonych, Ctrl+A zaznacz wszystko, Ctrl+O otwórz plik, Ctrl+E eksport, Ctrl+Shift+S synchronizacja, Ctrl lub Shift + klik na pasku zaznacza zdjęcia, Ctrl+Z / Ctrl+Y, F dopasuj, Z = 100%, Ctrl+Tab ukryj panele, F11 pełny ekran.

**Edycja:** B pędzel, H przesuwanie (albo przytrzymana spacja), X odsłaniaj / zasłaniaj, [ i ] rozmiar, 1–0 krycie pędzla, \ pokaż maskę, Ctrl+I odwróć maskę, Ctrl+J powiel warstwę, Delete usuń warstwę.

**Grafika:** menu +, upuszczenie pliku na zdjęcie albo Ctrl+V. V ustawianie (narożniki: rozmiar, kółko: obrót, Shift co 15°, Alt od środka), strzałki o 1 px, Shift + strzałki o 10 px. Pędzel: Odsłaniaj / Zasłaniaj zmienia maskę, Maluj / Zmazuj samą grafikę; Alt + klik pobiera kolor. „Tylko na grafikę poniżej” ogranicza dopasowanie do grafiki.
