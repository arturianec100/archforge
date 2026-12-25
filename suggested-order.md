**Волна 1: ассеты и загрузка (фундамент для остальных)**
1. `resource_formats`: здесь решается Q-006 (формат рантайма). От него зависят `cooker` и `resource_loader`.
2. `bundles`: бэкенд архивов для `vfs`. Загрузчик и экран загрузки опираются на его чанки.
3. `resource_loader`: нужны `resource_formats`, `vfs` и `bundles`.
4. `cooker`: desktop-only, пишет в формат из п. 1. Для glTF понадобится `meshoptimizer`, которого нет в `libs/README.md` (verify).

**Волна 2: небольшие модули без спорных решений**
5. `tween`: зависит только от уже существующих `reflection`, `clock` и `eventloop`. Хорошо подходит, чтобы отработать процесс на простом модуле.
6. `telemetry`: после `bundles`, нужен журнал загрузки ассетов.
7. `profiler`: данные без UI, зависит от `diagnostics` и `clock`.
8. `gizmo`: отладочная отрисовка для `physics` и редактора, поэтому должен идти до `physics`.
9. `savegame`: зависит только от существующих доков. Если фаза P2 нужна раньше P11, поднимите его сюда.

**Волна 3: сцена, физика, анимация**
10. `scene_loader`: после `resource_loader`.
11. `render_extract`: нужны `scene`, `ecs`, `renderer` и `materials`, все они уже есть.
12. `physics`: после `gizmo`.
13. `character_controller`: после `physics`.
14. `rigging`: нужны клипы из `resource_formats` и `scene`.
15. `audio`: сначала спайк по Q-007 (sdl_mixer или другое). Без результатов спайка документ писать нельзя.

**Волна 4: геймплей (P11)**
16. `game_framework`: после `ecs` и `eventloop`, триггеры удобнее после `physics`.
17. `third_person_camera`: после `physics` и `character_controller`.

**Волна 5: экран загрузки и редактор (последние)**
18. `loading_screen`: после `bundles` и `resource_loader`.
19. `editor_state`: зависит от ADR-029 и доков `ecs` и `scene`.
20. `editor_panels`: после `editor_state` и `gui`.
21. `editor_viewport`: после `editor_state` и `gizmo`.
