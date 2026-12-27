<p align="center">
  <img src="data/exclient/gui_logo.png" width="480" alt="EXclient" />
</p>

<p align="center">
  Русский · <a href="README_en.md">English</a> · <a href="https://github.com/XJle6uIIIeK/EX-client-DDNET/releases">Скачать</a> · <a href="https://github.com/XJle6uIIIeK/EX-client-DDNET/issues">Сообщить об ошибке</a>
</p>

# EXclient

EXclient — клиент для DDNet и Gores на базе QmClient. Сравнивай время с прошлым забегом, настраивай HUD и создавай карты вместе с друзьями через Steam.

## Быстрый старт на Windows

1. Открой [релизы](https://github.com/XJle6uIIIeK/EX-client-DDNET/releases) и выбери архив для Windows x64. Если готовой сборки нет, [собери клиент из исходников](#build).
2. Распакуй архив целиком. Оставь папку `data` и файлы DLL рядом с `DDNet.exe`.
3. Запусти `exclient/DDNet.exe`. В настройках открой **EXclient** или найди нужную опцию через **Поиск**.

Настройки хранятся в `exclient/settings.cfg` внутри папки сохранений. Её задаёт первая активная строка `add_path` в `storage.cfg`. Перед переносом профиля закрой клиент и сохрани копию конфига.

## Возможности

| Задача | Что есть в клиенте |
| --- | --- |
| Следить за забегом | Dynamic Island показывает прогресс карты, разницу по времени с призраком, голосования и результат на финише. |
| Настроить экран | В редакторе HUD можно двигать элементы. Для статус-бара и табличек над игроками есть отдельные настройки. |
| Играть с высоким пингом | Fast Input Extended позволяет менять интерполяцию, экстраполяцию и число тиков предсказания. |
| Выбрать карту | В браузере серверов видны отметки о прохождении и сложность, если для карты есть данные. |
| Собрать свой пак | В редакторе ассетов можно переносить детали между паками, менять цвет и прозрачность, сохранять результат в PNG. |
| Показать маршрут | В радиальном меню рисования есть карандаш, линии, стрелки, фигуры и ластик. В общем лобби право рисовать выдаёт создатель. |

## Как редактировать карту вместе

Оба игрока запускают Steam и EXclient. Один создаёт комнату в редакторе карт и передаёт код другу. Второй вводит код в разделе совместного редактирования и ждёт загрузки карты. Курсоры с никами показывают, где работает каждый участник.

Код комнаты действует только в редакторе карт. Подключение к игровому серверу по коду пока не реализовано.

<a id="build"></a>

## Сборка для Windows x64

Установи Git, CMake, Ninja, Rust с Cargo, Python 3 и Visual Studio с компонентами «Разработка классических приложений на C++». Выполни команды в **x64 Native Tools Command Prompt**.

```cmd
git clone --recurse-submodules https://github.com/XJle6uIIIeK/EX-client-DDNET.git
cd EX-client-DDNET
python -m pip install fonttools Pillow
cmake -S . -B build-ex -G Ninja -DCMAKE_BUILD_TYPE=Release -DIPO=OFF -DDOWNLOAD_GTEST=OFF
cmake --build build-ex --target game-client --parallel
```

Запусти `build-ex/DDNet.exe`. Чтобы собрать ZIP, выполни команду из корня репозитория. Выбери свободное имя файла, скрипт не перезаписывает архивы.

```cmd
python scripts/pack_exclient.py build-ex/EXclient-win64.zip
```

Инструкции для [Linux, macOS и тестов](README_en.md#other-builds) доступны на английском.

## Обратная связь

В [сообщении об ошибке](https://github.com/XJle6uIIIeK/EX-client-DDNET/issues) укажи версию клиента, ОС и шаги для повторения. Для проблем с предсказанием добавь пинг, название карты и настройки Fast Input.

## Авторы и лицензии

EXclient основан на [QmClient](https://github.com/wxj881027/QmClient), DDNet и TaterClient. Спасибо авторам этих проектов и участникам сообщества.

[Лицензии](license.txt) · [Авторы и сторонние проекты](README_en.md#credits) · [Условия QmClient для кода и графики](README_en.md#upstream)
