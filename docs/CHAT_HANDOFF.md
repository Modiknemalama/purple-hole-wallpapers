# CHAT HANDOFF — Purple Hole Wallpapers

Этот файл предназначен для передачи разработки в новый чат/контекст. Он фиксирует актуальное состояние и следующие действия; при расхождении с кодом всегда перепроверять GitHub.

## Проект

- Repository: https://github.com/Modiknemalama/purple-hole-wallpapers
- Branch: main
- Цель: собственная специализированная форк-реализация `linux-wallpaperengine`, запускающая только GARGANTUA-Δ9.
- Это не независимый greenfield проект и не wrapper: сохраняем upstream Git ancestry и полезные source modules, но заменяем Sokol graphics path собственным native Vulkan renderer. Весь целевой runtime должен жить в этом репозитории и собираться самостоятельно.

## Последнее подтверждённое состояние

Состояние проверено по последним изменениям main: удаление legacy scene metadata, добавление baseline capture procedure и уточнение семантики upstream CLI. При каждом новом чате перепроверяй актуальный HEAD ветки main; не полагайся на hash из старой передачи контекста.

В коммите [9ad8c803114aaefabcb9c7e7ac941adf3c52762b](https://github.com/Modiknemalama/purple-hole-wallpapers/commit/9ad8c803114aaefabcb9c7e7ac941adf3c52762b) удалены sound layer и sound property из scene JSON, WAV и scene.pkg. Код сцены содержит один визуальный объект. Сборка не запускалась: исходники приложения ещё не созданы.

На 2026-11-29 получен native screenshot именно окна `linux-wallpaperengine`: X11 window `lwe-desktop HDMI-A-0 6557`, ID `0x4a0002e` на момент захвата, геометрия 1920×1080. Снимок создан ImageMagick `import -window 0x4a0002e ...`, а не захватом root window; файл проверен как 1920×1080 RGBA. Он показывает чёрную сингулярность, яркий фиолетово-голубой аккреционный диск, звёздное поле, линзирование и post-process артефакты. Изображение пока приложено к чату, но не добавлено в Git. Точный launch command, commit старого движка, подтверждение 10-секундного стабильного интервала, FPS и runtime log ещё не записаны.

В репозитории есть:
- исходные файлы сцены (scene JSON, project JSON, effects/materials, четыре GLSL stage, preview/reference images);
- исследование upstream linux-wallpaperengine;
- план архитектуры, четыре локальных Agent Skills, технический reference index, расширенная база знаний и протокол baseline capture.

**Renderer ещё не реализован.** Не утверждать, что приложение собирается или запускается.

Источник сцены:
- repo: https://github.com/Modiknemalama/Gargantua-Delta9
- branch: fix/vulkan-hdr-camera-x11
- commit: 34bac7b1662ef22ba31f9f7e76cb706983fb34d7
- PR: https://github.com/Modiknemalama/Gargantua-Delta9/pull/1

Исследованный upstream engine:
- repo: https://github.com/AzPepoze/linux-wallpaperengine
- commit: dbc43d6447609a8845817fe0d5fb5bc473bee625

## Принятые решения

1. **Аудио отсутствует полностью и не будет добавляться.** Не создавать audio module, sound layer, WAV support, miniaudio integration или audio abstraction.
2. Runtime фиксирован под одну сцену. Не переносить generic wallpaper manager, VFS/PKG loader, QuickJS, video/web/3D/model/particle layers, transition system.
3. База форка: `AzPepoze/linux-wallpaperengine` commit `dbc43d6447609a8845817fe0d5fb5bc473bee625`; PR #1 в Gargantua-Delta9 содержит лишь 7 изменённых файлов и не является полным исходным кодом движка.
4. Целевой graphics path — native Vulkan 1.2 + Xlib. Sokol App/GFX не входит в целевой runtime; upstream Sokol сохраняется только в Git history/reference base.
5. Причина отказа от Sokol: официальный README по-прежнему помечает Vulkan backend как experimental; `sokol_app.h` перечисляет ограничения presentation controls. Это не доказывает конкретный frame-pacing дефект на RX5600 XT, но даёт основание предпочесть прямой Vulkan для фиксированной сцены.
6. Сохранять xmake первоначально; GLSL компилировать в SPIR-V build-time, Slang runtime не линковать. VMA не добавлять до доказанной необходимости.
7. Получить полный upstream source tree в Git-истории форка, затем выбрать независимые X11/utilities и удалить ненужные subsystem dependencies небольшими проверяемыми этапами.
8. Raymarch target: output × 0.55, RGBA16F для intermediate image; post pass сохраняет исходный gamma/output behavior.
9. Использовать PR #1 как источник scene-specific изменений и исправлений, но адаптировать их под native Xlib/Vulkan, а не сохранять Sokol-патчи как обязательную часть runtime.
10. Звуковые файлы и исходный PKG не нужны для целевого runtime; audio исключён полностью. Любые удаления runtime subsystems проводить после проверки зависимостей.

## Целевая среда для первого запуска

- Linux Mint, Cinnamon, X11.
- AMD Radeon RX 5600 XT / RADV NAVI10.
- Основной монитор в прежних тестах: HDMI-A-0, 1920×1080.
- Scale 0.55 даёт 1056×594 raymarch target.
- Цель: 60 FPS.

Это тестовая целевая среда, а не ограничение архитектуры на одну видеокарту.

## X11 behavior

- Создать Xlib window и задавать EWMH до map:
  - _NET_WM_WINDOW_TYPE_DESKTOP
  - _NET_WM_STATE_BELOW
  - _NET_WM_STATE_STICKY
  - _NET_WM_STATE_SKIP_TASKBAR
  - _NET_WM_STATE_SKIP_PAGER
- Один процесс — один output; --output HDMI-A-0, по умолчанию primary output.
- Cursor position — XQueryPointer.
- Click pulse — XInput2 XI_RawButtonPress на root, без grab. Если XI2 отсутствует, приложение продолжает работать без click pulse.
- Пауза — только если active window имеет одновременно _NET_WM_STATE_MAXIMIZED_HORZ и _NET_WM_STATE_MAXIMIZED_VERT. Не подменять проверкой fullscreen. Это ранее отдельно уточнялось пользователем.

## Scene semantics to preserve

- OUTPUT_SCALE = 0.55.
- dt clamp 0.0001..0.05.
- phase += dt * speed / 16, wrap [0,1).
- Cursor mapping to [-1,1] and smoothing 1-exp(-dt*5).
- Camera azimuth/elevation smoothing.
- Click pulse duration 1.6 seconds with quadratic decay.
- Preserve raymarch/post shader mathematics during API port.
- uRes in original script is output size × 0.55 and is used by both shaders for aspect/screen-space detail. Do not silently change per-pass uRes; verify with screenshots.
- Post shader gamma-encodes output using exponent 1/2.2; avoid accidental double gamma from an sRGB attachment.
- Current raymarch shader has no dFdx/dFdy/fwidth/gl_FragCoord, so don't assume it is pixel-exact due to derivatives.
- render-source.png is a possible placeholder, but keep until its role is proven unnecessary.
- project.json contains a schemecolor property; verify whether it is used before deciding to retain/remove it.

## Current work status (2026-11-29)

- Stage 0 baseline procedure is documented in [BASELINE_CAPTURE.md](BASELINE_CAPTURE.md).
- Upstream CLI source at commit `dbc43d6447609a8845817fe0d5fb5bc473bee625` confirms `--resolution` / `--effect-resolution` changes the effect-resolution setting, not the physical desktop mode. Do not set it to 1920x1080 to select monitor resolution; preserve the last known working value during baseline capture.
- A 1920×1080 RGBA screenshot of the actual `lwe-desktop HDMI-A-0 6557` X11 window was captured using `import -window 0x4a0002e`; `xwininfo` confirmed the window geometry. The ID is session-specific.
- The image is attached to the 2026-11-29 conversation but is not yet committed to Git.
- Stage 0 is partially complete: exact launch command, old engine commit, stable-run duration, FPS evidence and matching log remain outstanding. Do not invent these values.
- Removed obsolete `scene/README-original-linux-wallpaperengine.md`, including stale install/runtime instructions. Removed unused `supportsaudioprocessing` and unused `schemecolor` from `scene/project.json`.
- Audio is absent from runtime assets and metadata; do not add it again.

## Recommended next work

Read in order:
1. AGENTS.md
2. docs/CHAT_HANDOFF.md
3. docs/DEVELOPMENT_PLAN.md
4. docs/KNOWLEDGE_BASE.md (for source hierarchy and technology references)
5. .agents/skills/vulkan-x11-renderer/SKILL.md
6. .agents/skills/x11-desktop-wallpaper/SKILL.md
7. .agents/skills/shader-porting/SKILL.md

Complete **Stage 0 — visual baseline** using [BASELINE_CAPTURE.md](BASELINE_CAPTURE.md) before renderer implementation. Audio is permanently out of scope and must not appear in future architecture, dependency or roadmap proposals:
- [x] obtain a native 1920×1080 screenshot of the old renderer window;
- [ ] record exact command/configuration, old engine commit, FPS and render-scale, plus matching runtime log;
- confirm visual result at scale 0.55;
- store the baseline and compare later renderer captures.

After baseline, the next task is to inspect the full upstream tree at the pinned commit, establish the fork's remotes/base history and reproduce a clean xmake build. Then map dependencies before removing or replacing any subsystem. Do not start a standalone X11/Vulkan skeleton.

## Repository workflow rules

- Inspect the current branch head and relevant source files before modifying.
- Make focused commits; never claim an edit or test succeeded without tool/build confirmation.
- Do not copy upstream linux-wallpaperengine source without GPL-3.0 review and attribution.
- Keep scene assets and renderer code conceptually separate.
- Avoid implementing future abstractions for unsupported scene types.
- If context is lost, use this handoff plus DEVELOPMENT_PLAN and re-check repository state.

### Legacy scene source of truth

- Prior working scene: [Gargantua-Delta9 PR #1](https://github.com/Modiknemalama/Gargantua-Delta9/pull/1), branch `fix/vulkan-hdr-camera-x11`, commit `34bac7b1662ef22ba31f9f7e76cb706983fb34d7`.
- Engine patch base: `AzPepoze/linux-wallpaperengine` commit `dbc43d6447609a8845817fe0d5fb5bc473bee625`.
- The PR's launcher describes X11 + primary output + 55% even-sized effect target + 60 FPS + X11 pointer + fill scaling + bottom layer + no transition + local assets. Do not treat this as the exact command used for the current captured screenshot until confirmed.
- PR #1 still includes audio material/dependencies; audio is explicitly excluded from the new renderer and must not be restored.
