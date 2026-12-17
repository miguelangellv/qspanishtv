# QSpanishTV

Televisión española en directo desde el escritorio, escrita en C++ con **Qt
Widgets** para Qt 6. La aplicación carga cada canal desde un **plugin
independiente**: para añadir canales nuevos no hay que recompilar ni reiniciar
QSpanishTV. Incluye una ventana Picture-in-Picture integrada con KDE.

![QSpanishTV](assets/icons/app.svg)

## Canales incluidos

La aplicación incluye tres plugins y 19 canales en total.

El plugin `qspanishtv_atresplayer` ofrece los directos gratuitos de Atresplayer:

- Antena 3
- laSexta
- Neox
- Nova
- Mega
- Atreseries

Las señales de Atresplayer llevan un token temporal ligado a la IP, así que el
plugin resuelve la URL en cada reproducción en lugar de guardarla.

El plugin `qspanishtv_rtve` ofrece los canales públicos de RTVE:

- La 1
- La 2
- Canal 24 horas
- Teledeporte
- Clan

Las señales se emiten desde `rtvelivestream.rtve.es`. El plugin consulta además
la API de directos de RTVE para mostrar el programa en emisión y una imagen de
portada; si la API falla, el canal se reproduce igualmente.

El plugin `qspanishtv_autonomicas` reúne televisiones públicas autonómicas:

- TV3 y 3Cat Info (Cataluña)
- ETB 1 y ETB 2 (País Vasco)
- Canal Sur y Canal Sur 2 (Andalucía)
- Telemadrid (Madrid)
- CMM TV (Castilla-La Mancha)

CMMPlay publica una URL firmada con una validez de pocas horas, por lo que el
plugin la resuelve en cada reproducción a partir de la página oficial. El resto
de canales autonómicos usan una URL fija; la de Telemadrid es una URL firmada de
larga duración, así que si la cadena la renueva habrá que actualizarla en
`plugins/autonomicas/AutonomicasPlugin.cpp`.

### Canales no incluidos

Los canales de Mediaset (Telecinco, Cuatro, Boing, Divinity, Energy, FDF y Be
Mad) no están disponibles: Mitele protege sus directos con Widevine, un DRM que
el backend FFmpeg de Qt Multimedia no puede descifrar.

Algunas cadenas limitan la emisión a España. Si se abren desde otro país, el
reproductor puede mostrar un error o un mensaje de contenido no disponible.

## Requisitos

- Linux con Qt 6.10 o superior. Probado con Qt 6.12.1 en CachyOS / KDE Plasma 6
  sobre Wayland.
- Módulos Qt: Core, Gui, Widgets, Network, Multimedia, MultimediaWidgets, Svg y
  DBus (D-Bus solo se usa en Linux; en Windows y macOS el PiP funciona con la
  ventana flotante estándar de Qt).
- CMake 3.24+, un compilador con C++20 y el backend FFmpeg de Qt Multimedia.

Las releases oficiales incluyen binarios para Windows x64 y macOS universal
(x86_64 y arm64), por lo que no hace falta compilar ni instalar Qt en esas
plataformas.

En Arch / CachyOS:

```bash
sudo pacman -S --needed base-devel cmake ninja qt6-base qt6-multimedia qt6-svg \
    qt6-tools
```

## Compilar y ejecutar

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/qspanishtv
```

El ejecutable queda en `build/qspanishtv` y los plugins en
`build/plugins/libqspanishtv_atresplayer.so`,
`build/plugins/libqspanishtv_rtve.so` y
`build/plugins/libqspanishtv_autonomicas.so`. El gestor de plugins busca junto
al ejecutable, en las rutas de instalación y en la carpeta de usuario, por lo
que en desarrollo no hace falta instalar nada.

Para instalar:

```bash
sudo cmake --install build
```

Instala el binario en `/usr/local/bin`, los plugins en
`/usr/local/lib/qspanishtv/plugins`, el archivo `.desktop`, el icono y el script
de KWin.

### Paquete para Arch Linux

El repositorio incluye un `PKGBUILD` preparado para Arch Linux y derivadas
(CachyOS, Manjaro, EndeavourOS...):

```bash
./make-arch-package.sh
```

El script crea el tarball de fuentes, compila con CMake/Ninja y ejecuta
`makepkg -si`, que instala el paquete con pacman. La compilación enlaza
**dinámicamente** contra la Qt 6 del sistema (`qt6-base`, `qt6-multimedia` y
`qt6-svg`); no se descarga ni se embebe una Qt estática, de modo que los
plugins comparten el mismo runtime Qt que la aplicación.

El paquete instala el lanzador en `/usr/share/applications/qspanishtv.desktop`
y el icono en `/usr/share/icons/hicolor/scalable/apps/qspanishtv.svg`, así que
QSpanishTV aparece en el menú de aplicaciones de KDE, GNOME, Xfce y demás
escritorios, junto al resto de aplicaciones multimedia. Los plugins quedan en
`/usr/lib/qspanishtv/plugins` y el script de PiP en
`/usr/share/qspanishtv/kwin`.

Si prefieres construir el paquete sin instalarlo:

```bash
./make-arch-package.sh --no-install
```

Al terminar, el script indica la ruta del `.pkg.tar.zst` generado.

## Interfaz

La interfaz sigue el lenguaje visual de **Breeze**, el tema de KDE Plasma:

- Paleta Breeze Dark, con superficies neutras y el azul de selección de Plasma
  (`#3daee9`) como color de acento.
