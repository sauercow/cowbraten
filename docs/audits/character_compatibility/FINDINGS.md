# Hallazgos

## Resumen

| ID | Severidad | Confianza | Verificación | Síntesis |
|---|---|---|---|---|
| CHAR-001 | High | Confirmed | FAIL | Lato predeterminada omite los 50 glifos cirílicos Cube; frag feedback fuerza Lato |
| CHAR-002 | High | Confirmed | FAIL | Biblioteca de demos trata metadata Cube como UTF-8 |
| CHAR-003 | High | Confirmed | FAIL | Utilidades mezcla Cube y UTF-8 en carga, guardado y ejecución |
| CHAR-004 | High | Confirmed | STATIC VERIFIED | Adaptador generic legacy GUI carece de conversiones en ambos sentidos |
| CHAR-005 | High | Confirmed | STATIC VERIFIED | Auto Ignore carece de conversiones en ambos sentidos |
| CHAR-006 | Medium | Confirmed | STATIC VERIFIED | Pantalla de carga escapa Cube como si fuera UTF-8 |
| CHAR-007 | Medium | Suspected | BLOCKED | Escape de color terminal/malformado puede llegar como control crudo a RML |
| CHAR-008 | Medium | Suspected | BLOCKED | Editor/game setup mantienen contratos de texto e identificador sin tipar |
| CHAR-009 | Low | Confirmed | STATIC VERIFIED | Suite existente no prueba contenido extendido, round trips ni cobertura de fuente |

### CHAR-001 — Cobertura cirílica insuficiente y fuente forzada

**Severidad:** High
**Confianza:** Confirmed
**Estado de verificación:** FAIL
**Componente afectado:** carga/selección de fuentes RmlUi y frag feedback.
**Superficies afectadas:** todas las pantallas RmlUi con la fuente predeterminada; frag feedback incluso tras elegir Legacy.
**Archivo y líneas:** `src/cowbraten/ui/ui.cpp:232-246,815-835`; `data/cowbraten/ui/default/styles/frag_feedback.rcss:1-8`; `src/cowbraten/ui/rml_frag_feedback.h:42-50`.
**Entrada mínima:** nombre `П` (byte Cube D7); regresión completa `Привет`.
**Esperado:** el mismo contenido visible que en renderer legacy.
**Real:** tofu/cuadros para los 50 glifos cirílicos propios; letras alias latinas siguen visibles.
**Reproducción:** ejecutar `visual_scoreboard_probe.cfg` con Lato; repetir con `uifont legacy`. Lato falla, Legacy y el binario pre-Rml muestran el nombre completo. `fc-query` confirma 199/249 frente a 249/249.
**Causa raíz:** se empaqueta `LatoLatin-Regular.ttf`, sin fallback, y se usa por defecto. Frag feedback declara `font-family: Lato`, anulando la preferencia.
**Relaciones:** vuelve visibles defectos que podían atribuirse erróneamente a conversión; independiente de CHAR-002 a CHAR-006.
**Solución recomendada:** seleccionar una familia empaquetada que cubra los 249 puntos o configurar fallback comprobable; eliminar overrides injustificados. Revisar licencia, tamaño y disponibilidad en instalaciones limpias.
**Riesgos:** métricas/layout distintos, dependencia accidental de `/packages/fonts/default.ttf`, atlas.
**Regresión/aceptación:** cobertura automatizada 249/249 y capturas `áè`, todos los puntos cirílicos y mezclas en scoreboard + frag feedback con configuración predeterminada.

### CHAR-002 — Metadata de demos Cube expuesta como UTF-8

