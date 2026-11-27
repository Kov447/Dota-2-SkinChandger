# Формат мода

Мод импортируется либо как **папка с `mod.json`**, либо как **один файл `.vpk`**. При импорте `.vpk` без описания программа предложит заполнить название, категорию и версию.

Программа копирует мод в свою библиотеку (`<папка данных>/library/<id>/<версия>/`) и запоминает SHA-256 каждого файла. Исходная папка и папка игры не изменяются.

## Структура папки

```
my-rain-mod/
├── mod.json
├── content/                    файлы мода с путями как в игре
│   └── particles/rain_fx/econ_weather_rain.vpcf_c
└── preview/
    ├── before.png
    └── after.png
```

Вместо папки `content` можно положить готовый архив и указать его в поле `vpk`.

## mod.json

```json
{
  "id": "author.heavy-rain",
  "name": "Heavy Rain",
  "version": "1.2.0",
  "category": "weather",
  "hero": "",
  "description": "Плотный дождь с туманом.",
  "author": "author",
  "gameVersion": "6620",
  "content": "content",
  "vpk": "",
  "updateUrl": "https://example.org/mods/heavy-rain.json",
  "changelog": "Исправлены частицы у реки.",
  "tags": ["rain", "weather"],
  "conflicts": ["other.light-rain"],
  "dependencies": [
    "author.shared-materials",
    { "id": "author.base-pack", "minVersion": "1.0.0" }
  ],
  "previews": {
    "images": ["preview/after.png"],
    "before": "preview/before.png",
    "after": "preview/after.png"
  }
}
```

| Поле | Обязательно | Описание |
|---|---|---|
| `id` | да | 2–64 символа: строчные латинские буквы, цифры, `.`, `_`, `-`. Уникален в библиотеке. |
| `name` | да | Отображаемое название. |
| `version` | да | Семантическая версия `1.2.3`. Новая версия импортируется рядом со старой. |
| `category` | да | Одна из категорий ниже. |
| `hero` | нет | Короткое имя героя (`juggernaut`, `crystal_maiden`) для категорий героев. |
| `description`, `author`, `changelog`, `tags` | нет | Описательные поля. |
| `gameVersion` | нет | `ClientVersion` из `game/dota/steam.inf`, для которой сделан мод. Без него статус «Совместимость неизвестна». |
| `content` | нет | Папка с файлами, по умолчанию `content`. |
| `vpk` | нет | Путь к архиву внутри папки мода, если используется он, а не `content`. |
| `updateUrl` | нет | HTTPS-адрес описания обновления (см. [UPDATES.md](UPDATES.md)). |
| `conflicts` | нет | id модов, с которыми этот мод нельзя включать вместе. |
| `dependencies` | нет | id или объекты `{id, minVersion}`. |
| `previews` | нет | Картинки для каталога и предпросмотра. `before` и `after` включают слайдер сравнения. |

Все пути должны быть относительными и не выходить за пределы папки мода.

## Категории

| Группа | Значения `category` |
|---|---|
| Герои | `hero_skin`, `arcana`, `immortal`, `persona`, `weapon`, `custom_appearance`, `hero_effect`, `ability_effect`, `combination` |
| Окружение | `weather`, `terrain`, `map`, `lighting`, `ambient`, `daynight` |
| Прочее | `courier`, `ward`, `announcer`, `music`, `creep`, `tower`, `roshan`, `hud`, `other` |

## Как проверяется мод

- **Небезопасные пути** (исполняемые файлы, `gameinfo`, сигнатуры, `scripts/items`, `scripts/npc`, vscripts, `.lua`, `.js`, `cfg/`, `maps/`) дают статус «Небезопасен или не поддерживается». Подробнее в [SAFETY.md](SAFETY.md).
- **Конфликты.** Если два включённых мода заменяют один файл разным содержимым, используется мод, который выше в списке профиля. Одинаковые копии файлов считаются безвредными и показываются как примечание.
- **Зависимости.** Отсутствующий, выключенный или слишком старый мод из `dependencies`.
- **Версия игры.** `gameVersion` меньше текущей даёт «Устарел».
- **Ничего не заменяет.** Если загружен индекс файлов игры и ни один файл мода в нём не найден.
- **Целостность.** Файлы на диске сверяются с SHA-256, сохранёнными при импорте.

## Демо-моды

`tools/make_demo_fixture.py <папка>` создаёт поддельную установку игры и 8 демо-модов, на которых видны все статусы. Это не настоящие ресурсы игры.
