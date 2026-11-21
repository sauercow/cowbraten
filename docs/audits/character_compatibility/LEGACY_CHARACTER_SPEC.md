# Especificación verificable de caracteres legacy

## Referencia y alcance

Esta especificación describe el comportamiento comprobado en Cowbraten `a4d01955c3855bba19e66df278007fefbdc5886f` (`cow-v1.1.0-rc.3`). Se compararon las tablas con p1xbraten `a7b83283d46efaa55f4188d55401148d2d318886`, Cowbraten anterior a RmlUi `9cd196f30d1f07192603abb0b74eb881cd2f5abb` (`cow-v1.0.0`) y la importación Sauerbraten SVN r6856 `02544480fe08326511cce3ca5299e0e25d8f132d`. Las tablas y reglas de filtrado pertinentes son idénticas entre p1xbraten y ambas revisiones de Cowbraten; la tabla de Sauerbraten r6856 también es la misma. No se atribuye este resultado a otras versiones no inspeccionadas.

## Contrato de codificación

La representación interna y de protocolo no es UTF-8, Latin-1, CP1251 ni otra página de códigos estándar. Es el alfabeto Cube de un byte definido por `cubectype[256]`, `cube2unichars[256]` y `uni2cubechars[878]` en `src/shared/stream.cpp:31-111`.

- `cube2uni()` y `uni2cube()` están en `src/shared/tools.h:1317-1357`.
- `encodeutf8()` convierte Cube a UTF-8; `decodeutf8()` hace la conversión inversa y descarta puntos Unicode sin entrada en `uni2cubechars` (`src/shared/stream.cpp:152-248`).
- `filtertext()` conserva `CT_PRINT`; opcionalmente conserva/normaliza `CT_SPACE`; elimina una secuencia de color completa al encontrar `\f` (`src/shared/tools.cpp:191-209`).
- `sendstring_()` serializa cada byte Cube como entero y termina en cero; `getstring()` reconstruye los bytes (`src/shared/tools.cpp:170-189`). La red y las demos conservan Cube, no UTF-8.

### Repertorio finito

La extracción reproducible completa está en [CHARACTER_COMPATIBILITY_REFERENCE.csv](CHARACTER_COMPATIBILITY_REFERENCE.csv). Contiene una fila por cada valor de byte, incluidos controles y terminador.

| Clase | Bytes | Cantidad | Nombre con `whitespace=false` |
|---|---:|---:|---|
| Terminador | `00` | 1 | rechazado / fin de cadena |
| Imprimibles `CT_PRINT` | `01-08`, `0E-1F`, `21-FF` | 249 | admitidos |
| Espacios/controles `CT_SPACE` | `09-0D`, `20` | 6 | eliminados |

El límite de nombre es `MAXNAMELEN=15` bytes Cube (`src/fpsgame/game.h:312`). Un carácter admitido representa exactamente un byte, aunque su forma UTF-8 ocupe uno o dos. El nombre vacío después del filtrado se sustituye por `unnamed` en `game::switchname()` (`src/fpsgame/client.cpp:150-155`). Los caracteres `<`, `>`, `&`, comillas y `#` son imprimibles legacy y no deben prohibirse solamente por ser reservados para RML; deben introducirse como texto o escaparse en la frontera de marcado.

## Correspondencia Unicode

Los 249 bytes imprimibles tienen una correspondencia de salida única. El mayor punto es U+0491 y cada salida ocupa como máximo dos bytes UTF-8. Esto permite el round trip `Cube -> UTF-8 -> Cube` para todo el repertorio, comprobado exhaustivamente por `character_bridge_probe.cpp` con cero fallos.

La conversión inversa no es biyectiva para toda entrada Unicode: `uni2cubechars` contiene alias visuales. Por diseño legacy, algunas letras cirílicas se canonizan a bytes ASCII visualmente semejantes. Ejemplos ejecutados:

| Entrada Unicode | Bytes Cube | Salida canónica Cube→UTF-8 | Resultado |
|---|---|---|---|
| `áè` | `83 8A` | `áè` | exacto |
| `Привет` | `D7 70 EA E5 65 F1` | `Пpивeт` | identidad visual legacy; no identidad Unicode |
| `Игрок` | `D4 E6 70 6F EC` | `Игpoк` | canonización visual |
| `Ёжик` | `11 E8 EA EC` | `Ëжик` | U+0401 se aliasa al byte cuya salida es U+00CB |
| `Рус` | `50 79 63` | `Pyc` | tres alias ASCII |
| `¿¡` | vacío | vacío | no admitido |
| `Αθήνα` | vacío | vacío | griego no admitido |
| `a` + U+0301 | `61` | `a` | marca combinante descartada |
| `A😀B` | `41 42` | `AB` | emoji descartado |

Por ello, “válido como entrada Unicode” significa que cada punto tiene una traducción no nula a Cube; no garantiza conservar la secuencia de puntos Unicode original. La identidad normativa del protocolo es la secuencia Cube. La interfaz debería mostrar al confirmar el valor canónico aceptado, como ya hace el perfil actual.

## Cobertura cirílica efectiva

La tabla de salida contiene 50 glifos cirílicos distintos; las letras visualmente equivalentes a latinas se representan mediante sus bytes latinos. Los puntos cirílicos propios son:

