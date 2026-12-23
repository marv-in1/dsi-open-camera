# DSi Open Camera

**DSi Open Camera** ist eine unabhängige Open-Source-Reimplementierung einer
Kamera-App für den **Nintendo DSi** (nur DSi, kein DS/DS Lite). Sie hat **keine
Verbindung zu Nintendo**, und es werden **keinerlei Code, Grafiken, Sounds oder
sonstige Assets von Nintendo** verwendet oder dekompiliert — die gesamte
Implementierung wurde von Grund auf neu geschrieben (Clean-Room). Das
Funktionskonzept ist vom Original inspiriert, die Umsetzung ist komplett
eigenständig.

Namensgeber ist die Idee hinter **Open Camera** für Android (bekannte freie,
moderne Kamera-App) — rein namentlich, als Inspiration für „freie Kamera-App
auf proprietärer Hardware".

## Funktionen

- **Foto-Modus (M1):** Live-Vorschau (256×192) beider DSi-Kameras
  (Innen/Außen, umschaltbar), Aufnahme mit 640×480, Speicherung als
  DCIM-kompatible JPEG-Dateien (`/DCIM/100DSI00/IMG_xxxx.JPG`) auf der SD-Karte
  — am PC direkt lesbar.
- **Album (M2):** Moderne Dunkel-Übersicht mit Thumbnails (Raster), Vollbild-
  Ansicht (eigener JPEG-Decoder), Löschen mit Bestätigungsdialog.
- **Echtzeit-Filter (M3)** auf dem Live-Bild: Normal, Invertieren, Graustufen,
  Sepia, Posterize, Spiegeln, Welle (animiert).
- **Video (M4):** Videoaufnahme mit Ton (Mikrofon, 16 kHz mono) als
  **MJPEG-AVI** mit 14 fps (siehe „Video-Codec“ unten).
- **Modernes Interface:** flaches Dark-Theme, große Touch-Elemente, Tab- und
  Button-Navigation, Toast-Meldungen, Aufnahme-Blitz. Touch-first, zusätzlich
  Tastensteuerung (A = Auslöser, X = Kamera wechseln, Y = Filter, START = Album,
  B = zurück, L/R = Moduswechsel).

## Design

Kein Nachbau des Original-Interfaces, sondern ein zeitgemäßes, eigenständiges
UI: dunkler Hintergrund, Akzentblau, abgerundete Buttons, klare 8×8-Typografie.
**Dual-Screen-Layout:** Der obere Screen zeigt das Kamerabild in voller
Größe (bzw. im Album das angewählte Foto groß), der untere Touchscreen trägt
die komplette Bedienung — Tab-Leiste (FOTO / VIDEO / ALBUM), Live-Vorschau,
Shutter-Button (weißer Ring, beim Filmen rotes Quadrat), Kamera-Wechsel,
Filter-Auswahl, REC-Anzeige mit Timer und Toast-Meldungen. Alle Grafiken
werden zur Laufzeit von eigenem Code gezeichnet.

## Video-Codec: warum MJPEG?

H.264 ist auf dem DSi **nicht machbar**: Es gibt keinen Hardware-Encoder und
die CPU (ARM9, 133 MHz, ohne FPU) ist zu schwach für Software-Encoding in
Echtzeit. Deshalb zeichnet die App **MJPEG** (ein JPEG-Bild pro Frame) mit
**PCM-Ton** in einen **AVI-Container** (`/DCIM/100DSI00/MVI_xxxx.AVI`,
256×192 @ 14 fps, 16 kHz 16-bit mono). Das läuft auf der DSi-Homebrew-Hardware,
und die Dateien sind am PC direkt abspielbar (VLC, Windows, macOS) und mit
**ffmpeg** verlustfrei nach H.264 konvertierbar:

```bash
ffmpeg -i MVI_0001.AVI -c:v libx264 -crf 20 -preset medium -c:a aac MVI_0001.mp4
```

