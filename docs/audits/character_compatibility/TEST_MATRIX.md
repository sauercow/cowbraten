# Matriz de compatibilidad y reproducción

## Resultado agregado

Se redujo la ejecución a evidencia ya obtenida. No se ejecutó el producto cartesiano completo.

| Grupo | Unidades ejecutadas | PASS | FAIL | Alcance |
|---|---:|---:|---:|---|
| Suite existente | 23 binarios / 309 aserciones reportadas | 309 | 0 | estructura/lógica UI; cobertura textual débil |
| Propiedad Cube→UTF-8→Cube | 255 bytes no NUL | 255 | 0 | tablas reales; incluye 249 imprimibles + 6 espacios |
| Corpus dirigido | 34 secuencias | 34 | 0 | PASS significa resultado conforme a tabla, incluida la eliminación esperada de incompatibles |
| Probe metadata demo | 1 | 0 | 1 | bytes Cube no forman UTF-8 válido en modelo |
| Pruebas visuales únicas | 6 | 4 | 2 | legacy/current/font/utilities |
| **Total de comprobaciones** | **605** | **602** | **3** | no incluye verificaciones estáticas |

Las dos fallas visuales son Lato+cirílico y Utilities load. Las cuatro visuales aprobadas son current+Lato+latín, current+Legacy+cirílico, pre-Rml+latín y pre-Rml+cirílico. El probe demo es la tercera falla. Una captura duplicada no se contó.

## Matriz seleccionada

| ID | Caracteres | Origen | Superficie | Operación | Esperado | Resultado | Estado |
|---|---|---|---|---|---|---|---|
| TM-001 | bytes `01-FF` | estado interno | puente | round trip | identidad de byte | 255/255 idénticos | PASS |
| TM-002 | bytes `01-08,0E-1F,21-FF` | tabla | filtro de nombre | validar | 249 `CT_PRINT` | 249 identificados | PASS |
| TM-003 | `09-0D,20` | tabla | nombre | validar | eliminar espacios | 6 `CT_SPACE` | PASS |
| TM-004 | `00` | cualquier | C string/protocolo | almacenar | terminador, no contenido | excluido | STATIC VERIFIED |
| TM-005 | `áè` | consola/config | scoreboard current Lato | mostrar | visible | visible completo | PASS |
| TM-006 | `áè` | estado | scoreboard pre-Rml | mostrar | visible | visible completo | PASS |
| TM-007 | `Привет` canónico | estado | scoreboard current Lato | mostrar | todos los glifos | 50-cobertura ausente/tofu | FAIL |
| TM-008 | `Привет` canónico | estado | scoreboard current Legacy | mostrar | todos los glifos | visible completo | PASS |
| TM-009 | `Привет` canónico | estado | scoreboard pre-Rml | mostrar | todos los glifos | visible completo | PASS |
| TM-010 | `áè Привет` | archivo UTF-8 | Utilities Notepad | cargar/mostrar | texto completo | sólo alias `pe` visible | FAIL |
| TM-011 | `83 8A` Cube | demo controlada | Demo Library | parse/model | UTF-8 `áè` | bytes crudos, inválidos UTF-8 | FAIL |
| TM-012 | latin-1 Cube completo | tabla | Lato | glifos | cobertura | 199/249 totales | FAIL (coverage) |
| TM-013 | 50 cirílicos propios | tabla | Lato | glifos | cobertura 50/50 | 0/50 | FAIL (coverage) |
| TM-014 | 249 imprimibles | tabla | DejaVu Legacy | glifos | cobertura 249/249 | 249/249 | PASS |
| TM-015 | `áéíóú ÁÉÍÓÚ ñÑ üÜ çÇ` | UTF-8 | puente/nombre | ida/vuelta | exacto | exacto | PASS |
| TM-016 | graves/circunflejos/diéresis | UTF-8 | puente | ida/vuelta | exacto | exacto | PASS |
| TM-017 | `øØ åÅ æÆ œŒ ß` | UTF-8 | puente | ida/vuelta | exacto | exacto | PASS |
| TM-018 | `¿¡` | UTF-8 | nombre | convertir | rechazados por tabla | salida vacía | PASS |
| TM-019 | `Αθήνα` | UTF-8 | nombre | convertir | no compatible | salida vacía | PASS |
| TM-020 | `A😀B` | UTF-8 | nombre | convertir | emoji descartado | `AB` | PASS |
| TM-021 | `a` + U+0301 | IME/clipboard simulado | nombre | convertir | marca no compatible descartada | `a` | PASS |
| TM-022 | `Привет` | UTF-8 | nombre | convertir/canonicalizar | Cube visual legacy | `Пpивeт` | PASS |
| TM-023 | `Ёжик` | UTF-8 | nombre | canonicalizar | alias según tabla | `Ëжик` | PASS |
| TM-024 | `## áè` | UTF-8 | nombre | filtrar | espacio eliminado | `##áè` (regla estática) | STATIC VERIFIED |
| TM-025 | `<tag>&"` | Cube | Rml text | mostrar literal | DOM intacto | escapes implementados chat/frag/loading | STATIC VERIFIED |
| TM-026 | `\f1á\frè` | Cube formateado | chat/console | interpretar | color sin pérdida vecina | parser segmentado | PASS (unit) |
| TM-027 | `\f` terminal | script | chat/console | robustez | definido/sin control crudo | sin prueba concluyente | BLOCKED |
| TM-028 | 15 caracteres Cube | Rml profile | confirmar | aceptar límite | API aplica límite Cube | STATIC VERIFIED |
| TM-029 | 16 caracteres Cube | Rml profile | confirmar | truncar a 15 | filtro legacy | STATIC VERIFIED |
| TM-030 | 15 cirílicos UTF-8 | Rml profile | confirmar | 15 bytes Cube, no bytes UTF-8 | conversión antes del filtro | STATIC VERIFIED |
| TM-031 | nombre remoto extendido | cliente legacy | red/current scoreboard | recibir/mostrar | identidad Cube | código verificado; red real no ejecutada | STATIC VERIFIED |
| TM-032 | nombre extendido | demo playback | HUD/scoreboard | reproducir | igual que live | parser normal; scoreboard parcial | STATIC VERIFIED |
| TM-033 | nombre extendido | demo metadata | biblioteca | index/reload/filter | UTF-8 canónico | contrato roto | STATIC VERIFIED / FAIL |
| TM-034 | nombre extendido | config | Auto Ignore | load/edit/save | round trip Cube | fronteras ausentes | STATIC VERIFIED / FAIL |
| TM-035 | texto extendido | script GUI | legacy adapter | render/edit | Cube↔UTF-8 | fronteras ausentes | STATIC VERIFIED / FAIL |
| TM-036 | texto extendido | motor | Loading | mostrar/recrear | UTF-8 válido | sólo escapado | STATIC VERIFIED / FAIL |
| TM-037 | UTF-8 clipboard | SDL | Utilities | paste/copy | identidad UTF-8 | ruta directa correcta | STATIC VERIFIED |
| TM-038 | texto soportado | archivo | Utilities | save/reload | identidad | writer recibe unidad errónea | STATIC VERIFIED / FAIL |
| TM-039 | texto soportado | RmlUi | Scratchpad | ejecutar | equivalente a consola | parser recibe UTF-8 | STATIC VERIFIED / FAIL |
| TM-040 | composición/dead keys | OS | Rml profile | editar | conforme a SDL/Rml | no ejecutado por plataforma | BLOCKED |
| TM-041 | cambio mapa/reconexión/rebuild | estado | todas | actualizar | consistencia temporal | no exhaustivo | BLOCKED |
| TM-042 | varios jugadores mixtos | red | HUD/TAB/chat | mostrar | consistencia | no ejecutado en red multi-cliente | BLOCKED |

