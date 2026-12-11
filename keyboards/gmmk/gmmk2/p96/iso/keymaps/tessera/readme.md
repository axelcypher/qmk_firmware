# GMMK 2 P96 ISO – Keymap `tessera`

Eigene Firmware für die GMMK 2 Full Size (96 %, ISO): VIA, eigene Effekte und Tessera als
RGB-Steuerung über USB. Löst die Keymap `via_signal` (SignalRGB-Modul) ab.

## Was sie kann

- **Tessera steuert das Licht direkt** über Raw HID (Tesseras Modul `tessera_rgb.c`, Protokoll
  0xE0–0xE3 neben VIA). Tessera liest die LED-Positionen aus der Firmware; `layout_file` in der
  Tessera-Konfiguration ist nicht mehr nötig. Ohne Bild von Tessera für 2,5 s
  (`TESSERA_RGB_TIMEOUT`) zeigt die Tastatur wieder ihren eigenen Effekt. Die Helligkeit der
  Tastatur (Fn+Num+/Num−) gilt auch für Tesseras Bild, zusätzlich zu `brightness` in Tessera.
- **Eigene Effekte:** Wave, Wave + Press Halo, Wave + Press Ripple. Halo bzw. Ripple der
  gewählten Variante liegen auch über Tesseras Bild und laufen mit der Bildrate der Tastatur
  (unter SignalRGB nur, wenn ein Paket kam: daher der Lag beim Tippen).
- **Licht aus bei ausgeschaltetem PC:** Die Tastatur leuchtet nur, solange der PC sie per USB
  konfiguriert hat. Im USB-Suspend (Standby), ohne Anmeldung (Strom bei ausgeschaltetem PC) und
  nach einem Bus-Reset ohne neue Anmeldung bleiben alle LEDs aus (`RGB_MATRIX_SLEEP` plus Abfrage
  des USB-Zustands in `housekeeping_task_user`).
- **Lock-Anzeigen:** Caps Lock an = grün, Num Lock aus = rot, über Effekt und Tessera.

## Belegung der Fn-Ebene

| Fn + | Funktion |
| --- | --- |
| Num | Rechner |
| Esc | Bootloader (Flash-Modus) |
| ^ | Tastatur neu starten |
| F1 / F2 | Arbeitsplatz / Browser-Startseite |
| F5 / F6 / F7 / F8 | vorheriger Titel / Play-Pause / nächster Titel / Stopp |
| F9 / F10 / F11 | leiser / lauter / stumm |
| Bild↑ / Bild↓ | Effekt zurück / weiter (Wave, Halo, Ripple) |
| Num+ / Num− | Helligkeit hoch / runter |
| Y / X | Sättigung hoch / runter |
| C / V | Effekt langsamer / schneller |

## VIA

`gmmk2_p96_iso_tessera_via_definition.json` ist die VIA-Definition dieser Keymap: Belegung plus Menü „Beleuchtung“ (Effekt,
Helligkeit, Farben und Tempo von Wave, Halo und Ripple). In VIA unter Settings „Show Design tab“
einschalten, im Tab Design „Load Draft Definition“ und diese Datei laden. Änderungen speichert die
Tastatur selbst (Befehl „custom save“). Die Tastenpositionen stammen aus `keyboard.json` der
Tastatur (Matrix `Zeile,Spalte` je Taste).

Das Menü für die eigenen Effekte (Kanal 0) bleibt kompatibel zur bisherigen VIA-Definition.
`VIA_FX_MODE` liefert 2 (Wave), 3 (Wave + Halo) oder 5 (Wave + Ripple); die früheren
SignalRGB-Einträge 0, 1 und 4 wählen die passende Wave-Variante.

Nach dem Flashen setzt die Tastatur zurück: VIA lädt die Belegung aus dieser Keymap (VIA erkennt
neue Firmware am Build-Datum), und die Effekt-Einstellungen (Farben, Tempo, Variante) gehen auf
die Standardwerte, weil der Speicherblock größer geworden ist (vorher wurden Ripple-Breite und
-Tempo nie gespeichert).

## Bauen und Flashen

```sh
qmk compile -kb gmmk/gmmk2/p96/iso -km tessera
qmk flash gmmk_gmmk2_p96_iso_tessera.bin   # dann Fn+Esc drücken
```

Bootloader auch durch Halten von Esc beim Einstecken (löscht dabei die gespeicherten
Einstellungen).

## Herkunft von `tessera_rgb.c` / `tessera_rgb.h`

Unveränderte Kopie aus tessera-wm, Ordner `firmware/qmk` (Stand `50ac284`, Branch `dev`).
Doku: `docs/rgb.md`, Abschnitt „A QMK keyboard“. Das Modul gibt seine Farben nicht heraus;
`keymap.c` liest deshalb die Set-LEDs-Berichte mit (`tessera_copy_frame`), um Halo/Ripple über
Tesseras Bild zu legen. Bei einer neuen Protokollversion beide Dateien neu kopieren und
`tessera_copy_frame` abgleichen.
