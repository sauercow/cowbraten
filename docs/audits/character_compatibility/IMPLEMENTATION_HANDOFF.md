# Transferencia de implementación

## Restricciones no negociables

- No cambiar tablas Cube, `MAXNAMELEN`, protocolo ni formato demo de red.
- No aceptar Unicode arbitrario; `uni2cube` define la entrada representable.
- Aplicar límites después de UTF-8→Cube y devolver el valor Cube→UTF-8 canónico.
- No convertir paths, IDs, iconos o clipboard como si fueran Cube.
- Preservar códigos `\fX` sólo en contextos formateados; nombres los filtran.
- Añadir pruebas de comportamiento, no sólo búsquedas de fuente.

## Orden y dependencias

```text
IMP-001 contratos/tests base
 ├─ IMP-002 fuente
 ├─ IMP-003 Demo Library
 ├─ IMP-004 Legacy GUI
 ├─ IMP-005 Utilities
 ├─ IMP-006 Auto Ignore
 └─ IMP-007 Loading
       └─ IMP-008 auditoría condicionada editor/setup + malformed colors
```

### IMP-001 — Convertir la especificación en pruebas contractuales

**Prioridad/riesgo:** P0 / bajo.
**Objetivo:** hacer fallar CI ante pérdida de cualquier byte válido o fuente incompleta.
**Archivos a revisar:** `tests/`, `sauer_text_bridge.*`, `stream.cpp`, CSV de esta auditoría.
**Modificación:** integrar un test que recorra 1–255, clasifique `CT_PRINT/CT_SPACE`, compruebe Cube→UTF-8→Cube e incluya corpus canónico/incompatible. Añadir helper/test de coverage del TTF elegido. Mantener el probe como referencia hasta reemplazarlo.
**Pruebas:** 249 imprimibles, seis espacios, NUL, alias `Привет/Ёжик`, incompatibles, símbolos RML, longitudes 14/15/16, color.
**Aceptación:** cero fallos de round trip Cube; resultados exactamente según CSV; test de fuente 249/249.

### IMP-002 — Garantizar glifos para el repertorio completo

**Prioridad/riesgo:** P0 / medio.
**Hallazgo:** CHAR-001.
**Archivos:** `src/cowbraten/ui/ui.cpp`, RCSS base/frag/gameplay, assets de fuente y empaquetado.
**Modificación recomendada:** elegir una de estas estrategias tras verificar licencia/empaquetado: (a) fuente de interfaz completa que cubra los 249 puntos; o (b) familia fallback cargada con la API de RmlUi y aplicada realmente. Eliminar `font-family: Lato` de widgets que deben heredar la elección. No depender exclusivamente de un `packages/fonts/default.ttf` externo en instalación limpia.
**Mantener:** elección Legacy si sigue existiendo; métricas razonables; iconos y layout.
**Pruebas:** coverage automático, scoreboard, frag feedback, chat, input y loading con latín/cirílico/mezcla a varias resoluciones.
**Aceptación:** todos los glifos válidos visibles con defaults; cambiar fuente no oculta caracteres; instalación sin árbol Sauer externo inicia.

### IMP-003 — Tipar y convertir metadata de Demo Library

**Prioridad/riesgo:** P0 / alto.
**Hallazgo:** CHAR-002.
**Archivos:** `demo_library.cpp/.h`, `rml_demo_manager.cpp/.h`, tests de biblioteca.
**Funciones:** `PacketReader::string`, `read_demo`, `Library::load/save/query`, `RmlDemoManager::rebuild/update_selection`.
**Modificación:** convertir exclusivamente strings originados en paquetes Cube (`participant.name/team`, server/map/mode si proceden del paquete) a UTF-8 antes de almacenarlas en un modelo declarado UTF-8, o usar un tipo/campo explícito y convertir en una frontera única. Mantener `path`, `id`, filename y rename como filesystem/UTF-8. Subir versión de índice o forzar reindexado seguro; no interpretar bytes v1 ambiguos dos veces.
**Pseudocódigo:** `entry.participant.name_utf8 = sauertext::utf8(packet_cube);`; no aplicar a `fs::path`.
**Pruebas:** fixture `.dmo` y `.dmohd` con todos los bytes, reload del índice, search/player filter, varios alfabetos, filename UTF-8 independiente.
**Aceptación:** `valid_utf8` para toda cadena Rml; valor canónico correcto; reindex no pierde favoritos/clasificación o existe migración documentada.

### IMP-004 — Corregir Legacy GUI según tipo de control

