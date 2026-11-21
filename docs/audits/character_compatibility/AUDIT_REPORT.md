# Auditoría de compatibilidad de caracteres legacy y Unicode en Cowbraten/RmlUi

## Conclusión ejecutiva

Cowbraten conserva correctamente el alfabeto Cube de un byte y el puente incorporado recientemente realiza un round trip correcto para los 255 valores no NUL. La regresión `áè` está corregida en perfil, scoreboard, chat y consola. Sin embargo, la compatibilidad RmlUi no es integral: se confirmaron seis defectos de producción (cinco High y uno Medium), un hueco de pruebas Low y dos riesgos Medium pendientes.

Las dos causas dominantes son independientes:

1. datos Cube que cruzan como si fueran UTF-8, o UTF-8 Rml que vuelve sin convertir a consumidores Cube;
2. UTF-8 correcto que no se dibuja porque la fuente Lato predeterminada sólo cubre 199 de los 249 puntos válidos y ningún fallback está configurado.

Por ello un parche por widget no basta. Se necesita un contrato explícito en cada frontera y una prueba de cobertura derivada de la tabla real, sin ampliar el protocolo a Unicode.

## Objetivo y alcance

Se auditó codificación, tablas, validación, nombres, red, demos, entrada SDL/RmlUi, consola/chat, formatos de color, fuentes y 66 rutas de texto. Se enumeraron los 20 documentos de pantalla RML, plantilla, RCSS, adaptadores y renderer legacy relevantes. No se modificó código de producción.

## Versiones examinadas

| Referencia | Revisión | Fecha/nota |
|---|---|---|
| Cowbraten actual | `a4d01955c3855bba19e66df278007fefbdc5886f`, `cow-v1.1.0-rc.3` | 2026-11-20, “complete legacy text encoding boundaries” |
| Corrección precedente | `b5e2945` | “restore legacy characters in native text” |
| Cowbraten pre-Rml de comparación | `9cd196f30d1f07192603abb0b74eb881cd2f5abb`, `cow-v1.0.0` | 2026-09-04 |
| Bootstrap RmlUi | `91f809508cf8fb7c1ee895e0313b243ee7f728f1` | 2026-09-02 |
| p1xbraten upstream | `a7b83283d46efaa55f4188d55401148d2d318886` | 2025-04-03 |
| Sauerbraten incorporado | `02544480fe08326511cce3ca5299e0e25d8f132d`, SVN r6856 | 2024-02-01 |

Las tablas Cube y reglas de filtrado pertinentes no cambian entre las referencias inspeccionadas. No se infiere comportamiento de otras releases.

## Metodología y evidencia

1. Reconocimiento Git, módulos Rml, documentos, estilos, fuentes, red, input, streams y tests.
2. Extracción de las 256 entradas de `cubectype/cube2unichars` y comparación entre revisiones.
3. Rastreo de nombre local→servidor→remoto→consola/HUD/TAB/demo/config.
4. Búsqueda de todas las fronteras `Rml::String`, data models, `SetInnerRML`, inputs y conversiones existentes.
5. Probe compilado contra `stream.cpp` y `sauer_text_bridge.cpp`, no una reimplementación.
6. Probe de demo controlada contra `demo_library.cpp`.
7. `fc-query` sobre Lato empaquetada y DejaVu legacy de runtime.
8. Prueba visual del binario current y un build aislado en `/tmp` de Cowbraten pre-Rml.
9. Suite existente: 23 binarios, 309 aserciones, todos con exit 0.

Los artefactos diagnósticos versionados están bajo `tools/` dentro de este informe. No cambian el producto.

## Especificación comprobada

- Interno/red/demo: codificación Cube personalizada de un byte.
- 249 bytes `CT_PRINT`: `01-08`, `0E-1F`, `21-FF`.
- Seis bytes `CT_SPACE`: `09-0D`, `20`; no admitidos en nombres.
- NUL es terminador.
- Nombres: máximo 15 bytes Cube.
- Cube→Unicode tiene 249 salidas únicas; máximo U+0491; round trip de bytes 1–255 sin fallos.
- Cirílico: 50 puntos propios y alias visuales a latín; no todo Unicode cirílico.
- `¿¡`, griego, combining marks y emoji no son parte del repertorio probado.
- Formato: `\f` + código; consola Rml maneja `0-9`, `s`, `r`.

La tabla completa está en `CHARACTER_COMPATIBILITY_REFERENCE.csv` y la semántica en `LEGACY_CHARACTER_SPEC.md`.

## Cobertura real

| Métrica | Cobertura |
|---|---|
| Superficies/rutas | 66 inspeccionadas; 15 con ejecución directa/parcial; 51 sin prueba visual específica |
| Espacio de bytes | 256/256 clasificados; 255/255 no NUL en round trip |
| Corpus dirigido | 34 secuencias |
| Puntos de salida Cube | 249/249 inventariados |
| Cirílico propio | 50/50 identificado y comprobado contra fuentes |
| Documentos RML | 20/20 pantallas enumeradas; `test.rml` no es usuario |
| Pruebas | 605 comprobaciones: 602 PASS, 3 FAIL |
| Plataformas | Linux ejecutado; Windows/macOS/IME bloqueados |

No se afirma cobertura 100 % de combinaciones, contextos temporales o plataformas.

## Hallazgos confirmados

| Severidad | Cantidad de producción | IDs |
|---|---:|---|
| Critical | 0 | — |
| High | 5 | CHAR-001 a CHAR-005 |
| Medium | 1 | CHAR-006 |
| Low | 1 (infraestructura de pruebas) | CHAR-009 |

