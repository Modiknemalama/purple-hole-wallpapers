# Baseline capture — GARGANTUA-Δ9

Дата протокола: 2026-11-29.

## Назначение

Зафиксировать воспроизводимый визуальный и runtime baseline старого linux-wallpaperengine для сравнения с новой специализированной fork-реализацией. Baseline не разрешает менять математику исходных шейдеров.

## Подтверждённые факты

- Целевая среда: Linux Mint, Cinnamon, X11.
- GPU: AMD Radeon RX 5600 XT (RADV / NAVI10).
- Ранее использованный output: HDMI-A-0, 1920×1080.
- Scene source: Gargantua-Delta9 PR #1, branch fix/vulkan-hdr-camera-x11, commit 34bac7b1662ef22ba31f9f7e76cb706983fb34d7.
- Upstream engine revision, на которой подготовлены изменения PR: dbc43d6447609a8845817fe0d5fb5bc473bee625.
- xwininfo подтвердил отдельное X11-окно linux-wallpaperengine с заголовком "lwe-desktop HDMI-A-0 6557", ID 0x4a0002e на момент проверки и геометрией 1920×1080.
- XID действует только в рамках соответствующей X11-сессии.
- Ранее предоставленное изображение 1919×1041 является визуальным reference, а не подтверждённым native capture 1920×1080.
- Выполнение ImageMagick import -window и получение PNG ещё не подтверждено пользователем. Не считать захват завершённым.

## Захват именно окна renderer

Не использовать import -window root, maim с геометрией монитора или обычный full-screen screenshot: это захватывает desktop composition/монитор, а не только drawable renderer window.

1. Запустить старый renderer с прежней рабочей конфигурацией.
2. Найти актуальный XID командой xwininfo и нажать на область изображения. Проверить, что заголовок начинается с "lwe-desktop" и геометрия соответствует output.
3. Подставить текущий XID (не копировать ID из этого документа):

   mkdir -p "$HOME/GARGANTUA-baseline"
   import -window 0xWINDOW_ID "$HOME/GARGANTUA-baseline/gargantua-baseline.png"
   identify "$HOME/GARGANTUA-baseline/gargantua-baseline.png"

4. Если import завершится ошибкой, сохранить полный текст ошибки. Не переключаться на root-window capture как будто это эквивалентный baseline. Сначала исследовать XGetImage/XComposite, backing store и альтернативный способ получить drawable contents.
5. Открыть PNG и проверить, что в нём сцена без панели Cinnamon и посторонних окон.

Окно может иметь размер всего output (например, 1920×1080), но выбор окна по XID отличается от захвата root window. Не обещать, что перекрытые области будут восстановлены compositor-ом: это нужно проверить по фактическому PNG.

## Команда запуска и runtime metadata

Сохранить в baseline-run.txt:
- точную команду запуска и фактически использованные config/launcher files;
- git -C ~/src/linux-wallpaperengine rev-parse HEAD, если именно этот локальный checkout собрал запущенный бинарник;
- путь/версию бинарника и build type;
- XDG_SESSION_TYPE и вывод xrandr --query;
- output name и physical mode;
- FPS cap и наблюдаемый FPS, если доступен;
- время стабилизации перед захватом;
- размеры PNG из identify;
- фактический raymarch target из runtime log, если доступен.

PR launcher описывает intended configuration: X11, primary connected output (fallback на первый connected), 55% even-sized effect target, 60 FPS, X11 pointer, fill scaling, --screen-root <output>, --layer bottom, --transition none, local assets и --no-web-devtools. Это не доказательство, что именно эта команда создала текущий screenshot.

### Значение --resolution

В upstream CLI на commit dbc43d6447609a8845817fe0d5fb5bc473bee625 флаг --resolution (alias --effect-resolution) управляет resolution эффектов, а не physical monitor/window mode. Не задавать --resolution 1920x1080 ради выбора разрешения экрана. Сохранять прежнее значение или отсутствие флага.

При output 1920×1080 ожидаемый target нового renderer при scale 0.55 — 1056×594. Это целевое значение нового renderer, не доказательство фактического размера target старого движка.

## Deliverables

- gargantua-baseline.png — снимок renderer window без масштабирования;
- baseline-run.txt — точная команда и среда;
- baseline.log — лог того же запуска;
- baseline-target-info.txt — если удалось установить target size и GPU timings.

Не добавлять официальный baseline PNG в Git, пока не проверены размер, содержимое и связь с конкретным запуском.

## Visual acceptance checklist

1. Общая композиция и позиция/размер сингулярности.
2. Силуэт, яркость и violet/cyan balance аккреционного диска.
3. Гравитационное линзирование и кольцевая структура.
4. Распределение звёзд и streaks.
5. Glow, chromatic aberration, grain, vignette и glitch.
6. Cursor parallax.
7. Click pulse и его 1.6-second decay.

Для динамической сцены одного кадра недостаточно для проверки временной эквивалентности. После базового сравнения записать короткую последовательность с известной фазой.

## Current status

- [x] X11 renderer window найден; имя и геометрия 1920×1080 подтверждены.
- [ ] PNG, полученный именно через import -window <renderer-window-id>, подтверждён и проверен.
- [ ] Точная launch command и конфигурация записаны.
- [ ] Фактический commit старого бинарника установлен.
- [ ] Runtime log и FPS записаны.
- [ ] Фактический raymarch target старого renderer установлен либо помечен как недоступный.
- [ ] Baseline artifacts добавлены в репозиторий.

Stage 0 не завершён. Документацию и dependency audit можно готовить параллельно, но нельзя заявлять pixel-comparison baseline готовым до выполнения обязательных пунктов.

## Audio policy

Audio полностью исключён из нового проекта. Исторические PR/engine assets могут содержать audio references; не переносить WAV, miniaudio, audio APIs, settings или audio abstractions.
