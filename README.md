# Winter Cosmos OLED — ESP32-C3 SuperMini

Pokaz czterech scen na wyświetlaczu SSD1306 128×64 podłączonym przez I²C:

- SDA: GPIO 8
- SCL: GPIO 9
- adres: `0x3C`

Pokaz zaczyna się od zachowanej zimowej wioski z domkami, migoczącymi
gwiazdami i animowanym śniegiem. Następnie odtwarza przelot przez galaktyki,
fazy Księżyca i rozbłysk gamma-ray burst. Każda scena trwa 20 sekund;
animacje NASA są odtwarzane w 8 klatkach na sekundę. Klatki zostały
dopasowane do monochromatycznego OLED-a z użyciem stałego ditheringu Bayera,
żeby ograniczyć migotanie. Między scenami jest radialne przejście trwające
1,2 sekundy.

Aby ograniczyć ryzyko wypalenia pikseli, obraz przesuwa się co 2 minuty,
kontrast jest obniżony, a ekran wyłącza się na 10 sekund co 30 minut.

## Źródła animacji

- Zimowa bitmapa: Ashish (`ashish_y_794`), [OLED Display Animation Maker](https://www.oledanimationmaker.com/).
- [Flying Through Galaxies](https://svs.gsfc.nasa.gov/14950/) — NASA's
  Goddard Space Flight Center/Conceptual Image Lab.
- [Lunar Near and Far Side Phases](https://svs.gsfc.nasa.gov/14992/) —
  NASA/Goddard/Dan Gallagher.
- [Long Gamma-Ray Burst](https://svs.gsfc.nasa.gov/20378/) — NASA's
  Goddard Space Flight Center Conceptual Image Lab.

Zimowa bitmapa jest zapisana w `src/winter_frame.h`, a klatki NASA w
`src/space_animations.h`; źródłowe pliki wideo nie są wymagane do kompilacji
ani wgrywania.

Do przygotowania kolejnych materiałów można użyć
[OLED Display Animation Maker](https://www.oledanimationmaker.com/), który
przyjmuje GIF-y i krótkie filmy oraz pokazuje podgląd dla SSD1306.

## Wgranie programu

Otwórz projekt w VS Code z PlatformIO, podłącz ESP32-C3 SuperMini i uruchom:

```text
PlatformIO: Upload
```