**Prioridad/riesgo:** P0 / alto.
**Hallazgo:** CHAR-004.
**Archivos:** `rml_legacy_gui.cpp/.h`, bridge que captura/activa GUI, tests `legacy_route`.
**Funciones:** `begin`, `control`, `change`, `renderpreviews`.
**Modificación:** Cube→UTF-8 para título, label, display text y valores editables visibles; UTF-8→Cube antes de activation de Field/Editor. Conservar números como números y resource/icon/path sin conversión. Una enum/función por `LegacyGuiControlType` debe decidir el contrato.
**Pruebas:** fixture de todos los tipos, `<>&"`, `áè`, cirílico, commit/cancel, slider/progress, image/preview.
**Aceptación:** texto visible y round trip exactos; recursos siguen resolviendo; ningún valor se convierte dos veces.

### IMP-005 — Separar fronteras de Utilidades por operación

**Prioridad/riesgo:** P1 / medio-alto.
**Hallazgo:** CHAR-003.
**Archivos:** `sauer_utility_bridge.cpp`, `utility_api.cpp`, `rml_utilities.cpp`, tests utilities.
**Modificación:**

- load: el stream devuelve Cube; convertir a UTF-8 antes del modelo Rml.
- save: convertir editor UTF-8 a Cube antes de escribir mediante `openutf8file`.
- execute: convertir UTF-8 a Cube antes de `execute`.
- clipboard: conservar UTF-8 sin conversión.
- filename: tratar como path validado, no Cube visible.

**Pruebas:** archivo temporal con corpus, save/reload byte-identical para representables, incompatibles con política explícita, scratch equivalente a consola, copy/paste Unicode.
**Aceptación:** `áè Привет` visible/canónico; no mojibake ni doble encoding; clipboard no regresa.

### IMP-006 — Corregir Auto Ignore y su persistencia

**Prioridad/riesgo:** P1 / medio.
**Hallazgo:** CHAR-005.
**Archivos:** `settings_api.cpp`, `rml_settings.cpp`, `sauer_settings_bridge.cpp`, settings tests.
**Modificación:** convertir Cube→UTF-8 al copiar estado; convertir UTF-8→Cube antes de `filtertext`; aplicar 15 bytes Cube; devolver estado canónico. Revisar entradas ya corrompidas sólo de manera no destructiva/documentada.
**Pruebas:** tabla representativa, 14/15/16, reload config, matching local/remoto, alta/baja de slots.
**Aceptación:** UI, config y matching contienen la misma secuencia Cube; `áè` ocupa dos, no cuatro unidades.

### IMP-007 — Convertir texto de Loading sin tocar recursos

**Prioridad/riesgo:** P1 / medio.
**Hallazgo:** CHAR-006.
**Archivos:** `rml_loading.h`, loading tests.
**Modificación:** `set_cube_text` debe aplicar Cube→UTF-8 y luego `EncodeRml` para caption, progress, map name/info. `mapshot` conserva el contrato de recurso. Si algún caption ya es UTF-8 externo, tipar ese origen en vez de adivinar.
**Pruebas:** texto extendido, símbolos markup, compact/full, cambio de mapa, recreación, path válido.
**Aceptación:** contenido correcto y DOM intacto; mapshot sigue cargando.

### IMP-008 — Cerrar riesgos pendientes, sin parche especulativo

**Prioridad/riesgo:** P2 / variable.
**Hallazgos:** CHAR-007/008.
**Archivos:** `rml_console_text.h`, `sauer_text_bridge.cpp`, editor/game setup y APIs.
**Modificación:** primero añadir fixtures. Para escape terminal, definir/implementar solamente el comportamiento que reproduzca de forma segura el renderer legacy. Para editor/setup, clasificar cada campo como texto Cube, UTF-8 externo o identificador antes de convertir.
**Aceptación:** una prueba reproduce cada problema antes de tocar producción; si no se reproduce y el contrato resulta ASCII/path, documentar NOT APPLICABLE.

## Regresión cruzada obligatoria después de cada tarea

1. `áè`, `##áè`, latín completo y todos los 50 cirílicos propios.
2. nombre por Profile, consola, config, remoto y demo.
3. HUD frag, TAB, chat, consola, game menu, system/admin y Demo Library.
4. cambio de nombre, mapa, reconexión, hide/show, shutdown/reinit.
5. símbolos `<>&"'`, colores válidos y datos inválidos sin crash.
6. byte interno antes/después de red/persistencia idéntico, salvo canonización documentada de Unicode→Cube.

## Definition of Done de implementación

- Tests previos demuestran cada fallo y pasan tras su tarea.
- Fuente default cubre 249/249.
- Ninguna `Rml::String` recibe bytes Cube sin conversión en las rutas halladas.
- Ningún parser/filtro Cube recibe UTF-8 Rml sin conversión inversa.
- Paths/clipboard no sufren conversión Cube.
- Suite existente, probes convertidos a tests y smoke visual pasan.
- No cambia protocolo, repertorio o longitud legacy.
