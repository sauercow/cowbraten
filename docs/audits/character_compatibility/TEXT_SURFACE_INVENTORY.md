# Inventario de superficies de texto

## Criterio

Una “superficie” es una ruta con contrato de origen, operación o renderizado distinguible; no cada etiqueta estática. `STATIC VERIFIED` significa que se recorrió la ruta en código, no que se haya visto en pantalla. `PASS` y `FAIL` se reservan a ejecución. Las rutas de motor legacy se incluyen porque alimentan o sirven de referencia a RmlUi.

| ID | Superficie | Origen | Entrada/salida | Función | Archivo | Codificación | Estado | Evidencia |
|---|---|---|---|---|---|---|---|---|
| TS-001 | Nombre local, consola `name` | teclado/script/config | E/S | `switchname` | `src/fpsgame/client.cpp:150-163` | UTF-8 SDL→Cube; estado Cube | STATIC VERIFIED | filtro y `MAXNAMELEN` |
| TS-002 | Nombre remoto, alta inicial | red | E | parser `N_INITCLIENT` | `src/fpsgame/client.cpp:1633-1656` | protocolo Cube | STATIC VERIFIED | `getstring` + `filtertext` |
| TS-003 | Cambio de nombre remoto | red/demo | E | parser `N_SWITCHNAME` | `src/fpsgame/client.cpp:1662-1673` | protocolo Cube | STATIC VERIFIED | filtra y actualiza cachés |
| TS-004 | Validación servidor de nombre | red | E/S | `N_SWITCHNAME` | `src/fpsgame/server.cpp:3362-3368` | Cube | STATIC VERIFIED | filtro y broadcast |
| TS-005 | Persistencia de nombre/config | config/script | E/S | variables y `writecfg` | `src/fpsgame/fps.cpp:883`; `src/engine/command.cpp` | Cube en memoria, archivo UTF-8 | STATIC VERIFIED | frontera de stream |
| TS-006 | Perfil: nombre actual | estado de juego | salida | `readname`, `syncname` | `src/cowbraten/ui/profile_api.cpp:91-108`; `rml_profile.cpp` | Cube→UTF-8 | PASS | regresión `áè` y puente |
| TS-007 | Perfil: edición de nombre | SDL/RmlUi | entrada | `writename` | `src/cowbraten/ui/profile_api.cpp:100-108` | UTF-8→Cube | PASS | conversión y valor canónico |
| TS-008 | Perfil: nombres guardados | config | E/S | `readsavedname`, `savename`, `deletename` | `src/cowbraten/ui/profile_api.cpp:111-139` | Cube↔UTF-8 | STATIC VERIFIED | ambas fronteras presentes |
| TS-009 | Perfil: input, cursor, selección, pegado | SDL/RmlUi | entrada | `ProcessTextInput`, system interface | `src/cowbraten/ui/ui.cpp:58-66,1406-1413` | UTF-8 | STATIC VERIFIED | RmlUi/SDL; IME multiplataforma pendiente |
| TS-010 | Scoreboard/TAB: jugadores | estado de juego/demo | salida | `RmlScoreboard::update` | `src/cowbraten/ui/rml_scoreboard.cpp:207-264` | Cube→UTF-8 | PASS | `áè` y cirílico con fuente Legacy |
| TS-011 | Scoreboard: espectadores | estado de juego/demo | salida | `RmlScoreboard::update` | `src/cowbraten/ui/rml_scoreboard.cpp:277-288` | Cube→UTF-8 | STATIC VERIFIED | comparte `row.name` |
| TS-012 | Scoreboard: equipos | estado de juego | salida | `RmlScoreboard::update` | `src/cowbraten/ui/rml_scoreboard.cpp:207-307` | Cube→UTF-8 para nombres de fila | STATIC VERIFIED | títulos estáticos/equipo |
| TS-013 | Scoreboard: servidor/modo/mapa | servidor/estado | salida | `RmlScoreboard::update` | `src/cowbraten/ui/rml_scoreboard.cpp:149-171` | Cube→UTF-8 | STATIC VERIFIED | `plain_cube_text` |
| TS-014 | Scoreboard legacy de referencia | estado | salida | legacy scoreboard | `src/fpsgame/scoreboard.cpp` | Cube + fuente legacy | PASS | capturas pre-Rml con `áè`, `Привет` |
| TS-015 | Frag feedback: atacante/víctima | estado | salida | `plainname`, `settext` | `src/cowbraten/ui/rml_frag_feedback.h:130-206` | Cube→UTF-8→RML escapado | FAIL | fuente Lato forzada, CHAR-001 |
| TS-016 | Killfeed/mensajes de muerte de consola | red/estado | salida | `conoutf`, `colorname` | `src/fpsgame/client.cpp`; `weapon.cpp` | Cube + códigos de color | STATIC VERIFIED | llega a chat/consola Rml |
| TS-017 | HUD de juego: vida/arma/munición | estado | salida | `RmlGameplayHud::sync` | `src/cowbraten/ui/rml_gameplay_hud.h` | numérico/ASCII | NOT APPLICABLE | no incorpora texto legacy de jugador |
| TS-018 | HUD de puntuación de partida | estado | salida | `RmlMatchScoreHud` | `src/cowbraten/ui/rml_match_score_hud.*` | numérico/ASCII/equipos fijos | NOT APPLICABLE | pruebas de lógica |
| TS-019 | Texto de partículas sobre jugadores/chat | red/estado | salida | `particle_textcopy` | `src/fpsgame/client.cpp:1571-1585`; `ai.cpp` | Cube, renderer legacy | STATIC VERIFIED | no cruza RmlUi |
| TS-020 | Objetivos CTF/Collect y avisos | red/estado | salida | `conoutf`, `particle_textcopy` | `src/fpsgame/ctf.h`; `collect.h` | Cube, renderer legacy/consola | STATIC VERIFIED | ruta indirecta a Rml chat |
| TS-021 | Chat global: entrada/compositor | teclado/clipboard/history | E/S | legacy `inputcommand`, `RmlChat::update` | `src/engine/console.cpp`; `src/cowbraten/ui/rml_chat.cpp:223-243` | buffer Cube→segmentos UTF-8 | PASS | cursor se divide por byte Cube |
| TS-022 | Chat de equipo | teclado/red | E/S | `sayteam`, `N_SAYTEAM` | `src/fpsgame/client.cpp:1096,1575-1585` | Cube | STATIC VERIFIED | mismo feed Rml |
| TS-023 | Historial/feed de chat | consola del motor | salida | `pushline` | `src/cowbraten/ui/rml_chat.cpp:96-114` | Cube→UTF-8→markup | PASS | conversión y escape |
| TS-024 | Nombres de remitente en chat | estado | salida | `chatcolorname`, `conoutf` | `src/fpsgame/client.cpp:1093-1096` | Cube + `\fX` | STATIC VERIFIED | procesado por TS-023 |
| TS-025 | Mensajes de servidor/admin | red | salida | parsers `N_SERVMSG`, auth | `src/fpsgame/client.cpp:2007-2064` | Cube filtrado | STATIC VERIFIED | consola/chat Rml |
| TS-026 | Consola moderna: líneas | motor/scripts/red | salida | `RmlConsole::pushline` | `src/cowbraten/ui/rml_console.cpp:90-108` | Cube→UTF-8→markup | PASS | escape de RML cubierto |
| TS-027 | Consola moderna: comando/input | teclado/clipboard/history | E/S | `RmlConsole::update` | `src/cowbraten/ui/rml_console.cpp:234-256` | Cube→UTF-8 visible; edición legacy | PASS | límites de cursor por byte |
| TS-028 | Consola legacy | motor | E/S | `drawconsole`, `inputcommand` | `src/engine/console.cpp:60-170,318-345` | Cube + fuente legacy | STATIC VERIFIED | referencia funcional |
| TS-029 | Autocompletado e historial | command engine | E/S | `complete`, history | `src/engine/console.cpp` | Cube | STATIC VERIFIED | Rml sólo refleja buffer |
| TS-030 | Códigos de color en chat/consola Rml | cualquier texto formateado | salida | `consoletext::markup` | `src/cowbraten/ui/rml_console_text.h:11-63` | UTF-8 + `\fX` | PASS | 0-9/s/r y escape HTML |
| TS-031 | Código de color terminal malformado | script/servidor inválido | salida | `sauertext::utf8`, `markup` | `sauer_text_bridge.cpp:33-69`; `rml_console_text.h:46-61` | control crudo | SUSPECTED | CHAR-007 |
| TS-032 | Menú de juego: jugador/servidor/modo/mapa/equipo | estado | salida | `RmlGameMenu::update` | `src/cowbraten/ui/rml_game_menu.cpp:105-135` | Cube→UTF-8 | STATIC VERIFIED | `plain_cube_text` |
| TS-033 | Sistema/admin: servidor y jugadores | estado remoto | salida | `RmlSystem::refresh` | `src/cowbraten/ui/rml_system.cpp:96-122` | Cube→UTF-8 | STATIC VERIFIED | puente presente |
| TS-034 | Browser: descripción/mapa/modo/estado | servidor no confiable | salida | `makerow` | `src/cowbraten/ui/rml_server_browser.cpp:210-230` | Cube→UTF-8 | STATIC VERIFIED | puente presente |
| TS-035 | Browser: filtro/búsqueda | RmlUi | entrada | `filterinput` | `src/cowbraten/ui/rml_server_browser.cpp:512-522` | UTF-8 sólo UI | STATIC VERIFIED | no se reinyecta al motor |
| TS-036 | Browser: conexión/contraseña | RmlUi | entrada | actions | `src/cowbraten/ui/rml_server_browser.cpp` | dirección ASCII; secreto opaco | STATIC VERIFIED | no es nombre Cube |
| TS-037 | Legacy GUI: título/tabs/labels/texto | scripts/engine GUI | salida | `begin`, `control` | `src/cowbraten/ui/rml_legacy_gui.cpp:102-157` | Cube usado como UTF-8 | STATIC VERIFIED / FAIL | CHAR-004 |
| TS-038 | Legacy GUI: fields/editors | scripts/config | E/S | `control`, `change` | `src/cowbraten/ui/rml_legacy_gui.cpp:127-157,227-235` | Cube→Rml ausente; UTF-8→Cube ausente | STATIC VERIFIED / FAIL | CHAR-004 |
| TS-039 | Legacy GUI: previews/resources | scripts | salida | `renderpreviews` | `src/cowbraten/ui/rml_legacy_gui.cpp:189-215` | identificadores/rutas, no texto | STATIC VERIFIED | no convertir indiscriminadamente |
| TS-040 | Settings: lista Auto Ignore | config Cube | E/S | `refreshchat`, `commitautoignorename` | `src/cowbraten/ui/rml_settings.cpp:4619-4678` | frontera ausente | STATIC VERIFIED / FAIL | CHAR-005 |
| TS-041 | Settings: key bindings | engine/config | E/S | keybinding adapter | `src/cowbraten/ui/keybindings_api.*`; `rml_settings.cpp` | nombres de teclas/acciones ASCII | STATIC VERIFIED | sin texto de jugador |
| TS-042 | Settings: autoexec/configurables | config/scripts | E/S | routes/settings bridge | `src/cowbraten/ui/rml_settings.cpp`; `sauer_settings_bridge.cpp` | contratos mixtos | SUSPECTED | probar cadenas Cube extendidas |
| TS-043 | Settings: nombres de recursos/paquetes | filesystem/config | E/S | settings models | `src/cowbraten/ui/settings_api.cpp` | ruta/plataforma o ASCII | STATIC VERIFIED | no deben pasar por Cube global |
| TS-044 | Pantalla de carga: caption/progreso | motor | salida | `RmlLoading::present` | `src/cowbraten/ui/rml_loading.h:65-103` | Cube usado como UTF-8 | STATIC VERIFIED / FAIL | CHAR-006 |
| TS-045 | Pantalla de carga: nombre/info mapa | world/config | salida | `RmlLoading::background` | `src/cowbraten/ui/rml_loading.h:65-119` | Cube usado como UTF-8 | STATIC VERIFIED / FAIL | CHAR-006 |
| TS-046 | Pantalla de carga: ruta de mapshot | resource path | salida | `RmlLoading::present` | `src/cowbraten/ui/rml_loading.h:109-117` | identificador de recurso | STATIC VERIFIED | contrato distinto de texto visible |
| TS-047 | Utilidades: cargar Notepad | archivo UTF-8 | salida | `loadtext`, `loadnotepad` | `sauer_utility_bridge.cpp:22-30`; `rml_utilities.cpp:94-103` | disco UTF-8→Cube→Rml sin reconversión | FAIL | reproducción visual, CHAR-003 |
| TS-048 | Utilidades: guardar Notepad | RmlUi | salida a archivo | `savetext` | `sauer_utility_bridge.cpp:33-40`; `rml_utilities.cpp:107-110` | UTF-8 entregado a writer que espera Cube | STATIC VERIFIED / FAIL | CHAR-003 |
| TS-049 | Utilidades: Scratchpad ejecutar | RmlUi | entrada a script | `executecommands` | `sauer_utility_bridge.cpp:43-47`; `rml_utilities.cpp:114-119` | UTF-8 entregado a parser Cube | STATIC VERIFIED / FAIL | CHAR-003 |
| TS-050 | Utilidades: portapapeles | SDL | E/S | `readclipboard`, `writeclipboard` | `sauer_utility_bridge.cpp:50-62`; `rml_utilities.cpp:121-139` | UTF-8 extremo a extremo | PASS | no requiere conversión Cube |
| TS-051 | Editor: estado/mapa actual | engine/editor | salida | `RmlEditor::refresh` | `src/cowbraten/ui/rml_editor.cpp:200-251` | contratos Cube/identificador mezclados | SUSPECTED | visual extendida pendiente |
| TS-052 | Editor: lista de mapmodels | config/model assets | E/S | `mapmodels`, filter | `src/cowbraten/ui/rml_editor.cpp:219-242,377` | rutas/labels sin contrato explícito | SUSPECTED | no convertir rutas ciegamente |
| TS-053 | Game setup: modos/descripciones | engine estático | salida | `RmlGameSetup::refresh` | `src/cowbraten/ui/rml_game_setup.cpp` | cadenas Cube/ASCII | SUSPECTED | corpus extendido no ejecutable sin fixture |
| TS-054 | Game setup: mapas/campañas | filesystem/scripts | E/S | setup API/model | `src/cowbraten/ui/game_setup_api.*`; `rml_game_setup.cpp` | rutas/labels mixtos | SUSPECTED | separar texto de identificador |
| TS-055 | Demo en reproducción: mapa/modo/cámara | demo/estado | salida | `RmlDemoPlayer::update` | `src/cowbraten/ui/rml_demo_player.cpp:123-136` | Cube→UTF-8 | STATIC VERIFIED | puente presente |
| TS-056 | Demo en reproducción: chat/HUD/scoreboard | paquetes de demo | salida | parsers normales de cliente | `src/fpsgame/client.cpp`; modelos HUD | Cube | PASS parcial | scoreboard visual; chat/HUD no visualizados |
| TS-057 | Biblioteca demos: metadata jugador/equipo/servidor | parser de demo | salida | `read_demo`, `rebuild` | `src/cowbraten/ui/demo_library.cpp:207-325`; `rml_demo_manager.cpp:243-300` | Cube usado como UTF-8 | FAIL | probe controlado, CHAR-002 |
| TS-058 | Biblioteca demos: índice persistente | índice local | E/S | `load`, `save` | `src/cowbraten/ui/demo_library.cpp:559-617` | bytes percent-encoded sin tipo | STATIC VERIFIED / FAIL | perpetúa metadata Cube |
| TS-059 | Biblioteca demos: buscar/filtrar jugadores | RmlUi + metadata | E/S | `Library::query` | `src/cowbraten/ui/demo_library.cpp:764-797` | filtro UTF-8 contra Cube | STATIC VERIFIED / FAIL | CHAR-002 |
| TS-060 | Biblioteca demos: nombre/rename/move | filesystem/RmlUi | E/S | `rename_entry`, `move_entry` | `src/cowbraten/ui/demo_library.cpp:834-890` | ruta de plataforma/UTF-8 | STATIC VERIFIED | no es metadata Cube |
| TS-061 | Demos HD | paquetes `.dmohd` | E/S | `read_demo`/playback | `src/cowbraten/ui/demo_library.cpp:403-489` | metadata Cube, contenedor distinto | STATIC VERIFIED / FAIL | comparte CHAR-002 |
| TS-062 | Diálogos, tooltips, placeholders estáticos RML | documentos RML | salida | Rml documents | `data/cowbraten/ui/default/screens/*.rml` | UTF-8 de recurso | STATIC VERIFIED | no son datos legacy |
| TS-063 | Texto dinámico por `data-rml` | modelos Rml | salida | data binding | documentos/modelos Rml | UTF-8/markup | STATIC VERIFIED | consola escapa; bindings normales son texto |
| TS-064 | `SetInnerRML` manual frag/loading/HUD | estado | salida | `settext` locales | `rml_frag_feedback.h`; `rml_loading.h`; `rml_gameplay_hud.h` | requiere escape y UTF-8 válido | STATIC VERIFIED | frag escapa; loading escapa sin convertir |
| TS-065 | Cambio de fuente/tema/resolución | settings/UI lifecycle | salida | `applyinterfacepreferences` | `src/cowbraten/ui/ui.cpp:232-246` | no cambia contenido | PASS parcial | fuente Legacy recupera cirílico; rebuild pendiente |
| TS-066 | Destrucción/recreación de modelos UI | lifecycle/map change | E/S | `init`, `shutdown`, `update` | `src/cowbraten/ui/ui.cpp:917-1024,1450-1490` | depende de cada modelo | STATIC VERIFIED | no prueba temporal visual completa |

## Cobertura cuantitativa

Se identificaron 66 rutas/superficies. Se inspeccionaron estáticamente las 66; 15 tuvieron ejecución directa o parcial (algunas comparten una prueba visual) y 51 carecen de una prueba visual específica. Seis rutas están marcadas `SUSPECTED` y dos `NOT APPLICABLE`. “Inspeccionada” no equivale a “aprobada”: las rutas con `STATIC VERIFIED / FAIL` son defectos demostrados por contrato de tipos y llamadas, aunque no se pulsara cada control.

## Documentos y recursos cubiertos

Se enumeraron los 20 documentos de pantalla de `data/cowbraten/ui/default/screens`, la plantilla `app_shell.rml`, 23 hojas RCSS, el tema `modern-metallic`, la única fuente empaquetada Lato y la fuente legacy externa cargada en runtime. `test.rml` se considera superficie de desarrollo, no de usuario.
