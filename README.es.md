# Time Remainder

[English](README.md) · [Русский](README.ru.md) · [Deutsch](README.de.md) · [Français](README.fr.md) · **Español** · [简体中文](README.zh-CN.md) · [日本語](README.ja.md)

Una pequeña aplicación de temporizadores para Windows. Cuando llega la hora, un temporizador puede reproducir un sonido, ejecutar un comando, mostrar una notificación o abrir una ventana que espera su respuesta.

La interfaz está hecha con [chrome_gui](https://github.com/L0LC0D3/chrome_gui). El programa es un único archivo `TimeRemainder.exe`, sin nada que instalar.

## Primer inicio

La primera vez que se ejecuta (cuando aún no hay archivo de datos), el programa pide el idioma y luego recorre las pantallas principales. El recorrido termina con un temporizador de prueba opcional de 10 segundos. **Omitir** o Esc lo cierran en cualquier momento, y **Ajustes → Ver la introducción otra vez** lo vuelve a mostrar.

## Uso

1. Pulse **Nuevo temporizador**.
2. Elija en **Cuándo**: tras un tiempo, en una fecha, cada día, ciertos días o repetidamente.
3. Elija qué debe ocurrir y pulse **Guardar e iniciar**.

El interruptor de cada tarjeta apaga y enciende el temporizador. Haga clic en la tarjeta para cambiarlo o eliminarlo. En **Más opciones** están el volumen, las repeticiones, el mensaje, la forma de ejecutar el comando y la carpeta de trabajo.

Al cerrar la ventana, el programa sigue en el área de notificación y los temporizadores continúan. Para salir, elija **Salir** en el menú del icono.

| Tecla | Acción |
| --- | --- |
| Ctrl+N | Nuevo temporizador |
| Ctrl+S | Guardar |
| F5 | Probar el temporizador que se está editando |
| Esc | Detener el sonido o volver atrás |

## Conviene saber

- Los temporizadores no despiertan un equipo suspendido. Un temporizador omitido se ejecuta en cuanto el programa lo detecta, salvo que **Ejecutar tarde si se omite** esté desactivado (más de 90 segundos de retraso cuenta como omitido).
- Sonidos: cuatro tonos integrados o su propio archivo WAV, MP3, WMA, AAC, FLAC o MIDI. Más abajo se explica qué ocurre si falla el sonido.
- Los comandos se ejecutan con sus permisos de usuario, mediante el símbolo del sistema, PowerShell o directamente.
- Hasta 150 temporizadores.

## Si falla el sonido

El programa prueba varios métodos, uno tras otro:

1. El archivo se lee con Media Foundation, o como WAV simple, y se envía a la salida clásica de Windows (waveOut) o directamente al motor de audio (WASAPI).
2. Si eso falla, la antigua interfaz multimedia de Windows (MCI) reproduce el archivo. Tiene cinco segundos para responder, para que un controlador bloqueado no detenga los temporizadores.
3. Si el archivo no se puede reproducir de ningún modo, suena en su lugar una alarma integrada.
4. Si no se puede reproducir nada, se solicita el sonido de advertencia de Windows, se muestra una notificación y parpadea el botón de la barra de tareas. Un temporizador configurado para sonar hasta detenerlo abre una ventana.

El sonido empieza unas tres cuartas partes de segundo después de activarse el temporizador: una entrada inaudible da tiempo a que despierten las salidas en reposo, como los auriculares Bluetooth, para que no se corte el principio. La reproducción mediante MCI no tiene esa entrada.

El **Historial** registra qué método se usó y qué falló. Como máximo se cargan en memoria los primeros cinco minutos de un archivo; los archivos más largos los reproduce MCI.

## Datos

Los ajustes y temporizadores se guardan en `time_remainder.ini` junto al programa, y el registro en `time_remainder.log`. Si no se puede escribir en esa carpeta, van a `%APPDATA%\TimeRemainder`. El archivo contiene comandos que se ejecutarán, así que guárdelo donde solo usted pueda escribir.

Línea de comandos: `--data <carpeta>` usa otra carpeta de datos y `--minimized` inicia en el área de notificación.

## Idiomas

Incluye inglés, ruso, alemán, francés, español, chino simplificado y japonés. El idioma se elige en el primer inicio y se puede cambiar en cualquier momento en la lista **Ajustes → Idioma**, al instante y sin reiniciar. Las traducciones no han sido revisadas por hablantes nativos.

Para añadir un idioma o cambiar un texto, coloque junto al programa un archivo UTF-8 como `lang\uk.lang` y reinícielo:

```
_name = Українська
_locale = uk-UA
cmd_new_timer = Новий таймер
```

Las claves son la primera columna de [src/core/strings.inc](src/core/strings.inc). Lo que falte se muestra en inglés. Conserve `{0}` y `{1}` donde aparezcan en el texto en inglés.

## Compilación

Requiere Visual Studio con C++ (compilado con Visual Studio 2026) y CMake.

```powershell
./build.ps1
```

El script compila el programa, ejecuta las pruebas y deja el resultado en `dist\`.

## Estructura

| Ruta | Contenido |
| --- | --- |
| `src/core` | Programación, almacenamiento, idiomas, comandos, sonido |
| `src/ui` | Las pantallas y el recorrido del primer inicio |
| `tests` | Pruebas de `src/core` |
| `third_party/chrome_gui` | chrome_gui (MIT), con una corrección anotada en `VENDORED.txt` |

## Licencia

MIT, véase [LICENSE](LICENSE). chrome_gui, en `third_party/chrome_gui`, también es MIT y conserva [su propia licencia](third_party/chrome_gui/LICENSE).
