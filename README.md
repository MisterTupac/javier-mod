# Javier Main Level — Geode-мод (GD 2.2091)

Добавляет официальный-style 2.2 Extreme Demon уровень **Javier** сразу после Dash (слот 23).

- ~82 452 объекта, многослойный декор, шейдеры, триггеры камеры
- Режимы: Cube / Ship / UFO / Wave / Swing, 4x-дроп
- Звук: официальный трек Dash (`m_audioTrack = 21`)
- Сложность: Extreme Demon, 10★, 3 монеты

## Структура проекта

```
mod.json
CMakeLists.txt
src/main.cpp
resources/javier.txt   # только base64-строка levelString, без пробелов и переносов
```

## Сборка (.geode)

Нужен ПК с установленным Geode SDK + Geode CLI (v4.x), GD 2.2074+.

```bash
# 1. Положи файлы как выше в папку проекта, например javier-mod/
cd javier-mod

# 2. Собери
geode build

# 3. Готовый файл custom.javier_level.geode лежит в build/
# Скопируй его в:
#   Windows: %LOCALAPPDATA%/GeometryDash/geode/mods/
#   Android: /storage/emulated/0/.../geode/mods/ (через файловый менеджер)
#   Mac: ~/Library/Application Support/GeometryDash/geode/mods/
```

Перезапусти игру — Javier появится в выборе главных уровней после Dash.

## Проверка levelString

`resources/javier.txt` — это валидный gzip+base64 GD levelString:
- начинается с `H4sIA...` (gzip-магия)
- декодируется заменой `-`→`+`, `_`→`/`, затем base64-decode + gunzip
- внутри: `kS38,...;...` цвета, затем объекты `1,ID,2,X,3,Y,...;`

## Файлы для скачивания на странице генератора

- `mod.json`, `CMakeLists.txt`, `src/main.cpp`, `resources/javier.txt`
- либо весь проект одним ZIP: `javier-mod-project.zip`
