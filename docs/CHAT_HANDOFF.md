# CHAT HANDOFF — Purple Hole Wallpapers

Перед началом работы перепроверять GitHub main и локальный checkout. Этот файл фиксирует подтверждённое состояние на 2026-11-29.

## Цель

Специализированный форк/производная linux-wallpaperengine, запускающая только GARGANTUA-Δ9. Не greenfield и не wrapper: полезный upstream код сохраняется избирательно, Sokol App/GFX заменяется native Vulkan 1.2 + Xlib, ненужные универсальные функции и зависимости удаляются после аудита. Аудио исключено навсегда.

## Проверенное состояние репозитория

Последний проверенный HEAD: f8f431ab694946fb21626a304203bbdaee25111d.

Текущий checkout — подготовительный репозиторий, ещё не buildable fork:
- присутствуют scene/, docs/ и четыре локальных Agent Skills;
- корневого xmake.lua нет;
- полного upstream src/, third_party/ и build files пока нет;
- upstream ancestry в текущую Git history ещё не интегрирована/не подтверждена;
- renderer не реализован, сборка целевого приложения не запускалась.

Upstream snapshot исследован удалённо: AzPepoze/linux-wallpaperengine, commit dbc43d6447609a8845817fe0d5fb5bc473bee625. Его xmake.lua использует C++20 и объявляет Sokol, linmath, Vulkan headers, LZ4, cJSON, stb, miniaudio, QuickJS, Slang runtime, X11/Xcursor/Xi, FFmpeg/VA-API/DRM и optional web/Wayland/MPRIS. Это исходная карта, а не целевой список зависимостей.

Upstream license: GPL-3.0-or-later. Сохранять лицензию, copyright headers и third-party notices перед импортом исходников.

Scene source: Gargantua-Delta9, branch fix/vulkan-hdr-camera-x11, commit 34bac7b1662ef22ba31f9f7e76cb706983fb34d7, PR #1. PR содержит scene-specific changes, launcher и несколько patches, но не полный исходный код движка.

## Решения

1. Native Vulkan 1.2 + Xlib; Sokol App/GFX не входит в целевой runtime.
2. Сохранить xmake на начальном этапе после импорта upstream.
3. Четыре shader stage компилировать в SPIR-V build-time; runtime Slang исключить.
4. Два фиксированных pass: raymarch → RGBA16F intermediate при scale 0.55; post → swapchain.
5. X11 first: Xlib, XRandR, EWMH, optional XI2 raw click.
6. Сохранять полезные upstream utilities/logic только если их можно отделить от ненужных dependencies.
7. Не добавлять VMA, vk-bootstrap, Volk, Vulkan-Hpp или render graph без конкретной необходимости.
8. SceneScript переносить в typed C++ SceneState после инвентаризации uniforms/logic.
9. Не включать audio, PKG/VFS, QuickJS, video/web/MPRIS, generic 3D/text/particle layers, transitions и multi-wallpaper manager.
10. Пауза только если active window имеет одновременно _NET_WM_STATE_MAXIMIZED_HORZ и _NET_WM_STATE_MAXIMIZED_VERT; fullscreen не эквивалентен maximized.

## Baseline

1920×1080 screenshot реального X11 окна lwe-desktop HDMI-A-0 6557 получен 2026-11-29 через ImageMagick import -window 0x4a0002e. xwininfo подтвердил геометрию 1920×1080. XID session-specific. Screenshot прикреплён к разговору, но не добавлен в Git.

Не хватает exact launch command, точного локального engine commit/build identity, runtime log, подтверждения стабильного интервала/FPS и фактического размера старого raymarch target. Stage 0 не завершён полностью.

## Следующая задача

1. Следовать UPSTREAM_FORK.md: определить безопасный способ traceable upstream integration.
2. Импортировать полный upstream source tree на pinned commit, сохранив license/provenance.
3. Собрать pinned upstream без изменений на target environment.
4. Сопоставить patches PR #1 с upstream файлами и адаптировать scene-specific изменения.
5. Построить dependency map по DEPENDENCY_AUDIT.md.
6. Только после этого начать staged Sokol → native Vulkan replacement и удаление ненужных функций.

Не создавать standalone Vulkan/X11 skeleton до интеграции upstream source и воспроизведения исходной сборки.

## Среда

Исторически проверенная среда: Linux Mint Cinnamon X11, AMD Radeon RX 5600 XT / RADV NAVI10, HDMI-A-0, 1920×1080. Перепроверять на машине перед тестом.

## Чтение
1. AGENTS.md
2. docs/UPSTREAM_FORK.md
3. docs/DEVELOPMENT_PLAN.md
4. docs/DEPENDENCY_AUDIT.md
5. docs/BASELINE_CAPTURE.md
6. Relevant skill under .agents/skills/.