Technische Referenz für Aufnahme-Tempo und Mikrofon-Handling: **SNAP(lib)**
von Snap Camera (https://snap-camera.neocities.org/dev/snaplib.md), 24/14 fps
mit Mikrofon-Sound auf SD-Karte.

## Installation / Build

Voraussetzungen: [BlocksDS SDK](https://blocksds.skylyrac.net) (libnds),
Umgebungsvariable `BLOCKSDS` zeigt auf `<blocksds>/core`, z. B.:

```bash
export BLOCKSDS=/opt/blocksds/core
make            # erzeugt dsi-open-camera.nds
```

**Auf die Konsole:** Die fertige `dsi-open-camera.nds` auf die SD-Karte kopieren
und mit einem DSi-kompatiblen Launcher (z. B. **TwilightMenu++ / HBMenu**)
starten. Die App benötigt **DSi-Modus** (Zugriff auf Kameras, Mikrofon, den
erweiterten RAM und 133 MHz CPU-Takt — wird automatisch angefordert).

## Testen

**Emulator (z. B. melonDS):** DSi-Kameras und Mikrofon sind im Emulator
praktisch nicht verfügbar. Testbar sind UI/Ablauf, Album (Dateihandling auf
einem gemounteten SD-Image), Speicherpfade und Dateinamen. Kamera-/Video-
Funktionen müssen auf echter Hardware getestet werden.

**Testliste für echte DSi-Hardware:**

1. App startet im DSi-Modus, Vorschau erscheint (Außenkamera).
2. Kamera-Wechsel (Touch oder X): Innenkamera zeigt anderes Bild.
3. Foto aufnehmen (Touch-Shutter oder A): Blitz, Datei `IMG_0001.JPG` auf SD
   erscheint; am PC mit Bildbetrachter lesbar; Thumbnail im Album sichtbar.
4. Alle 7 Filter durchschalten (Touch rechts oder Y) — Live-Bild ändert sich.
5. Album: Raster, Blättern, Vollbildansicht, Löschen (JA/NEIN), Datei ist
   danach von SD entfernt.
6. Video: Aufnahme starten/stoppen, `MVI_0001.AVI` auf SD; am PC abspielbar
   (VLC) und mit ffmpeg nach H.264 konvertierbar (Befehl oben); Ton hörbar.
7. SD-Karten-Kompatibilität: verschiedene SD/SDHC-Karten testen, DCIM-Struktur
   am PC prüfen.
8. Mehrere Fotos/Videos hintereinander → Dateinummern laufen sauber hoch.

## Technik im Überblick

- **Plattform:** BlocksDS/libnds, ARM9, DSi-Modus (133 MHz via SCFG, voller
  DSi-RAM). Kamera-API: `cameraInit/cameraSelect/cameraStartTransfer`
  (Vorschau 256×192 YUV422 per NDMA, Capture 640×480). Mikrofon:
  `soundMicRecord` (Doppelpuffer, 12-bit→16-bit PCM).
- **Eigenentwickelt (Clean-Room):** komplettes UI-Rendering, YUV422→RGB
  (Integer-only, da die ARM9 keine FPU hat), **eigener Baseline-JPEG-Encoder
  und -Decoder** (ITU-T T.81 Annex K, fixed-point DCT, 4:4:4), eigener
  MJPEG-AVI-Container-Writer, Filter, Album-Logik.
- **Einzige externe Code-Quelle:** der 8×8-Bitmap-Font `font8x8`
  (Public Domain, Daniel Hepper / Marcel Sondaar), siehe `source/font8x8.h`.

## Credits

- [BlocksDS](https://blocksds.skylyrac.net) / libnds — SDK und DSi-APIs
- [Snap Camera / SNAP(lib)](https://snap-camera.neocities.org/dev/snaplib.md) —
  technische Referenz für Videoaufnahme mit Ton auf dem DSi
- font8x8 (Public Domain) — Bitmap-Font
- Inspiriert namentlich von der Android-App **Open Camera**

## Lizenz

Siehe [LICENSE](LICENSE). Diese Software steht in keiner Verbindung zu
Nintendo; Nintendo, Nintendo DSi und DSi Camera sind Marken ihrer jeweiligen
Eigentümer und werden hier ausschließlich zur Beschreibung der Zielplattform
referenziert.