## Corpus y estrategia

La cobertura exhaustiva se limita a los 256 valores unitarios. Las cadenas se cubrieron por clases: ASCII, latín extendido, cirílico propio/alias, incompatibles, mezcla, markup, formato y límites. No se exploraron todas las combinaciones: para implementación se requiere pairwise entre `{ASCII, latín, cirílico propio, alias cirílico, símbolo RML, color}` en posiciones inicio/medio/final y longitudes 14/15/16.

## Comandos reproducibles

### Puente y corpus

```sh
clang++ -std=c++17 -DSTANDALONE -ffunction-sections -fdata-sections \
  -fno-exceptions -fno-rtti -I./src/shared -I./src/engine -I./src/fpsgame \
  -I./src/cowbraten -I./src/enet/include -I./src/cowbraten/ui \
  docs/audits/character_compatibility/tools/character_bridge_probe.cpp \
  src/shared/stream.cpp src/cowbraten/ui/sauer_text_bridge.cpp \
  -Wl,--gc-sections -lz -o /tmp/cowbraten-character-bridge-probe
/tmp/cowbraten-character-bridge-probe
```

### Demo metadata

```sh
clang++ -std=c++17 -I./src/cowbraten/ui \
  docs/audits/character_compatibility/tools/demo_metadata_probe.cpp \
  src/cowbraten/ui/demo_library.cpp -lz -o /tmp/cowbraten-demo-metadata-probe
/tmp/cowbraten-demo-metadata-probe
```

### Visual current

```sh
SDL_AUDIODRIVER=dummy ./bin_unix/cowbraten_x86_64_client \
  -k/home/gh/Games/sauerbraten -q/tmp/cow-character-audit \
  -gcharacter-audit.log -w1280 -h720 -t0 \
  -x'exec docs/audits/character_compatibility/tools/visual_scoreboard_probe.cfg'
```

Capturas temporales y SHA-256: current Lato/latín `a16b0a…cf7`; current Lato/cirílico `a57ced…ee2`; current Legacy/cirílico `228b2c…831`; pre-Rml latín `7e2e91…46c`; pre-Rml cirílico `5e5604…390`. No se versionaron binarios/capturas.

## Suite existente

Se ejecutaron: app shell (20), chat (11), console text (4), console UI (10), demo library (47), demo visualization (10), editor (15), game menu (20), game setup (13), HUD layout (14), legacy route (15), loading (9), profile (25), scoreboard (24), server browser (6), settings (27), system (15), match score (4), UI update (9), utilities (11), y tres binarios de lógica que no reportan conteo. Todos retornaron cero; no se interpretan como aprobación de Unicode.
