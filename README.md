# Time Remainder

**English** · [Русский](README.ru.md) · [Deutsch](README.de.md) · [Français](README.fr.md) · [Español](README.es.md) · [简体中文](README.zh-CN.md) · [日本語](README.ja.md)

A small Windows timer app. When a timer is due it can play a sound, run a command, show a notification, or open a window that waits for you.

The interface is built on [chrome_gui](https://github.com/L0LC0D3/chrome_gui). The program is a single `TimeRemainder.exe` with nothing to install.

## First start

The first time it runs (when there is no data file yet) the program asks for a language, then walks through the main screens. The tour ends with an optional 10-second timer. **Skip** or Esc leaves it at any point, and **Settings → Show the introduction again** brings it back.

## Using it

1. Press **New timer**.
2. Choose **When**: after a delay, on a date, every day, on chosen days, or again and again.
3. Choose what happens, then press **Save and start**.

The switch on a card turns a timer off and on. Click a card to change or delete it. **More options** holds volume, repeats, message, shell and working folder.

Closing the window keeps the program in the notification area, so timers still fire. Choose **Exit** from the tray icon's menu to quit.

| Key | Does |
| --- | --- |
| Ctrl+N | New timer |
| Ctrl+S | Save |
| F5 | Test the timer being edited |
| Esc | Stop the sound, or go back |

## Things to know

- Timers do not wake a sleeping computer. A missed timer runs when the program next sees it, unless **Run late if missed** is off (more than 90 seconds late counts as missed).
- Sounds: four built-in tones, or your own WAV, MP3, WMA, AAC, FLAC or MIDI file. See below for what happens when sound fails.
- Commands run with your user rights, through Command Prompt, PowerShell, or directly.
- Up to 150 timers.

## If sound fails

The program tries one way after another:

1. A file is read by Media Foundation, or as plain WAV, and sent to the classic Windows output (waveOut), or directly to the audio engine (WASAPI).
2. If that fails, the older Windows media player interface (MCI) plays the file. It gets five seconds to answer, so a stalled driver cannot freeze the timers.
3. If the file will not play at all, a built-in alarm tone sounds in its place.
4. If nothing can play, Windows' warning sound is requested, a notification is shown and the taskbar button flashes. A timer set to sound until stopped opens a window.

Sounds start about three quarters of a second after the timer fires: an inaudible lead-in gives sleeping outputs such as Bluetooth headphones time to wake, so the start is not cut off. MCI playback has no lead-in.

**History** records which way was used and what failed. At most the first five minutes of a file are held in memory, and longer files are played by MCI.

## Data

Settings and timers are stored in `time_remainder.ini` beside the program, with a log in `time_remainder.log`. If that folder cannot be written, they go to `%APPDATA%\TimeRemainder`. The file holds commands that will be run, so keep it where only you can write.

Command line: `--data <folder>` uses another data folder, and `--minimized` starts in the tray.

## Languages

English, Russian, German, French, Spanish, Simplified Chinese and Japanese are built in, and change at once in **Settings**. The translations have not been reviewed by native speakers.

To add a language or change a text, put a UTF-8 file such as `lang\uk.lang` beside the program and restart:

```
_name = Українська
_locale = uk-UA
cmd_new_timer = Новий таймер
```

Keys are the first column of [src/core/strings.inc](src/core/strings.inc). Anything left out shows in English. Keep `{0}` and `{1}` where the English text has them.

## Building

Needs Visual Studio with C++ (built with Visual Studio 2026) and CMake.

```powershell
./build.ps1
```

This builds, runs the tests, and puts the program in `dist\`.

## Layout

| Path | Holds |
| --- | --- |
| `src/core` | Scheduling, storage, languages, commands, sound |
| `src/ui` | The screens and the first-run tour |
| `tests` | Tests for `src/core` |
| `third_party/chrome_gui` | chrome_gui (MIT), with one fix noted in `VENDORED.txt` |

## License

MIT, see [LICENSE](LICENSE). chrome_gui in `third_party/chrome_gui` is also MIT and keeps [its own licence](third_party/chrome_gui/LICENSE).
