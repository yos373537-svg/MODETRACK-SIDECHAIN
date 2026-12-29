# ModeTrack Sidechain 1.0.0

Plugin de sidechain por curva de volumen. JUCE 8.0.6 + C++17.

## Estado real

| Formato / sistema | Estado |
|---|---|
| VST3 Linux | Compilado; pluginval 1.0.3 nivel 10 sin errores |
| Standalone Linux | Compilado (no probado con tarjeta de audio) |
| VST3 Windows y macOS | Preparado, **sin compilar ni probar** |
| AU macOS | Preparado, **sin compilar ni probar** |
| AAX (Pro Tools) | Requiere SDK de Avid y firma PACE; **sin compilar** |
| Cualquier DAW | **Sin probar en un DAW real** |

Tampoco se han probado a mano el arrastre de la curva, los menús ni los diálogos de archivo.

## Compilar

Requisitos: CMake 3.22+, Git, e Internet la primera vez (descarga JUCE).
Windows: Visual Studio 2022 con "Desarrollo para escritorio con C++". macOS: Xcode.

    cmake -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release --parallel
    ctest --test-dir build -C Release --output-on-failure

Sin instalar nada: sube la carpeta a un repositorio de GitHub y ejecuta la acción "build"
(pestaña Actions); descarga los binarios desde los artefactos.

AAX: añade `-DAAX_SDK_PATH=ruta/al/sdk`. Logic no usa VST3 (usa AU); Pro Tools solo usa AAX.

## Instalar

Copia `build/ModeTrack_artefacts/Release/...` a:

- Windows VST3: `C:\Program Files\Common Files\VST3\`
- macOS VST3: `~/Library/Audio/Plug-Ins/VST3/`
- macOS AU: `~/Library/Audio/Plug-Ins/Components/` (comprobar con `auval -v aumf Mtsc Mdtk`)

Después, vuelve a escanear plugins en el DAW. En macOS, para distribuirlo hay que firmar y notarizar.

## Uso

- **Sidechain**: la curva sigue el tempo del DAW. No necesita ruteo.
- **Audio**: la señal de la entrada sidechain dispara la curva al superar THRESHOLD.
  En FL Studio: en el mixer, envía el canal del kick al canal del bajo como sidechain y
  selecciona esa entrada en las opciones de procesamiento del plugin.
- **MIDI**: cada nota dispara la curva. Envía MIDI al plugin desde una pista MIDI.
  En Logic se carga como efecto controlado por MIDI.
- **RATIO**: duración de un ciclo (redonda, blanca, negra). Para un bombeo en cada tiempo usa **1/4**.
- El punto más bajo de la curva cae sobre el golpe. El dibujo empieza antes de ese punto,
  así que la línea de reproducción comienza en el valle.
- **BAND SPLIT**: atenúa solo graves (o agudos, con el botón contiguo), cortando en FREQ.
- **Curva**: arrastra puntos; doble clic añade; clic derecho elimina (máximo 16).
- Doble clic en una perilla restaura su valor; doble clic en el número permite escribirlo.

## Límites conocidos

- Attack y Release por debajo de 2.5 ms suenan como 2.5 ms: es el mínimo que evita clics.
- Con Band Split activo el cruce Linkwitz-Riley desplaza la fase (la respuesta en nivel es plana).
- Los presets de fábrica no cambian el modo de disparo. Los de usuario sí lo guardan.
- La curva se guarda con el proyecto, pero no es automatizable.
- Sin deshacer ni comparación A/B.
- Los presets aún no están ajustados de oído.

## Estructura

    Source/DSP/        Curve.h (curva) y Engine.h (disparo, suavizado, bandas)
    Source/            Procesador, presets y editor
    Source/UI/         Componentes gráficos
    Tests/Tests.cpp    Pruebas de audio, estado, presets y capturas
    Resources/         Fuente Barlow Semi Condensed (licencia OFL incluida)

## Licencia

JUCE 8 se usa bajo AGPLv3 o licencia comercial. Para vender el plugin sin publicar el código,
revisa los términos en juce.com.
