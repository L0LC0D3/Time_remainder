# Time Remainder

[English](README.md) · [Русский](README.ru.md) · **Deutsch** · [Français](README.fr.md) · [Español](README.es.md) · [简体中文](README.zh-CN.md) · [日本語](README.ja.md)

Eine kleine Timer-App für Windows. Wenn ein Timer fällig ist, kann er einen Ton abspielen, einen Befehl ausführen, eine Benachrichtigung zeigen oder ein Fenster öffnen, das auf Ihre Bestätigung wartet.

Die Oberfläche basiert auf [chrome_gui](https://github.com/L0LC0D3/chrome_gui). Das Programm ist eine einzige Datei `TimeRemainder.exe`; es muss nichts installiert werden.

## Erster Start

Beim ersten Start (solange es noch keine Datendatei gibt) fragt das Programm nach der Sprache und führt dann durch die wichtigsten Bildschirme. Am Ende kann man einen 10-Sekunden-Timer ausprobieren. **Überspringen** oder Esc beendet den Rundgang jederzeit, und **Einstellungen → Einführung erneut zeigen** startet ihn neu.

## Bedienung

1. Drücken Sie **Neuer Timer**.
2. Wählen Sie unter **Wann**: nach einer Wartezeit, an einem Datum, jeden Tag, an bestimmten Tagen oder immer wieder.
3. Legen Sie fest, was passieren soll, und drücken Sie **Speichern und starten**.

Der Schalter auf einer Karte schaltet den Timer aus und ein. Ein Klick auf die Karte ändert oder löscht ihn. Unter **Weitere Optionen** finden Sie Lautstärke, Wiederholungen, Nachricht, die Art der Befehlsausführung und den Arbeitsordner.

Nach dem Schließen des Fensters bleibt das Programm im Infobereich, und die Timer laufen weiter. Zum Beenden wählen Sie **Beenden** im Menü des Symbols.

| Taste | Wirkung |
| --- | --- |
| Strg+N | Neuer Timer |
| Strg+S | Speichern |
| F5 | Den bearbeiteten Timer testen |
| Esc | Ton stoppen oder zurück |

## Gut zu wissen

- Timer wecken einen schlafenden Computer nicht auf. Ein verpasster Timer läuft, sobald das Programm ihn bemerkt, außer **Verpasstes nachholen** ist ausgeschaltet (mehr als 90 Sekunden Verspätung gilt als verpasst).
- Töne: vier eingebaute Signale oder eine eigene Datei (WAV, MP3, WMA, AAC, FLAC oder MIDI). Was bei Tonproblemen passiert, steht unten.
- Befehle laufen mit Ihren Benutzerrechten, über die Eingabeaufforderung, PowerShell oder direkt.
- Höchstens 150 Timer.

## Wenn der Ton ausfällt

Das Programm probiert nacheinander mehrere Wege:

1. Die Datei wird mit Media Foundation oder als einfache WAV-Datei gelesen und über die klassische Windows-Ausgabe (waveOut) oder direkt an die Audio-Engine (WASAPI) gesendet.
2. Gelingt das nicht, spielt die ältere Windows-Multimediaschnittstelle (MCI) die Datei ab. Sie hat fünf Sekunden Zeit zu antworten, damit ein hängender Treiber die Timer nicht blockiert.
3. Lässt sich die Datei gar nicht abspielen, ertönt stattdessen ein eingebauter Weckton.
4. Kann nichts abgespielt werden, wird der Windows-Warnton angefordert, eine Benachrichtigung gezeigt und die Schaltfläche in der Taskleiste blinkt. Ein Timer, der bis zum Stoppen klingeln soll, öffnet ein Fenster.

Der Ton beginnt etwa eine Dreiviertelsekunde nach dem Auslösen: Ein unhörbarer Vorlauf gibt schlafenden Ausgabegeräten wie Bluetooth-Kopfhörern Zeit zum Aufwachen, damit der Anfang nicht abgeschnitten wird. Die Wiedergabe über MCI hat keinen Vorlauf.

Der **Verlauf** zeigt, welcher Weg benutzt wurde und was fehlgeschlagen ist. Höchstens die ersten fünf Minuten einer Datei werden in den Speicher geladen; längere Dateien spielt MCI ab.

## Daten

Einstellungen und Timer liegen in `time_remainder.ini` neben dem Programm, das Protokoll in `time_remainder.log`. Ist dieser Ordner nicht beschreibbar, werden sie unter `%APPDATA%\TimeRemainder` gespeichert. Die Datei enthält Befehle, die ausgeführt werden; bewahren Sie sie also dort auf, wo nur Sie schreiben können.

Befehlszeile: `--data <Ordner>` verwendet einen anderen Datenordner, `--minimized` startet im Infobereich.

## Sprachen

Englisch, Russisch, Deutsch, Französisch, Spanisch, vereinfachtes Chinesisch und Japanisch sind eingebaut. Die Sprache wird beim ersten Start gewählt und lässt sich jederzeit in der Liste **Einstellungen → Sprache** ändern, sofort und ohne Neustart. Die Übersetzungen wurden nicht von Muttersprachlern geprüft.

Um eine Sprache hinzuzufügen oder einen Text zu ändern, legen Sie eine UTF-8-Datei wie `lang\uk.lang` neben das Programm und starten es neu:

```
_name = Українська
_locale = uk-UA
cmd_new_timer = Новий таймер
```

Die Schlüssel stehen in der ersten Spalte von [src/core/strings.inc](src/core/strings.inc). Was fehlt, erscheint auf Englisch. Behalten Sie `{0}` und `{1}` dort bei, wo der englische Text sie enthält.

## Erstellen

Benötigt Visual Studio mit C++ (erstellt mit Visual Studio 2026) und CMake.

```powershell
./build.ps1
```

Das Skript baut das Programm, führt die Tests aus und legt das Ergebnis in `dist\` ab.

## Aufbau

| Pfad | Inhalt |
| --- | --- |
| `src/core` | Zeitplanung, Speicherung, Sprachen, Befehle, Ton |
| `src/ui` | Die Bildschirme und der Rundgang beim ersten Start |
| `tests` | Tests für `src/core` |
| `third_party/chrome_gui` | chrome_gui (MIT) mit einer in `VENDORED.txt` beschriebenen Korrektur |

## Lizenz

MIT, siehe [LICENSE](LICENSE). chrome_gui in `third_party/chrome_gui` steht ebenfalls unter MIT und behält [seine eigene Lizenz](third_party/chrome_gui/LICENSE).
