# Spectators: данные игры и полоска с glow

## Подключение данных

В `GameContextSource` добавлен отдельный Spectators sample. Поля контроллера,
observer pawn/services, режима наблюдения, цели, имени и SteamID определяются
через schema при привязке модулей. Жёстких актуальных смещений этих полей нет.
Недоступность Spectators schema не отключает scoreboard / camera / hit sounds.
`m_hPawn` используется прежде `m_hObserverPawn`; последний — запасной путь.
Если legacy-поле отсутствует, достаточно валидного `m_hPawn`.

`application.cpp` запрашивает sample каждые 50 мс и передаёт его в окно,
даже при закрытом главном меню и выключенном scoreboard/ESP. Настройки читаются
в области временных keybind overrides. После выхода из игры, отключения
функции и потери контекста список очищается. Краткие transient-чтения получают
существующий 0,5-секундный grace period, теперь по реальному времени между
sample, а не по числу кадров с новыми данными.

Учитываются наблюдатели локального игрока и игрока, за которым наблюдает локальный
игрок после смерти. Режимы — in-eye / chase; свободная камера, неигровые цели
и локальный контроллер не добавляются. Смена identity entity-list/local-controller
во время чтения отбрасывает sample.

Аватары необязательны: flat Steam API из уже загруженного `steam_api64.dll`;
при отсутствии экспортов/картинки имена продолжают работать. Картинки кэшируются,
асинхронно недоступные аватары запрашиваются повторно без HTTP/загрузки файлов.
Смена SteamID в том же controller slot очищает старый аватар.

## Сверка с дампом

Файл: `cs2_212C3300000.bin`, база `0x212C3300000`; ниже RVA.

- Spectators row: `0x6223AC–0x6223C4`: толщина 3 * scale.
- `0x62243C`: максимальная alpha полоски 0,862745 (220/255).
- `0x622490–0x622498`: запрашиваемый radius 8 * scale (затем ограничивается
  половиной минимальной стороны, как у исходного primitive builder).
- `0x622540` вызывает общий helper `0x968F00`.
- `0x969037–0x96908D`: шесть цветов с прозрачными первым/вторым/пятым/шестым
  stop и непрозрачными центральными stop при одинаковом командном RGB.
- `0x969090–0x9690A7`: позиции stop — 0 / 0,1 / 0,5 / 0,5 / 0,9 / 1.
- `0x969194`: размер glow 10 * scale; `0x96919C`: alpha glow * 0,75.

В проекте уже существовали `MakeOriginalIndicatorLine` и
`RendererDX11::DrawOriginalIndicatorLine` под этот формат, но Spectators
использовал обычный `Rect`. Теперь строка помечается как gradient/glow primitive,
а GPU-отрисовка вызывает существующий original-compatible renderer с type=3,
shadow_type=1 и оригинальным `shaders/original/ui_F3D2C0.dxbc`.
Совпадение всех 17 224 байт UI DXBC с дампом по RVA `0xF3D2C0` проверено.
Сами байткод и общий шейдер не менялись. Свечение не имитируется набором
полупрозрачных прямоугольников. CPU counterpart нужен только для проверки
внешнего вида и приближает derivative AA; это не доказательство GPU-паритета.

## Проверки

- `spectators_test.cpp`: чтение synthetic entity-list, живой/мёртвый local,
  watcher/bot/free-camera/non-player targets, fallback, legacy field absent,
  гонка identity, очистка списка, stale grace, slot/avatar reuse, drag.
- Проверены bytes type=3, shadow=1, alpha stop, glow и stop positions в primitive.
- На предоставленном client.dll проверены `LiveESPResolve` (включая entity-list),
  а также прежние HUD/inventory/Frost сигнатуры.
- CPU-рендеры проверены для тёмной/светлой темы и закрытого меню. Проверена
  optional Steam avatar обёртка с mock API; настоящий Steam session не запускался.
- Прошлые локальные тесты биндов, поиска/тем, сдвига HUD, Frost и colors пройдены.

Windows DLL здесь не собиралась, работа schema/Steam API и реальная DX11
отрисовка в CS2 не проверялись. После сборки проверить зрителя in-eye/chase,
переход local в spectator, выход в главное меню, выключение Spectators,
появление аватаров и полоску на разных Windows Scale.
