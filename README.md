# DrumRoom (fáze 1)

Reverb pro bicí: režimy Room / Plate / Gated, pre-delay, early reflections, FDN ocas,
transient duck, gate, low/high cut, damping, size, mix. Formáty: VST3 + AU (universal, Apple Silicon i Intel).

## Sestavení bez instalace čehokoli (GitHub Actions)

1. Na github.com si vytvoř nový (klidně privátní) repozitář.
2. Nahraj do něj **celý obsah této složky včetně skryté složky `.github`**
   (ve Finderu zobrazíš skryté soubory zkratkou Cmd+Shift+.).
3. Otevři záložku **Actions**, počkej na doběhnutí workflow "Build macOS" (cca 10 minut)
   a z posledního běhu stáhni artefakt **DrumRoom-macOS**.
4. Rozbal ho. Dostaneš `DrumRoom-vst3.zip` a `DrumRoom-au.zip`.

## Instalace na Macu

Rozbal zipy a zkopíruj:

- `DrumRoom.vst3` do `~/Library/Audio/Plug-Ins/VST3/`
- `DrumRoom.component` do `~/Library/Audio/Plug-Ins/Components/`

Plugin není podepsaný vývojářským certifikátem Apple, takže macOS ho může blokovat.
V Terminálu odstraň karanténu:

```
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/DrumRoom.vst3
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/DrumRoom.component
```

Ve Studiu One pak: Studio One > Options > Locations > VST Plug-ins > Reset Blacklist, a znovu proskenuj pluginy.
Plugin najdeš v Effects.

## Lokální sestavení (volitelné)

```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

## Poznámky

- Úrovně a zvuk jsou nastavené podle testu DSP; ladění po sluchu je očekávané.
- Změna parametrů Size a Mode mění délky zpoždění skokově, může to lehce lupnout (opraví se v další fázi).
