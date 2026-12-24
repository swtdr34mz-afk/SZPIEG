# HANDOFF - SZPIEG

## Stand (17.12.2026)
- Engine (dsp/Szpieg.*): Kinderklavier-Ton (wenige Teiltöne, Loop-Brummen, 6 bit bei 11 kHz), 4 Stimmen mit Klick beim Stehlen,
  Rauschen + Brummen (dunkel, ohrenschonend), Kabel (Knacken/Aussetzer bis ganz drin, rutscht wieder raus),
  6 AA-Zellen (alle oder nichts, Entladung ~25 min, Durchhängen), geht zufällig aus (POWER holt es zurück),
  5 tote + 3 hängende Tasten pro Instanz (Seed im Projekt), Gehörschutz -3 dBFS, nichts über ~5 kHz. Tests: tests/engine_tests.cpp.
- GUI (src/PluginEditor.*): 1997-Skin (700x236, 216 Farben, Bayer-Dither, grobe Pixel hochskaliert). Vorne: Gerät, Laufschrift
  mit den einzigen Hinweisen, Kabel links zum Ziehen, Tasten klickbar. Hinten: Fach mit Deckel, Batteriepackung.
- Nur ein Host-Parameter: VOLUME (Panel-Knöpfe tun nichts; Rechtsklick auf VOL = MIDI Learn). Keine Presets (ein Sound).
- Bild: SzpiegShot (siehe README); Bilder in docs/.

## Release
- v1.0 am 17.12.2026 raus (Windows, Mac inkl. .pkg, Linux). Homepage-Karte + Manual (manuals/szpieg) online, in P0RT4L.
- Nach swtdr34mz' Hören: Rauschen ~12 dB leiser, Knistern seltener/leiser.
- Discord-Post ging vor den Windows-Dateien raus (erster Release ohne Rückfall); Schutz fürs Homepage-Tool vorgeschlagen, wartet auf swtdr34mz' OK.

## Offen
- Nichts Dringendes. Icon-Farbe #c9a8ff noch nicht in swtd-common tools/icon/colours.txt eingetragen.

## Nächster Schritt
Rückmeldungen von Usern abwarten.