- La familia tipográfica es la del escritorio (Noto Sans en una instalación
  estándar de KDE).
- Menús, tooltips y barras de desplazamiento usan el estilo nativo Breeze
  cuando el plugin `breeze6` está instalado; si no, se recurre a Fusion.
- Esquinas compactas (4–6 px), botones planos y tarjetas sin halos ni
  degradados decorativos, como en Dolphin, Discover o Ajustes del sistema.

## Plugins de canales

Un plugin es una biblioteca compartida que implementa `IChannelPlugin`
(`src/plugins/ChannelPluginInterface.h`). El ABI es:

```cpp
#define QSPANISHTV_CHANNEL_PLUGIN_IID "org.qspanishtv.ChannelPlugin/1.0"

class IChannelPlugin
{
public:
    virtual QString pluginId() const = 0;
    virtual QString pluginName() const = 0;
    virtual QString pluginVersion() const = 0;
    virtual QString pluginDescription() const = 0;
    virtual QList<ChannelInfo> channels() const = 0;

    virtual void resolveStream(const QString &channelId,
                               QNetworkAccessManager *network,
                               std::function<void(const QVariantMap &stream)> onSuccess,
                               std::function<void(const QString &error)> onError) = 0;

    virtual void cancelPendingRequests() {}
};
```

`resolveStream()` es asíncrono. El plugin debe llamar exactamente a uno de los
callbacks. El mapa que se entrega en `onSuccess` admite, como mínimo:

| Clave      | Tipo   | Descripción                                   |
|------------|--------|-----------------------------------------------|
| `url`      | string | URL reproducible (HLS, DASH, etc.). Obligatoria. |
| `mimeType` | string | Tipo MIME de la fuente, si se conoce.         |
| `title`    | string | Título del programa en emisión.               |
| `poster`   | string | URL de una imagen de fondo.                   |
| `variantsAreMuxed` | bool | `true` si las variantes de la lista maestra ya incluyen el audio aunque la lista anuncie pistas aparte (lo usa Atresplayer). |

El esqueleto de un plugin nuevo es el de `plugins/atresplayer`:

```cmake
qt_add_plugin(qspanishtv_miplugin
    CLASS_NAME MiPlugin
    OUTPUT_NAME qspanishtv_miplugin
)

target_sources(qspanishtv_miplugin PRIVATE MiPlugin.cpp MiPlugin.h)
target_include_directories(qspanishtv_miplugin PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(qspanishtv_miplugin PRIVATE Qt6::Core Qt6::Network)

set_target_properties(qspanishtv_miplugin PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/plugins"
)
```

La clase debe declarar el IID y la interfaz:

```cpp
class MiPlugin final : public QObject, public IChannelPlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID QSPANISHTV_CHANNEL_PLUGIN_IID FILE "miplugin.json")
    Q_INTERFACES(IChannelPlugin)
    // ...
};
```

### Añadir un plugin ya compilado

1. Copia el `.so` en `~/.local/share/qspanishtv/plugins/`.
2. La aplicación vigila esa carpeta y recarga los plugins automáticamente.
3. También puedes forzar la recarga con `Ctrl+R` o con el botón de la barra
   lateral.

Las rutas de búsqueda adicionales se pueden indicar con la variable de entorno
`QSPANISHTV_PLUGIN_PATH` (separada por `:`).

