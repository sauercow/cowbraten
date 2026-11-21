# Prompt para Sol Medium

Trabaja en `/home/gh/cowbraten` como implementador. La investigación ya está terminada: no repitas una auditoría abierta ni amplíes el alcance. Lee, en este orden:

1. `docs/audits/character_compatibility/IMPLEMENTATION_HANDOFF.md`
2. `docs/audits/character_compatibility/FINDINGS.md`
3. `docs/audits/character_compatibility/ROOT_CAUSE_ANALYSIS.md`
4. `docs/audits/character_compatibility/LEGACY_CHARACTER_SPEC.md`
5. `docs/audits/character_compatibility/TEST_MATRIX.md`
6. `docs/audits/character_compatibility/CHARACTER_COMPATIBILITY_REFERENCE.csv`

Objetivo: implementar las correcciones confirmadas CHAR-001 a CHAR-006 y la cobertura CHAR-009, respetando exactamente el alfabeto Cube legacy. CHAR-007/008 sólo pueden modificarse si primero incorporas una prueba que reproduzca el defecto; de lo contrario déjalos documentados.

Orden obligatorio:

1. IMP-001: convierte los probes de auditoría en tests mantenibles de los 256 valores, canonización, límites y font coverage. Ejecuta y registra el baseline; las pruebas de defectos deben fallar antes del cambio pertinente.
2. IMP-002: garantiza 249/249 glifos con la configuración predeterminada, elimina overrides de Lato que rompen la preferencia y valida empaquetado/licencia/fallback.
3. IMP-003: corrige Demo Library distinguiendo metadata Cube de paths UTF-8; resuelve índice v1 mediante migración inequívoca o reindex seguro.
4. IMP-004: corrige Legacy GUI por tipo de control; convierte texto/fields, no recursos/números/IDs.
5. IMP-005: corrige Utilities por operación: load Cube→UTF-8; save/execute UTF-8→Cube; clipboard permanece UTF-8.
6. IMP-006: corrige Auto Ignore en ambos sentidos y aplica el límite después de convertir a Cube.
7. IMP-007: convierte caption/progress/map text de Loading antes de escapar; no conviertas mapshot.
8. IMP-008: sólo con reproducción previa, cierra color terminal y campos editor/setup.

Restricciones:

- No cambies `cube2unichars`, `uni2cubechars`, `filtertext`, protocolo, formato de paquetes ni `MAXNAMELEN=15` salvo que una prueba demuestre un defecto en su implementación histórica; la auditoría no lo encontró.
- No aceptes Unicode genérico ni añadas normalización NFC/NFD. La identidad normativa es Cube; alias como `Привет → Пpивeт` son comportamiento legacy.
- No conviertas indiscriminadamente `std::string`: paths, IDs, iconos y SDL clipboard tienen contratos distintos.
- No ocultes pérdidas con sustituciones silenciosas nuevas.
- Preserva cambios existentes del usuario y evita refactors no requeridos.
- Para cada tarea: añade prueba que falla, implementa el cambio mínimo compartido, ejecuta pruebas específicas y luego regresión cruzada.

Corpus mínimo obligatorio: los 249 bytes imprimibles de la CSV, seis `CT_SPACE`, `áè`, `##áè`, todos los 50 puntos cirílicos propios, `Привет`, `Ёжик`, mezclas latín/cirílico, `<>&"'`, colores `0-9/s/r`, límites 14/15/16 y entradas incompatibles `¿¡`, griego, combining mark y emoji con el resultado legacy esperado.

Regresión cruzada obligatoria: Profile y consola (entrada), nombre remoto, scoreboard, frag feedback, chat, consola, game menu, system/admin, Demo Library, cambio de nombre, reload de config, demo playback, hide/show y reconstrucción. Comprueba contenido interno además de apariencia.

Antes de terminar:

- ejecuta la suite completa y los nuevos tests;
- ejecuta smoke visual comparativo con fuente default para `áè` y cirílico;
- confirma instalación sin depender accidentalmente de un árbol Sauer externo;
- muestra `git diff --check` y el estado Git;
- entrega resumen por `IMP-*`, archivos cambiados, pruebas antes/después, resultados visuales, riesgos pendientes y cualquier desviación justificada.

No declares CHAR-007/008 resueltos sin reproducción. No marques una plataforma no ejecutada como PASS.
