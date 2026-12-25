# Lico

Program do obróbki portretów RAW (Sony a6300, a7R II). Etap 1: odczyt RAW, podgląd na GPU, wywołanie, eksport.

**Potok:** RAW → retusz → dodge & burn → wywołanie → warstwy → eksport. Na razie działa wywołanie.

- `shaders/develop_math.glsl`: wzory wywołania, wspólne dla GPU (podgląd) i C++ (eksport).
- `src/`: odczyt RAW, kolor, eksport, okno. `qml/`: interfejs. `tests/`: testy i generator sztucznego RAW.
- Ustawienia zapisują się obok zdjęcia jako `NAZWA.ARW.lico`. Oryginał nigdy nie jest zmieniany.

**Windows:** gotowa paczka `Lico-Windows` powstaje w zakładce Actions na GitHubie. Rozpakuj ją i uruchom `Lico.exe`.

**Budowa:** `cmake -G Ninja -S app -B build && ninja -C build` (Qt 6.8+, LibRaw, lcms2, libtiff). Testy: `python app/tests/make_dng.py t.dng`, a potem `LICO_TEST_RAW=$PWD/t.dng ctest --test-dir build`.

Skróty: Ctrl+O otwórz, Ctrl+E eksport, Ctrl+Z / Ctrl+Y, F dopasuj, 1 = 100%, Ctrl+Tab ukryj panel, F11 pełny ekran.