## Picture-in-Picture en KDE

La ventana PiP es una ventana Qt sin marco y siempre visible. En KDE, además,
`PipController` carga un pequeño script en KWin por D-Bus
(`assets/kwin/qspanishtv-pip.js`) que aplica:

- `keepAbove`: siempre por encima del resto de ventanas.
- `skipTaskbar`, `skipPager` y `skipSwitcher`: fuera de la barra de tareas y del
  selector de ventanas.
- `onAllDesktops`: visible en todos los escritorios.
- `noBorder`: sin decoración del compositor.

KWin 6.8 todavía no expone el protocolo experimental `xx-pip-v1` a Qt, por eso se
usa su API de scripting, que no requiere reiniciar la sesión. Si KWin no acepta
el script, la aplicación sigue funcionando con una ventana flotante estándar y
lo indica en Ajustes → Ventana PiP.

La ventana PiP se puede arrastrar desde su barra superior, redimensionar desde
los bordes, cerrar con su botón o volver a la ventana principal. El vídeo se
mueve entre la ventana principal y la PiP reasignando el `QVideoSink` del
`QMediaPlayer` a la superficie de vídeo activa, sin abrir una segunda
reproducción. KWin coloca la ventana en la esquina inferior derecha de la
pantalla al aparecer.

Al activar el PiP, la ventana principal se oculta y la aplicación pasa a la
bandeja del sistema, de modo que solo queda visible la ventana flotante. El
icono de la bandeja es monocromo blanco y su menú permite mostrar de nuevo
QSpanishTV, cerrar el PiP o salir. Al restaurar la ventana principal (desde la
bandeja o desde los botones del PiP) se cierra la ventana flotante.

En Ajustes → Reproducción puedes activar **«Abrir PiP al empezar»** para que el
canal que se está viendo pase automáticamente a la ventana PiP en cuanto
empieza la reproducción.

## Audio en KDE / PipeWire

Qt 6.12 usa por defecto su backend nativo de PipeWire, pero el applet de
volumen de Plasma solo puede cambiar la salida de las corrientes que ve a
través de la API de PulseAudio. Por eso QSpanishTV selecciona el frontend
`pulseaudio` de Qt cuando existe `$XDG_RUNTIME_DIR/pulse/native`
(`pipewire-pulse`), que sigue enrutando el sonido por PipeWire pero permite que
el selector de dispositivos del applet de KDE mueva la reproducción a otra
salida. Si se define `QT_AUDIO_BACKEND`, se respeta ese valor.

## Arranque rápido de los canales

Los canales emiten HLS con varios perfiles de vídeo, pistas de audio
alternativas y subtítulos. FFmpeg analiza todas las variantes antes de empezar,
lo que alargaba el arranque entre uno y dos segundos. QSpanishTV lo evita así:

- `QMediaPlayer` usa `PlaybackOptions.LowLatencyStreaming` y un `probeSize`
  pequeño, suficiente para un directo.
- Si la URL es una lista maestra, `PluginManager` descarga la lista y elige una
  sola variante. Antes de decidir mide el ancho de banda con el primer segmento
  de la variante más ligera (máximo 800 ms y 512 KiB) y escoge el mejor perfil
  que quepa con margen. En una conexión rápida usa 1080p; en una lenta baja a
  720p, 480p o 360p para que el primer fotograma no tarde. La medición se
  reutiliza durante cinco minutos por servidor.
- Cuando el canal separa audio y vídeo, se genera una lista maestra mínima con
  esa variante y su pista de audio por defecto. Se guarda en un archivo
  temporal `.m3u8` (FFmpeg solo reconoce HLS por la extensión) y se elimina al
  cambiar de canal.
- En un directo, FFmpeg empieza cerca del borde en vivo, pero el reproductor
  pone su reloj a cero. Si la lista llevaba un rato publicándose, el primer
  fotograma está en una posición posterior y la imagen no aparece hasta que el
  reloj llega a ese instante (a veces decenas de segundos). El gestor de
  plugins lee la lista de segmentos y salta al principio del segmento por el
  que va a empezar la reproducción, de modo que el primer fotograma se muestra
  de inmediato.
- `main.cpp` amplía `QT_FFMPEG_PROTOCOL_WHITELIST` para que esa lista local
  pueda leer sus segmentos remotos. Si el usuario define la variable, se
  respeta su valor.