**Severidad:** High
**Confianza:** Confirmed
**Estado de verificación:** FAIL
**Componente afectado:** parser, índice, filtros y modelo Rml de Demo Library.
**Superficies:** filas, detalle, participantes, servidor/mapa, búsqueda/filtro, índice persistente, `.dmo` y `.dmohd`.
**Archivo y líneas:** `src/cowbraten/ui/demo_library.cpp:207-325,559-617,764-797`; `src/cowbraten/ui/rml_demo_manager.cpp:243-317`.
**Entrada mínima:** participante con bytes Cube `83 8A` (`áè`).
**Esperado:** `áè` UTF-8 en el modelo Rml, manteniendo Cube como semántica del paquete.
**Real:** `std::string` de dos bytes no UTF-8 se copia directamente a Rml y se percent-encodea sin etiqueta en el índice.
**Reproducción:** compilar/ejecutar `tools/demo_metadata_probe.cpp`; resultado `stored_hex=83 8a valid_utf8=false`.
**Causa raíz:** `PacketReader::string()` no expresa el contrato Cube y `Entry` mezcla rutas UTF-8 con metadata de protocolo. La corrección reciente sólo cubrió el overlay durante playback.
**Solución recomendada:** convertir los campos de protocolo en una frontera única y mantener separados nombres/rutas del filesystem. Definir migración o reindexado para índice v1.
**Riesgos:** doble conversión de filenames, índices existentes, comparación/filtro canónico.
**Aceptación:** fixture de demo con los 249 caracteres, participantes mixtos, reload del índice y búsqueda por UTF-8 canónico; contenido idéntico tras reindexar.

### CHAR-003 — Contratos incompatibles en Utilidades

**Severidad:** High
**Confianza:** Confirmed
**Estado:** FAIL (carga visual); STATIC VERIFIED (guardado/ejecución).
**Componente:** Notepad, Scratchpad, Paste buffer.
**Archivos:** `src/cowbraten/ui/sauer_utility_bridge.cpp:22-62`; `utility_api.cpp:8-16`; `rml_utilities.cpp:80-139`.
**Entrada mínima:** archivo UTF-8 con `áè Привет`.
**Esperado:** contenido completo en editor; guardar conserva bytes UTF-8; ejecutar entrega Cube al parser.
**Real:** `loadfile(..., utf8=true)` ya devuelve Cube y se copia a Rml; visualmente quedó sólo `pe`. Guardado entrega UTF-8 a `openutf8file`, cuyo writer espera Cube. Ejecución entrega UTF-8 a `execute`, que espera Cube. Clipboard SDL sí es UTF-8 correcto.
**Causa raíz:** API `std::string` sin contrato y conversión asumida en la capa equivocada.
**Solución:** convertir Cube→UTF-8 al devolver carga, UTF-8→Cube antes de guardar/ejecutar, y no tocar clipboard. Validar round trip de archivo real.
**Riesgos:** convertir dos veces la ruta o clipboard; pérdida de Unicode no representable debe seguir la política legacy al ejecutar, no necesariamente al editar un archivo.
**Aceptación:** load/save byte-identical de corpus soportado; ejecución equivalente a consola; clipboard conserva UTF-8.

### CHAR-004 — Adaptador generic Legacy GUI sin fronteras de codificación

**Severidad:** High
**Confianza:** Confirmed
**Estado:** STATIC VERIFIED
**Componente/superficies:** menús de scripts capturados: títulos, tabs, labels, texto, fields y editors.
**Archivos:** `src/cowbraten/ui/rml_legacy_gui.cpp:102-157,227-235`.
**Entrada mínima:** label o valor Cube `83 8A`.
**Esperado:** `áè` en Rml; edición vuelve como Cube.
**Real:** punteros Cube se asignan a `Rml::String`; el valor UTF-8 de un field se entrega directo a `activatelegacygui`.
**Causa raíz:** adaptador generic no distingue texto visible, valor editable, icono/ruta, número o identificador.
**Solución:** convertir sólo campos textuales/editores en ambas direcciones; dejar recursos y valores opacos en su contrato. Centralizar helpers por tipo de control.
**Riesgos:** romper sliders, previews o paths si se convierte cada `row.value`.
**Aceptación:** fixture por cada `LegacyGuiControlType`, con `<>&"`, `áè`, cirílico y edición/commit.

### CHAR-005 — Auto Ignore corrompe nombres extendidos

