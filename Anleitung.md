# ScreenShift

[Deutsche Übersicht](README.de.md) · [English guide](README.en.md) · [Download für Windows 11 x64](https://github.com/MeaChrome/ScreenShift/releases/latest)

ScreenShift wechselt auf einem erweiterten Windows-Desktop mit einem Klick die Primäranzeige. Zwei Profile verbinden Bildschirm, Soundausgang und optionale Bildmodi. Die App für Windows 11 x64 benötigt keine Installation und keine Qt-Laufzeit.

## Erste Schritte

1. ZIP entpacken und `ScreenShift.exe` starten. Bildschirm und gegebenenfalls Receiver einschalten. Windows muss die Anzeigen im Modus **Erweitern** erkennen.
2. Über das **Zahnrad** links neben „Minimieren“ die **Optionen** öffnen und unter **Büro** und **Wohnzimmer** jeweils eine andere Anzeige zuordnen. Der Soundausgang darf für beide Profile gleich sein. **Unverändert lassen** behält den aktuellen Ausgang bei. Über den Stift auf einer Profilkarte lassen sich Name und Symbol ändern.
3. **Auflösung**, **Bildwiederholfrequenz** und **Windows HDR** stehen zunächst auf **Beibehalten**. Für eine bestimmte Kombination zuerst die Auflösung und dann die gewünschte Frequenz auswählen. **Speichern** übernimmt die Einstellungen. Der Bildschirmmodus ändert sich erst beim Profilwechsel.
4. Zum Wechseln auf die gewünschte Karte klicken. Der grüne Haken markiert die Primäranzeige. Stift und HDR-Schalter arbeiten unabhängig von der Karte. **Fenster auf Primäranzeige verschieben** sammelt Fenster auch ohne Profilwechsel.

Die App schaltet keinen Bildschirm aus. Sie prüft ausgewählte Bildmodi vor dem Anwenden. Bei nicht unterstützten Kombinationen die Angaben in den Profiloptionen prüfen. Für Änderungen gibt es keinen automatischen Rückschalt-Countdown. Nach einem Fehler können bereits angewandte Änderungen aktiv bleiben.

## Allgemein

ScreenShift übernimmt die Akzentfarbe, den Hell- oder Dunkelmodus der Taskleiste und die Transparenzeinstellung des aktuellen Windows-Kontos. Bei getrennten Modi für Windows und Apps gilt der Windows-Modus. Änderungen unter **Einstellungen → Personalisierung → Farben** werden im laufenden Betrieb übernommen. Bei aktiven Kontrastdesigns verwendet ScreenShift die Windows-Kontrastfarben. Die Stärke des Acryleffekts in Hauptfenster und Tray-Menü ist an das Windows-Startmenü angelehnt. Windows kann eine deckende Ersatzfarbe anzeigen.

- **Fenster mitnehmen** verschiebt zugängliche Fenster auf die Primäranzeige. **Fensterpositionen merken** erfasst beim Verlassen der Primäranzeige die Position, Größe und Maximierung der dort geöffneten Fenster. Beim Zurückwechseln werden sie innerhalb der verfügbaren Arbeitsfläche wiederhergestellt. Die Daten bleiben im Arbeitsspeicher der laufenden App. Geschlossene Programme werden nicht neu gestartet.
- **Mauszeiger zentrieren** setzt den Zeiger beim Wechsel in die Mitte der neuen Primäranzeige.
- **Fensterposition** bietet **Zentriert** oder **Unten rechts**. Unten rechts ist das Hauptfenster mit 20 logischen Pixeln Abstand zur nutzbaren Arbeitsfläche verankert. Bei 150 % Skalierung sind das 30 Bildschirmpixel. Die Taskleiste bleibt frei.
- **Audioausgang wechseln** übernimmt beim Profilwechsel den zugeordneten Ausgang. Das Kanalformat bleibt dem jeweiligen Windows-Gerät überlassen.
- **Mit Windows starten** und **Minimiert im Tray starten** sind unabhängig und anfänglich aus. Die Sprache lässt sich unter **Optionen → Allgemein → Sprache** umstellen.

**X** und **Minimieren** legen das Hauptfenster im Infobereich ab. Linksklick oder ein erneuter manueller Start öffnet es wieder. Rechtsklick bietet die Profile, die Fensterfunktion und **Schließen** mit rotem X. Nur der letzte Eintrag beendet ScreenShift vollständig. Ohne verfügbaren Infobereich beendet das X die App.

## Bild und Sound

Die Auflösung und die auf ganze Hz gerundete Frequenz stammen aus der aktiven Windows-Anzeigekonfiguration. Die Liste der Bildmodi stammt vom Treiber. Der HDR-Schalter steuert die einzelne Anzeige direkt und zeigt die Windows-Schalterstellung. Die App prüft auch den aktiven Farbmodus.

## G-Sync/FreeSync

Ein grüner Haken zeigt ein positives Treibersignal, ein rotes Kreuz ein negatives und ein grauer Strich einen unbekannten Zustand. Pro Bildschirm zählt der Grafiktreiber am jeweiligen Anschluss.

- **NVIDIA** meldet über [NVAPI](https://docs.nvidia.com/nvapi/group__dispcontrol.html) den VRR-Modus des Bildschirms (`bIsDisplayInVRRMode`). Das gilt auch für kompatible Adaptive-Sync-Geräte.
- **AMD** meldet über [ADL2_Display_FreeSyncState_Get](https://gpuopen-librariesandsdks.github.io/adl/display_8h.html) die Einstellung für Spiele (`ADL_FREESYNC_USECASE_GAMING`, Bitmaske `0x4`). Der Switcher ordnet den Windows-Anzeigenamen einem verbundenen und zugeordneten Ausgang zu. Fehlt der Treiber oder ist die Zuordnung mehrdeutig, bleibt das Symbol grau. Der AMD-Pfad wurde mit simulierten Treiberantworten geprüft. Ein Test auf einer Radeon steht aus.

Die Anzeige überwacht keine Spiele.

## Ton

Die Auswahlliste stellt die Standardausgabe für Medien und Systemton ein. Der Kommunikationsausgang bleibt unangetastet. Manche laufenden Anwendungen behalten ihren bisherigen Ausgang. Die hervorgehobene Schaltfläche zeigt Stereo oder 5.1 anhand des Windows-Geräteformats an.

**Stereo** und **5.1** fordern ein PCM-Format mit unveränderter Abtastrate und Bittiefe an. Die App prüft die 5.1-Unterstützung des aktuellen Geräts. Die App prüft vor der Änderung die Treiberunterstützung und liest das Ergebnis zurück. Das Setzen nutzt die undokumentierte Windows-Schnittstelle IPolicyConfig. Bei Fehlern über das Reglersymbol neben **5.1** das Wiedergabegerät auswählen und **Konfigurieren** öffnen. Die Lautsprecherzuordnung lässt sich dort auch testen. Der Ton kann beim Formatwechsel kurz aussetzen.

## Einstellungen und Grenzen

ScreenShift speichert Profile und Optionen lokal in `HKCU\Software\MonitorTVSwitcher\MonitorTVSwitcher` als `screenShiftProfiles`. Liegt dieser Wert noch nicht vor, liest die App die bisherigen Zuordnungen und Namen aus der nativen Vorgängerversion ein. Auf einem neuen PC sind die Profile frei. Der Autostart verwendet den Eintrag `ScreenShift` unter `HKCU\Software\Microsoft\Windows\CurrentVersion\Run`. Vor dem Verschieben der EXE den Autostart deaktivieren und danach bei Bedarf wieder aktivieren.

Vollbildspiele, Fenster mit erhöhten Rechten und manche Spezialfenster lassen sich unter Umständen nicht verschieben. Versteckte Fenster, Werkzeugfenster und andere virtuelle Desktops werden übersprungen. Getrennte Geräte behalten ihre Zuordnung. Nach einem Anschluss- oder Treiberwechsel kann eine neue Zuordnung notwendig sein.

## Entwicklung

Unter Windows 11 x64 mit Visual Studio 2022, C++-Buildtools, aktuellem Windows SDK (10.0.26100 oder neuer), CMake und Ninja im Projektordner `.\build.cmd` ausführen. Das Skript baut die native Win32-Oberfläche mit statisch eingebundener C++-Laufzeit, führt CTest aus und kopiert die EXE nach `dist\ScreenShift.exe`. Eine bereits laufende Version vor dem Austausch über das Tray schließen. Mit `.\build.cmd test` entfällt der Kopierschritt.

- `--tray` startet im Infobereich.
- `--test` prüft die Dialoge und internen Funktionen ohne Gerätewechsel.
- `--test-tray` prüft zusätzlich den Windows-Infobereich und die Klickflächen.
- `--test-colors` zeigt kurz das Hauptfenster und das Tray-Menü vor einer Kontrastfläche. Es prüft die Farben über einem weißen und einem schwarzen Hintergrund und schreibt die Messwerte in `color-test.txt` im Arbeitsverzeichnis.
- `--diagnose`, `--diagnose-de` und `--diagnose-en` prüfen Hardware und Anzeigemodi ohne Umschaltung. Sie ersetzen `diagnose.txt`, `preview.png`, `options.png`, `office.png`, `living.png`, `menu.png` und `rename.png` im aktuellen Arbeitsverzeichnis. Diese Dateien können lokale Gerätenamen und Profilnamen enthalten. Vor einer Veröffentlichung prüfen.
