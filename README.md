# Ryazhenka Updater

[![Build](https://github.com/Dimasick-git/AIO-Switch-Updater/actions/workflows/build.yml/badge.svg)](https://github.com/Dimasick-git/AIO-Switch-Updater/actions/workflows/build.yml)
[![Release](https://img.shields.io/github/v/release/Dimasick-git/AIO-Switch-Updater)](https://github.com/Dimasick-git/AIO-Switch-Updater/releases)
[![License](https://img.shields.io/github/license/Dimasick-git/AIO-Switch-Updater)](LICENSE)

> Homebrew updater for the **Ryazhenka** custom-firmware pack for Nintendo Switch.

## Ryazhenka Updater 1.27.0

[Скачать Ryazhenka_AIO.zip](https://github.com/Dimasick-git/AIO-Switch-Updater/releases/latest/download/Ryazhenka_AIO.zip) · [История выпусков](https://github.com/Dimasick-git/AIO-Switch-Updater/releases)

Распакуйте ZIP в корень microSD с заменой файлов. Программа остаётся по пути `switch/aio-switch-updater/aio-switch-updater.nro`. Если обновляете только программу, ставить всю Ряженку не нужно.

- Очередь: нажмите «Установить» или «Обновить» на любом числе компонентов — они поставятся по одному. С главным экраном из сборки v8.1.6 и новее всё идёт само, программу можно закрыть и играть.
- Интерфейс с тремя вкладками на своём рисующем слое (deko3d): тёмная и светлая тема вслед за консолью, касание, вибрация и звуки главного меню самой консоли.
- Обновление Ряженки сравнивает версию, на которой работает консоль, с последним выпуском на GitHub, показывает описание выпуска, докачивает прерванную загрузку и проверяет архив перед установкой.
- Обновление не трогает ваши настройки и выключенные модули, а файлы, которых в новой сборке больше нет, убирает в папку `Ryazhenka-backups`.
- «Компоненты» показывают, что стоит на карте и для чего вышла новая версия. Обновить можно по одному или всё сразу.
- Если установка оборвалась, программа об этом помнит и продолжает с теми же решениями.

Полный список изменений — в [CHANGELOG.md](CHANGELOG.md).

## English (short)

Ryazhenka Updater installs and updates the Ryazhenka custom-firmware pack and
its components on the console: Atmosphère and Hekate, payloads, overlays,
system modules and applications, archives of the system firmware for Daybreak,
cheats, and downloads by your own links. An update keeps the settings you
changed, removes what the new pack no longer ships, and survives a break in the
middle. The interface follows the theme and the language of the console and
speaks Russian, English, German, French, Spanish and Italian.

It grew out of
[HamletDuFromage/aio-switch-updater](https://github.com/HamletDuFromage/aio-switch-updater).
Since 1.26 the interface and the drawing layer are our own.

To install, download `Ryazhenka_AIO.zip` from the
[latest release](https://github.com/Dimasick-git/AIO-Switch-Updater/releases/latest),
extract it to the root of the SD card, and start the program from the HOME menu of
the Ryazhenka pack or from any homebrew menu.

Licensed under GPL-3.0. See [LICENSE](LICENSE) and the acknowledgements below.

## Русский

**Ryazhenka Updater** ставит и обновляет на самой консоли сборку **Ряженка** и
её части. Начинался как форк
[AIO-Switch-Updater](https://github.com/HamletDuFromage/aio-switch-updater);
с версии 1.26 интерфейс и рисующий слой свои.

### Установка

1. Скачайте `Ryazhenka_AIO.zip` со страницы
   [выпусков](https://github.com/Dimasick-git/AIO-Switch-Updater/releases/latest).
2. Распакуйте архив в корень карты. Файл программы должен лежать по пути
   `switch/aio-switch-updater/aio-switch-updater.nro`.
3. Запустите программу: в сборке Ряженка — из «Обновления системы» на главном
   экране, в другой — из меню homebrew.

### Что умеет

**Обновление** — вся Ряженка целиком: проверка новой версии, описание выпуска,
загрузка с докачкой, проверка архива, установка и перезагрузка. Перед установкой
можно сохранить копию папки `atmosphere`: пункт «Копия перед установкой» в меню «+».

**Компоненты** — то же по отдельности: Atmosphère, Hekate, payload'ы, оверлеи,
модули, приложения, архивы системной прошивки для Daybreak, читы для игр
и собственные ссылки. На карточке видно, стоит ли компонент на карте и вышла ли
новая версия; внутри — что в ней изменилось. «Обновить всё» ставит вышедшие
версии по очереди, а нажимать «Установить» можно на сколько угодно карточек подряд:
они встанут в ту же очередь. С главным экраном из сборки v8.1.6 и новее очередь
продолжается и после выхода из программы.

**Инструменты**

| Раздел | Что внутри |
|---|---|
| Обслуживание | модули (включить и выключить), копии прошивки и возврат к ним, диагностика и отчёт, очистка загрузок, игры с устаревшей версией |
| Консоль | цвета Joy-Con и Pro-контроллера, запуск payload (Erista), настройки интернета, браузер, копирование по списку |
| Программа | обновление самой программы, язык, какие карточки показывать, список изменений, сведения |

Что именно остаётся на карте при обновлении и что убирается, описано в
[docs/update.md](docs/update.md). Частые вопросы — в [FAQ](docs/FAQ.md),
если что-то не работает — в [решении проблем](docs/TROUBLESHOOTING.md). Свои
наборы сети и цветов, список копирования — в [своих файлах](docs/own-files.md).

### Экосистема Ряженки

| Компонент | Репозиторий |
|---|---|
| Пак Ряженки | <https://github.com/Dimasick-git/Ryzhenka> |
| Atmosphere (форк) | <https://github.com/Dimasick-git/Atmosphere> |
| Sys-clk с русским переводом | <https://github.com/Dimasick-git/Sys-clk> |
| Ryazhahand-Overlay | <https://github.com/Dimasick-git/Ryazhahand-Overlay> |
| FPSLocker | <https://github.com/Dimasick-git/FPSLocker> |
| EdiZon | <https://github.com/Dimasick-git/EdiZon> |
| Fizeau | <https://github.com/Dimasick-git/Fizeau> |
| ovlSysmodules | <https://github.com/Dimasick-git/ovlSysmodules> |
| Mission-Control | <https://github.com/Dimasick-git/Mission-Control> |
| Ryazha-Status-Monitor | <https://github.com/Dimasick-git/Ryazha-Status-Monitor> |
| Ryazhenkabestcfw-Tuner | <https://github.com/Dimasick-git/Ryazhenkabestcfw-Tuner> |
| Telegram-канал | <https://t.me/Ryazhenkacfw> |

Updater входит в экосистему [Ryazhenka CFW](https://github.com/Dimasick-git/Ryzhenka).
Карта связей и список проектов опубликованы в
[хабе Ряженки](https://github.com/Dimasick-git/Ryzhenka#-экосистема).

### Сборка из исходников

Нужны devkitPro (devkitA64, libnx, deko3d и библиотеки из portlibs), devkitARM
для маленького помощника перезагрузки, `zip` и GNU `make`. Подробности — в
[docs/build.md](docs/build.md).

```bash
git clone --recursive https://github.com/Dimasick-git/AIO-Switch-Updater
cd AIO-Switch-Updater
make
bash scripts/ryazhenka/pack-release.sh
```

Скрипт упаковки создаёт `Ryazhenka_AIO.zip`, готовый для распаковки на карту.
CI собирает проект в контейнере `devkitpro/devkita64`; подробности — в
[workflow сборки](.github/workflows/build.yml).

### Как помочь проекту

Предложения и pull request приветствуются: порядок работы описан в
[CONTRIBUTING.md](CONTRIBUTING.md). О сбоях пишите в
[issues](https://github.com/Dimasick-git/AIO-Switch-Updater/issues) и
прикладывайте отчёт из «Инструменты → Диагностика → Сохранить отчёт».

Проект распространяется по лицензии GPL-3.0; полный текст — [LICENSE](LICENSE).

### Благодарности

- [HamletDuFromage](https://github.com/HamletDuFromage) — AIO-Switch-Updater,
  с которого всё началось, и база читов
  [switch-cheats-db](https://github.com/HamletDuFromage/switch-cheats-db).
- [Team Neptune](https://github.com/Team-Neptune) — код RCM.
- [suchmememanyskill](https://github.com/suchmememanyskill/TegraExplorer) —
  TegraExplorer, на котором собран помощник перезагрузки.
- [natinusala](https://github.com/natinusala) — borealis, интерфейс версий до 1.26.
- [tiansongyu](https://github.com/tiansongyu),
  [yyoossk](https://github.com/yyoossk), [sergiou87](https://github.com/sergiou87),
  [pedruhb](https://github.com/pedruhb), [AD2076](https://github.com/AD2076),
  [qazrfv1234](https://github.com/qazrfv1234),
  [Nota Inutilis](https://github.com/NotaInutilis/) — переводы версий до 1.26.
- [fennectech](https://github.com/fennectech) — проверка и отзывы.
- Iliak — [Cheat Slips](https://www.cheatslips.com/).

<!--RYAZHENKA-ECOSYSTEM-->

## Экосистема Ryazhenka

[![Ryazhenka CFW](https://img.shields.io/badge/Ryazhenka-CFW-c55a2b?style=for-the-badge&logo=nintendoswitch&logoColor=white)](https://github.com/Dimasick-git/Ryzhenka)
[![Все проекты экосистемы](https://img.shields.io/badge/%D1%8D%D0%BA%D0%BE%D1%81%D0%B8%D1%81%D1%82%D0%B5%D0%BC%D0%B0-%D0%B2%D1%81%D0%B5%20%D0%BF%D1%80%D0%BE%D0%B5%D0%BA%D1%82%D1%8B-3e6b48?style=for-the-badge&logo=github&logoColor=white)](https://github.com/Dimasick-git/Ryzhenka#-экосистема)
[![Telegram-сообщество](https://img.shields.io/badge/Telegram-%D1%81%D0%BE%D0%BE%D0%B1%D1%89%D0%B5%D1%81%D1%82%D0%B2%D0%BE-2CA5E0?style=for-the-badge&logo=telegram&logoColor=white)](https://t.me/Ryazhenkacfw)

**Ryazhenka Updater** — часть **Ryazhenka CFW**, проекта для Nintendo Switch.

- **Пак:** [Ryazhenka](https://github.com/Dimasick-git/Ryzhenka).
- Карта связей и список проектов — в
  [хабе Ryazhenka](https://github.com/Dimasick-git/Ryzhenka#-экосистема).

EN: part of the [Ryazhenka CFW](https://github.com/Dimasick-git/Ryzhenka)
ecosystem for Nintendo Switch.

<!--/RYAZHENKA-ECOSYSTEM-->