`U+0404, U+0411, U+0413, U+0414, U+0416, U+0417, U+0418, U+0419, U+041B, U+041F, U+0423, U+0424, U+0426, U+0427, U+0428, U+0429, U+042A, U+042B, U+042C, U+042D, U+042E, U+042F, U+0431, U+0432, U+0433, U+0434, U+0436, U+0437, U+0438, U+0439, U+043A, U+043B, U+043C, U+043D, U+043F, U+0442, U+0444, U+0446, U+0447, U+0448, U+0449, U+044A, U+044B, U+044C, U+044D, U+044E, U+044F, U+0454, U+0490, U+0491`.

No equivale a “todo Unicode cirílico”. Por ejemplo, `Ё` se acepta solamente como alias visual de `Ë`; otras letras ausentes se descartan. La fuente legacy DejaVu Sans/Condensed instalada en el árbol de datos de ejecución cubre los 249 puntos de salida. `LatoLatin-Regular.ttf`, empaquetada por la interfaz, cubre 199 y omite exactamente los 50 puntos anteriores.

## Latín extendido y símbolos

Se verificaron directamente `áéíóú`, sus mayúsculas, `ñÑ`, `üÜ`, `çÇ`, vocales graves, circunflejas y con diéresis, `øØ`, `åÅ`, `æÆ`, `œŒ` y `ß`: todos tienen byte Cube y round trip exacto. `¿` y `¡` no tienen entrada en la tabla inversa, aunque una fuente moderna pueda contener sus glifos. `##áè` es válido; `## áè` se convierte sin pérdida como texto general, pero el filtro de nombres elimina el espacio y produce `##áè`.

## Colores y controles

El prefijo de formato es form feed, byte `0C`, seguido de un byte de código. No es contenido visible ordinario.

- El renderizador legacy interpreta secuencias `\fX`.
- `filtertext()` elimina prefijo y código.
- El puente `sauertext::utf8()` preserva ambas unidades y convierte los segmentos de texto (`src/cowbraten/ui/sauer_text_bridge.cpp:26-69`).
- El parser RmlUi de consola/chat implementa colores `0-9`, push `s` y restore `r`, y descarta códigos desconocidos (`src/cowbraten/ui/rml_console_text.h:24-63`).
- Los nombres filtrados no pueden conservar códigos de color. Las cadenas formateadas de consola sí.

Existe un caso no demostrado: un `0C` terminal sin código se conserva como control crudo y llega al contenido RML. Se clasifica como sospecha de robustez, no como compatibilidad confirmada.

## Entrada, persistencia, red y demos

1. SDL entrega `SDL_TEXTINPUT` en UTF-8.
2. La entrada legacy llama `decodeutf8()` antes de modificar el buffer Cube (`src/engine/main.cpp:1429`); el pegado de consola hace lo mismo (`src/engine/console.cpp:645`).
3. El input RmlUi conserva UTF-8 durante edición y convierte con `sauertext::cube()` al confirmar el nombre (`src/cowbraten/ui/profile_api.cpp:91-139`).
4. `switchname()` filtra, limita a 15 bytes y almacena Cube.
5. `N_SWITCHNAME` transmite Cube; servidor y receptor vuelven a filtrar (`src/fpsgame/server.cpp:3362-3368`, `src/fpsgame/client.cpp:1662-1673`).
6. Las demos graban los mismos mensajes de protocolo; sus metadatos internos siguen siendo Cube.
7. Las variables de configuración del motor conservan cadenas Cube. Los archivos de texto abiertos mediante `openutf8file`/`loadfile(..., utf8=true)` convierten en la frontera de archivo.

## Reglas por contexto

| Contexto | Representación interna | Regla |
|---|---|---|
| Nombre de jugador/equipo | Cube | `CT_PRINT`, sin espacios, límite específico |
| Chat recibido | Cube | `filtertext(..., whitespace=true, forcespace=true)`; colores externos se eliminan |
| Consola/script | Cube con formato | puede contener `\fX`; interpretar según contexto |
| Red/demos | enteros que reconstruyen bytes Cube | no tratar como UTF-8 |
| RmlUi y SDL clipboard | UTF-8 | convertir solamente datos procedentes del motor Cube |
| Nombres/rutas de archivos del SO | codificación de ruta de plataforma/UTF-8 de SDL | no convertir automáticamente como Cube |
| Archivo de texto UTF-8 del motor | UTF-8 en disco, Cube después de `loadfile(..., true)` | volver a UTF-8 antes de RmlUi; convertir a Cube antes de `openutf8file` |

## Generación reproducible

```sh
clang++ -std=c++17 -DSTANDALONE -ffunction-sections -fdata-sections \
  -fno-exceptions -fno-rtti -I./src/shared -I./src/engine -I./src/fpsgame \
  -I./src/cowbraten -I./src/enet/include -I./src/cowbraten/ui \
  docs/audits/character_compatibility/tools/character_bridge_probe.cpp \
  src/shared/stream.cpp src/cowbraten/ui/sauer_text_bridge.cpp \
  -Wl,--gc-sections -lz -o /tmp/cowbraten-character-bridge-probe
/tmp/cowbraten-character-bridge-probe
/tmp/cowbraten-character-bridge-probe --csv
```

Resultado observado: `printable=249 spaces=6 roundtrip_failures=0`. La CSV versionada se generó de esa salida, no de una tabla inventada manualmente.

## Límites de lo demostrado

- No se ejecutó Windows ni macOS; la entrada IME y las rutas del sistema sólo se verificaron estáticamente.
- No se probó interoperabilidad en red con binarios externos, aunque el formato y las tablas resultaron idénticos en las revisiones comparadas.
- La equivalencia de alias cirílicos es la equivalencia implementada por la tabla, no una normalización Unicode general.
- La presencia de un glifo en una fuente no amplía el repertorio de protocolo.
