# Análisis de causas raíz

## Modelo causal

```text
                    ┌─ font Lato 199/249 ──> glifo ausente en casi todo RmlUi
Cube (estado/red) ──┼─ puente explícito ────> UTF-8 correcto ──> RmlUi
                    └─ std::string sin tipo ─> bytes Cube como UTF-8 ─> vacío/mojibake/filtro roto
                                         ├─ demos/index/search
                                         ├─ legacy GUI
                                         ├─ auto ignore
                                         └─ loading

RmlUi UTF-8 ──> ausencia de conversión inversa ──> parser/filtro Cube
                                         ├─ legacy GUI fields
                                         ├─ auto ignore
                                         └─ utilities save/execute
```

## RC-01 — Contratos de codificación implícitos en `char*`/`std::string`

**Hallazgos:** CHAR-002, CHAR-003, CHAR-004, CHAR-005, CHAR-006 y riesgo CHAR-008.

La arquitectura tiene al menos cuatro clases de cadenas materialmente distintas:

1. Cube de estado/protocolo/script.
2. UTF-8 de RmlUi/SDL clipboard.
3. UTF-8 en archivo transformado por streams del motor.
4. paths/identificadores de recurso, que no son texto de juego.

Todas se expresan como `char*` o `std::string`. La corrección reciente añadió `sauertext::{utf8,cube}`, pero únicamente en rutas conocidas. Buscar sus usos muestra las rutas reparadas (perfil, chat, consola, scoreboard, frag, game menu, browser, system, demo player) y, por contraste, adaptadores todavía directos.

**Conclusión:** justifica centralizar la frontera, no reemplazar todas las cadenas por una gran refactorización. Debe existir un contrato documentado y helpers usados en cada adaptador. Los paths nunca deben pasar por conversión Cube por defecto.

## RC-02 — Fuente de interfaz no alineada con el repertorio del protocolo

**Hallazgo:** CHAR-001.

La conversión produce correctamente 249 puntos Unicode, pero la familia predeterminada sólo cubre 199. No existe fallback configurado. Además, frag feedback fuerza la familia, de modo que la preferencia de usuario no se propaga. Esto explica el patrón “correcto en consola/legacy, invisible en HUD/TAB” incluso cuando los bytes y UTF-8 son correctos.

**Conclusión:** cobertura de fuente es una invariante de compatibilidad y debe validarse con la tabla real. Un toggle manual no es solución por defecto ni cubre overrides.

## RC-03 — Adaptadores demasiado genéricos para contratos heterogéneos

**Hallazgos:** CHAR-003, CHAR-004, CHAR-008 y parte de CHAR-006.

Los modelos Utilidades y Legacy GUI transportan con el mismo tipo valores editables, texto visible, números, iconos y paths. Una conversión “en todas partes” dañaría recursos; ninguna conversión daña texto. Se requiere clasificación por campo/operación.

**Conclusión:** solución local estructurada por tipo de campo. No se recomienda una normalización global de `std::string` ni ampliar protocolo a Unicode.

## RC-04 — Persistencia perpetúa representación sin metadatos

**Hallazgos:** CHAR-002 y CHAR-005.

El índice de demos v1 percent-encodea bytes sin decir si son Cube o UTF-8. Auto Ignore persiste el valor corrompido después de filtrar bytes UTF-8 como Cube. Corregir sólo el render no repara búsqueda, matching ni datos ya guardados.

**Conclusión:** cada corrección debe cubrir ida y vuelta y política para estado previo: reindexar demo metadata desde la demo fuente; canonicalizar y reescribir Auto Ignore al confirmar.

## RC-05 — Pruebas estructurales no ejercitan fronteras

**Hallazgo:** CHAR-009.

Los 309 checks existentes pasaron. No ejecutan los 249 bytes, conversión inversa, coverage de TTF, demo packet→model ni stream→editor→stream. Por eso una llamada ausente puede sobrevivir aunque otras superficies ya estén corregidas.

## Fallos por categoría

| Categoría | Hallazgos | Causa compartida |
|---|---|---|
| Conversión | 002–006 | RC-01 |
| Validación | 005; riesgo 008 | UTF-8 filtrado como Cube o contrato desconocido |
| Entrada | 003–005 | inversa ausente; límites en unidad equivocada |
| Render/fuente | 001 | RC-02 |
| Persistencia | 002, 005 | RC-04 |
| Serialización | ninguno en protocolo base | tablas/send/get conservan bytes; biblioteca demo interpreta mal después |
| Integración RmlUi | 001–006 | frontera y font coverage |
| Robustez | 007 | secuencia de formato incompleta sin política |
| Arquitectura/test | 008–009 | RC-03/RC-05 |

## Qué debe centralizarse

- Sí: helpers Cube↔UTF-8 ya existentes, pruebas contractuales, tabla/repertorio y validación de font coverage.
- Sí, por adaptador: funciones explícitas `visible_cube_text`, `editable_cube_value`, `resource_identifier` o equivalentes.
- No: conversión indiscriminada de todo `std::string`, rutas, IDs o clipboard.
- No: normalización Unicode general, NFC/NFD o cambios de protocolo.
- No: un único parche visual por pantalla sin round trip y test cruzado.

## Orden causal recomendado

1. Fijar invariantes/tests de tabla y fuente.
2. Resolver cobertura de fuente/overrides para que las pruebas visuales sean diagnósticas.
3. Corregir fronteras compartidas de alto impacto: demo library y legacy GUI.
4. Corregir adaptadores específicos: utilities, auto ignore, loading.
5. Investigar fixtures editor/game setup y escape malformado; sólo modificar si se confirma.
6. Ejecutar regresión cruzada nombre local/remoto/demo/config y todas las superficies dependientes.