- CHAR-001: Lato predeterminada omite exactamente los 50 glifos cirílicos Cube; no hay fallback y frag feedback fuerza Lato.
- CHAR-002: Demo Library guarda metadata de protocolo Cube y la entrega directamente a Rml/filtros/índice.
- CHAR-003: Utilities carga Cube como UTF-8 y realiza las conversiones inversas incorrectamente al guardar/ejecutar.
- CHAR-004: el adaptador Legacy GUI copia texto Cube a Rml y devuelve fields UTF-8 a Cube sin adaptación.
- CHAR-005: Auto Ignore presenta el mismo fallo bidireccional y aplica longitud sobre bytes equivocados.
- CHAR-006: loading escapa markup pero no convierte Cube a UTF-8.
- CHAR-009: las pruebas actuales pasan pese a esos fallos.

## Hallazgos sospechosos

Dos Medium: CHAR-007 (escape `\f` terminal malformado) y CHAR-008 (contratos mixtos en editor/game setup). Permanecen `BLOCKED/SUSPECTED`; no deben corregirse sin fixture de reproducción.

## Compatibilidad legacy frente a RmlUi

La comparación visual confirmó:

- `áè`: visible en scoreboard pre-Rml y current con Lato.
- `Привет`: visible completo pre-Rml; current Lato muestra glifos ausentes; current con Legacy vuelve a mostrarlo completo.
- el contenido Cube llega correctamente al scoreboard actual: el fallo cirílico allí es de fuente, no de conversión.
- un archivo UTF-8 `áè Привет` cargado en Utilities pierde casi todo al tratar Cube como UTF-8.

La red base, `sendstring/getstring`, validación de nombre y grabación de mensajes demo no mostraron alteración. La desviación de demos aparece en el indexador moderno, después del parser de paquetes.

## Seguridad y robustez

No se confirmó inyección RML en chat/consola/frag/loading: existen escapes para caracteres de markup. Los símbolos RML son válidos en nombres y deben mostrarse literalmente, no rechazarse. La entrada inválida Unicode se descarta según `uni2cube`; no se observó crash. Queda pendiente probar control de color incompleto y fuzz de strings excesivas.

## Riesgos arquitectónicos

1. `std::string` no expresa Cube, UTF-8, archivo transformado o path.
2. La selección de fuente no está ligada al repertorio que produce el conversor.
3. Índices/config pueden persistir corrupción y sobrevivir al arreglo visual.
4. Adaptadores generic mezclan texto, recurso, número e identificador.
5. Tests source-based dan falsa confianza.

No se propone una refactorización global. Los helpers compartidos ya existen; falta aplicar contratos por campo y tests contractuales.

## Limitaciones

- Sin Windows/macOS, IME real, dead keys multiplataforma ni comparación de SDL por plataforma.
- Sin sesión remota multi-cliente legacy/current ni servidor externo.
- Chat/HUD de demo no se capturaron visualmente; comparten parsers normales y quedaron `STATIC VERIFIED`.
- No se ejecutó el producto cartesiano carácter×origen×superficie×operación×contexto.
- Las capturas se dejaron en `/tmp` y se registraron hashes, no se añadieron binarios al repo.
- Se redujeron pruebas a petición del usuario; los pendientes no se promovieron a PASS.

## Definition of Done de esta auditoría

- [x] Codificación real y conjunto finito identificados.
- [x] Cirílico, conversiones, fuentes, input, output, nombre, red, demos, persistencia y colores investigados.
- [x] 256 bytes inventariados y corpus generado desde tablas.
- [x] Regresión `áè` y otras clases comprobadas.
- [x] Superficies y causas compartidas documentadas.
- [x] Confirmados separados de sospechosos/bloqueados.
- [x] Matriz, transferencia y prompt generados.
- [x] Sin cambios funcionales de producción.
- [ ] Pruebas visuales de cada una de las 66 rutas: fuera de cobertura/tiempo.
- [ ] Windows/macOS/IME y red multi-cliente: entorno no disponible.

## Orden recomendado de implementación

1. Tests contractuales/repertorio y coverage de fuente.
2. Fuente default/fallback y overrides.
3. Demo Library y Legacy GUI, por amplitud y persistencia.
4. Utilities y Auto Ignore, incluyendo ida y vuelta.
5. Loading.
6. Sólo con reproducción: malformed colors y editor/setup.
7. Regresión cruzada de nombres desde Profile, consola, remoto, config y demo.

## Entregables

- `AUDIT_REPORT.md` — este resumen.
- `LEGACY_CHARACTER_SPEC.md` — contrato y repertorio.
- `CHARACTER_COMPATIBILITY_REFERENCE.csv` — 256 filas procesables.
- `TEXT_SURFACE_INVENTORY.md` — 66 rutas.
- `TEST_MATRIX.md` — resultados y reproducción.
- `FINDINGS.md` — nueve hallazgos.
- `ROOT_CAUSE_ANALYSIS.md` — agrupación causal.
- `IMPLEMENTATION_HANDOFF.md` — tareas IMP-001 a IMP-008.
- `IMPLEMENTATION_PROMPT.md` — prompt listo para Sol Medium.

## Estado del árbol

El estado inicial ya contenía numerosos archivos no rastreados (`artifacts/`, `packages/`, `session_reports/`, demos y binarios/tests). Se conservaron intactos. Los únicos archivos creados por la auditoría están bajo `docs/audits/character_compatibility/`. No se hicieron commits ni cambios de producción.