**Severidad:** High
**Confianza:** Confirmed
**Estado:** STATIC VERIFIED
**Superficie:** Settings > Chat > Auto Ignore, persistencia y matching.
**Archivos:** `src/cowbraten/ui/settings_api.cpp:2753-2786,2829-2841`; `rml_settings.cpp:4619-4678`; `sauer_settings_bridge.cpp:5355-5373`.
**Entrada mínima:** `áè`.
**Esperado:** mostrar, editar, filtrar y persistir los mismos dos bytes Cube.
**Real:** Cube se copia a Rml; UTF-8 se pasa a `filtertext`, que interpreta cada byte UTF-8 como caracteres Cube distintos y puede truncar a 15 bytes equivocados.
**Causa raíz:** copia C-string sin adaptación en una API específica omitida por la corrección del perfil.
**Solución:** Cube→UTF-8 al leer y UTF-8→Cube antes de `writeautoignorename`; devolver valor canónico aceptado.
**Riesgos:** límite 15 debe aplicarse después de convertir; actualizar matching inmediato y config.
**Aceptación:** nombres exactos, límite 14/15/16, reinicio, varios alfabetos y coincidencia con cliente remoto.

### CHAR-006 — Pantalla de carga escapa pero no convierte

**Severidad:** Medium
**Confianza:** Confirmed
**Estado:** STATIC VERIFIED
**Superficies:** caption, progreso, nombre e información de mapa.
**Archivo:** `src/cowbraten/ui/rml_loading.h:65-119`; orígenes en `src/engine/main.cpp:638-798`.
**Entrada mínima:** map info Cube con byte `83`.
**Esperado:** UTF-8 válido y RML escapado.
**Real:** `EncodeRml(value)` protege markup pero no transforma Cube; byte alto sigue inválido.
**Causa:** seguridad de markup confundida con conversión de codificación.
**Solución:** convertir únicamente caption/text/map name/info antes de escapar; no convertir `mapshot`.
**Riesgos:** recursos y paths tienen contrato diferente.
**Aceptación:** fixture de loading con texto extendido y path ASCII, modo compacto/completo y cambio de mapa.

### CHAR-007 — Escape terminal de color no definido en RML

**Severidad:** Medium
**Confianza:** Suspected
**Estado:** BLOCKED
**Archivos:** `sauer_text_bridge.cpp:33-69`; `rml_console_text.h:46-63`.
**Entrada:** una cadena local/script terminada en byte `0C` sin código.
**Riesgo:** el puente conserva el control; el parser sólo entra en la rama si existe byte siguiente y por tanto lo copia crudo al markup. No se demostró crash ni alteración DOM y los mensajes remotos normales son filtrados.
**Recomendación:** definir comportamiento seguro compatible (probablemente omitir control incompleto) y probar todos los códigos/terminaciones. No aceptar la entrada como nombre.

### CHAR-008 — Editor y Game Setup mezclan textos e identificadores

**Severidad:** Medium
**Confianza:** Suspected
**Estado:** BLOCKED
**Archivos:** `src/cowbraten/ui/rml_editor.cpp:200-251,377`; `rml_game_setup.cpp`; APIs asociadas.
**Riesgo:** labels/descripciones del engine pueden ser Cube, mientras mapas, modelos e imágenes son identificadores de recurso. Los modelos copian `std::string` sin contrato explícito. Muchos valores actuales son ASCII, por lo que no se declara fallo observable.
**Recomendación:** fixtures que inyecten texto Cube en campos realmente libres y rutas UTF-8 en identificadores; después tipar/converter sólo los primeros.

### CHAR-009 — Pruebas existentes no detectan regresiones de codificación

**Severidad:** Low
**Confianza:** Confirmed
**Estado:** STATIC VERIFIED
**Componente:** suite UI.
**Evidencia:** 23 ejecutables y 309 aserciones pasan mientras CHAR-001/002/003 siguen reproduciéndose. Varias pruebas verifican presencia textual de llamadas o estructura del fuente, no comportamiento con bytes altos/fuentes.
**Solución:** añadir tests de tabla completa, límites de nombres, fixtures de demo/utility/legacy GUI, font coverage y smoke visual mínimo.
**Aceptación:** retirar los probes temporales sólo después de integrar equivalentes mantenibles; una regresión de cualquier frontera debe fallar CI.

## Seguridad RML

No se confirmó inyección de markup en las rutas corregidas: chat/consola escapan `&<>"'`; frag feedback escapa antes de `SetInnerRML`; loading usa `EncodeRml`; los bindings textuales ordinarios son tratados como texto. Esto no convierte bytes Cube en UTF-8. Los caracteres de markup siguen siendo nombres legacy válidos y deben conservarse como contenido literal.