El primer fotograma suele aparecer en menos de un segundo en conexiones
normales, y en conexiones lentas se limita la calidad en vez de esperar a
descargar un segmento 1080p completo. La optimización se hace en el gestor de
plugins, así que también se aplica a los plugins de terceros que devuelvan una
lista maestra.

## Releases y binarios

La versión sigue el formato **AÑO.MES.PATCH** (por ejemplo, `26.12.0`). El
número de patch empieza en `0` cada mes y se incrementa con cada release del
mismo mes.

El proceso es automático:

1. En **Actions → Preparar release → Run workflow** se calcula la versión a
   partir de la última release, se genera el changelog con los commits de `main`
   y se abre una PR que actualiza `VERSION` y `PKGBUILD`.
2. Al fusionar esa PR se crea el tag y la release de GitHub con el changelog.
3. La release lanza la compilación de los binarios y los adjunta a la propia
   release:
   - Linux: `qspanishtv-vAÑO.MES.PATCH-linux-x86_64.AppImage`
   - Windows: `qspanishtv-vAÑO.MES.PATCH-windows-x64.zip`
   - macOS: `qspanishtv-vAÑO.MES.PATCH-macos-universal.dmg`

Los binarios de Windows y macOS incluyen Qt y sus dependencias. El AppImage
incluye Qt y FFmpeg; el resto de bibliotecas del sistema (controladores de
vídeo, PipeWire/PulseAudio) se toman del escritorio.

> **Requisito del repositorio:** en *Settings → Actions → General* debe estar
> activada la opción **Allow GitHub Actions to create and approve pull
> requests**, para que el workflow pueda abrir la PR de release.

## Atajos

| Atajo    | Acción                              |
|----------|-------------------------------------|
| `Espacio`| Reproducir / pausar                 |
| `P`      | Abrir / cerrar PiP                  |
| `F`      | Pantalla completa                   |
| `Esc`    | Salir de pantalla completa o de PiP |
| `M`      | Silenciar                           |
| `Ctrl+R` | Recargar plugins                    |
| `Ctrl+Q` | Salir                               |

## Estructura

```
CMakeLists.txt
VERSION                        Versión AÑO.MES.PATCH usada por CMake
.github/
  workflows/                   Preparación, publicación y compilación de releases
  scripts/changelog.py         Generador de changelog desde los commits
resources.qrc                  Iconos y script de KWin empaquetados
assets/
  icons/                       Iconos SVG
  kwin/                        Script de KWin para la ventana PiP
src/
  main.cpp                     Arranque, paleta Breeze y backend de audio
  plugins/
    ChannelPluginInterface.h   ABI de los plugins
    PluginManager.*            Descubrimiento, carga y recarga en caliente
  pip/PipController.*          Integración con KWin por D-Bus
  settings/SettingsStore.*     Preferencias persistentes
  ui/                          Interfaz Qt Widgets
    MainWindow.*               Ventana principal y orquestación de la UI
    DiscoverView.*             Portada, buscador y cuadrícula de canales
    PlayerView.*               Reproductor, controles y ficha del canal
    VideoSurface.*             Vídeo con controles superpuestos (QGraphicsVideoItem)
    PipWindow.*                Ventana flotante Picture-in-Picture
    SettingsDialog.*           Panel de ajustes
    TrayIcon.*                 Icono y menú de la bandeja del sistema
    Theme.*                    Paleta Breeze, tipografía e iconos
    Sidebar.*, TopBar.*        Navegación y cabecera
    ChannelCard.*, ...         Componentes reutilizables
plugins/
  atresplayer/                 Plugin de Atresplayer
  rtve/                        Plugin de RTVE
  autonomicas/                 Plugin de televisiones autonómicas
LICENSE                        Licencia MIT
qspanishtv.desktop
```

> La migración de QML a Qt Widgets está aplicada en el árbol de trabajo y aún
> no se ha confirmado en un commit.

## Aviso

QSpanishTV no aloja ni redistribuye ningún contenido. Reproduce las emisiones
web públicas de sus respectivos titulares; los canales y sus marcas pertenecen a
Atresmedia, RTVE, 3Cat, EITB, Canal Sur, Telemadrid, Castilla-La Mancha Media y
sus licenciantes.

## Licencia

QSpanishTV se distribuye bajo la licencia **MIT**. Consulta el archivo
[`LICENSE`](LICENSE) para el texto completo.
