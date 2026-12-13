# DrumRoom

Reverb pro bicí s modelem místnosti a dvěma mikrofony. Formáty: VST3 + AU (universal, Apple Silicon i Intel).

## Co umí

- **Místnost:** rozměry (šířka, hloubka, výška) a pohltivost stěn. Z nich se počítá doba dozvuku (Sabine + útlum vzduchu)
  i hlasitost difuzního pole. Rychlý výběr přes presety (obývák, studio, kabinka, koupelna, garáž, hala, katedrála...).
- **Kit a mikrofony:** v půdorysu přetahuj bicí (KIT) a mikrofony A a B, kroužkem otáčej směr mikrofonu.
  Každý mikrofon má charakteristiku: Omni, Wide cardioid, Cardioid, Hypercardioid, Figure-8.
- **Early reflections:** metoda zdrojových obrazů (až 4 odrazy, 3D, včetně podlahy a stropu),
  každý odraz s vlastním zpožděním, útlumem podle vzdálenosti, stěn a charakteristiky mikrofonu.
  Mikrofon A jde do levého kanálu, mikrofon B do pravého.
- **Pozdní ocas:** 8řádková FDN, délka a hlasitost odvozená z místnosti. Knoflík DECAY ji násobí.
- **Pro bicí:** Duck (reverb se při úderu stáhne), Gate (režim Gated), Pre-delay, Low/High cut, Damping,
  Direct (přímý zvuk zachycený mikrofony, tedy efekt vzdálenosti mikrofonu), Mix.
- **Vizualizace:** půdorys s paprsky prvních odrazů a tvary charakteristik, zobrazení early reflections obou mikrofonů
  (v dB), obálka ocasu s živým rozsvěcením podle signálu.

Režimy: **Room** (plný model), **Plate** (hustší ocas, útlum odrazů), **Gated** (gate uřízne ocas po čase GATE).

## Sestavení bez instalace čehokoli (GitHub Actions)

1. Nahraj všechny soubory do repozitáře na GitHubu (včetně `Source/DSP/RoomModel.h`).
2. Záložka **Actions** → běh **Build macOS** → dole v sekci **Artifacts** stáhni **DrumRoom-macOS**.
3. Rozbal `DrumRoom-vst3.zip` a `DrumRoom.vst3` dej do `~/Library/Audio/Plug-Ins/VST3/`.
4. Odstraň karanténu:
   `xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/DrumRoom.vst3`
5. Ve Studiu One Reset Blacklist a nový scan.

Staré projekty s fází 1 si parametry nepřevezmou, vlož plugin do projektu znovu.

## Lokální sestavení (volitelné)

```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```
