# Ryazhenka Updater

[![Build](https://github.com/Dimasick-git/AIO-Switch-Updater/actions/workflows/build.yml/badge.svg)](https://github.com/Dimasick-git/AIO-Switch-Updater/actions/workflows/build.yml)
[![Sync upstream](https://github.com/Dimasick-git/AIO-Switch-Updater/actions/workflows/sync-upstream.yml/badge.svg)](https://github.com/Dimasick-git/AIO-Switch-Updater/actions/workflows/sync-upstream.yml)
[![Release](https://img.shields.io/github/v/release/Dimasick-git/AIO-Switch-Updater)](https://github.com/Dimasick-git/AIO-Switch-Updater/releases)
[![License](https://img.shields.io/github/license/Dimasick-git/AIO-Switch-Updater)](LICENSE)

> Homebrew updater for the **Ryazhenka** custom-firmware pack for Nintendo Switch.

## Ryazhenka Updater 1.25.2

[Скачать Ryazhenka_AIO.zip](https://github.com/Dimasick-git/AIO-Switch-Updater/releases/download/v1.25.2/Ryazhenka_AIO.zip) · [История выпусков](https://github.com/Dimasick-git/AIO-Switch-Updater/releases)

Распакуйте ZIP в корень microSD с заменой файлов. Приложение остаётся по пути `switch/aio-switch-updater/aio-switch-updater.nro`. Если обновляете только приложение, устанавливать всю Ряженку не нужно.

- Обновление Ряженки вынесено в начало меню.
- Интерфейс переведён на deko3d. Обновлены фон, скругление выделения, звук и вибрация. Оформление берётся из RyazhaHand.
- После успешного обновления сборки старые компоненты NXThemes переносятся в резервную папку.
- При повторной установке той же сборки AIO сохраняет загрузчик и настройки, если совпадают код и обе таблицы Ryazha-clk. При первом запуске после смены загрузчика Ryazha-clk может перезагрузить консоль для применения перенесённых настроек. При повторяющихся перезапусках сохраните файлы `config/ryazha-clk/watchdog.log` и `config/ryazha-clk/log.txt`, если они есть.

## English (short)

Ryazhenka Updater is a Russian-localized fork of
[HamletDuFromage/aio-switch-updater](https://github.com/HamletDuFromage/aio-switch-updater),
adapted for the Ryazhenka CFW ecosystem. It downloads and updates custom
firmware components, bootloaders and payloads, firmware archives, cheats, and
custom downloads on the console. Ryazhenka-specific tools include an installer
for the full pack, which can back up `/atmosphere/` before installing when the
automatic backup option is enabled.

The interface defaults to Russian, and other available translations can be
selected in the app. Catalog and pack URLs are configured for the Dimasick-git
ecosystem. A daily GitHub Actions workflow checks for upstream changes and
reapplies the fork's patches; see [the sync policy](docs/sync-policy.md).

To install, download `Ryazhenka_AIO.zip` from the
[latest releases](https://github.com/Dimasick-git/AIO-Switch-Updater/releases),
extract it to the root of the Switch SD card, and launch the app from hbmenu.

Licensed under GPL-3.0. See [LICENSE](LICENSE) and the acknowledgements below.

## Русский

**Ряженка Updater** — форк
[AIO-Switch-Updater](https://github.com/HamletDuFromage/aio-switch-updater),
адаптированный для кастомной прошивки **Ряженка** и русскоязычного сообщества
Nintendo Switch. Приложение позволяет скачивать и обновлять компоненты CFW,
загрузчики и payload'ы, архивы прошивок, читы и пользовательские загрузки.

### Установка

1. Скачайте `Ryazhenka_AIO.zip` со страницы
   [релизов](https://github.com/Dimasick-git/AIO-Switch-Updater/releases).
2. Распакуйте архив в корень SD-карты. Файл приложения должен находиться по
   пути `switch/aio-switch-updater/aio-switch-updater.nro`.
3. Запустите приложение через hbmenu. Перед установкой или обновлением CFW
   рекомендуется сохранить резервную копию SD-карты.

### Возможности

- По умолчанию интерфейс русский; язык можно изменить в приложении.
- Обновление Atmosphère и загрузчиков; загрузка RCM payload'ов.
- Загрузка архивов прошивок в `/firmware/` для установки через Daybreak.
- Управление читами из доступных источников, включая GBAtemp и Cheat Slips.
- Пользовательские загрузки, настраиваемые в
  `/config/aio-switch-updater/custom_packs.json` на SD-карте.
- Установка пака Ряженки из раздела Tools. Перед установкой можно создать
  резервную копию `/atmosphere/`, если включено автоматическое резервирование.
- Дополнительные инструменты: самообновление приложения, управление
  sysmodule'ами, просмотр журнала, диагностика сети и создание отчёта,
  очистка старых резервных копий, сетевые настройки, скрытие вкладок,
  смена цвета Joy-Con и Pro Controller, браузер и перезагрузка в payload.
- Вкладка настроек Ряженки позволяет менять оформление и параметры интерфейса.

Частые вопросы и рекомендации по устранению неполадок: [FAQ](docs/FAQ.md) и
[решение проблем](docs/TROUBLESHOOTING.md).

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

Нужны devkitPro, devkitARM, libnx, C++23-совместимый компилятор, `zip`,
`python3` и GNU `make`. Полная инструкция доступна в
[docs/build.md](docs/build.md).

```bash
git clone --recursive https://github.com/Dimasick-git/AIO-Switch-Updater
cd AIO-Switch-Updater
bash scripts/ryazhenka/apply-patches.sh --check
make -C aiosu-forwarder
make -j"$(nproc)"
bash scripts/ryazhenka/pack-release.sh
```

Скрипт упаковки создаёт `Ryazhenka_AIO.zip` со структурой, готовой для
распаковки на SD-карту. CI собирает проект в контейнере
`devkitpro/devkita64:latest`; подробности — в
[workflow сборки](.github/workflows/build.yml).

### Синхронизация с апстримом

Workflow [`sync-upstream.yml`](.github/workflows/sync-upstream.yml) ежедневно
проверяет изменения в `HamletDuFromage/aio-switch-updater` и повторно применяет
патчи Ряженки. Автоматическое обновление проходит проверку сборкой; конфликты
или ошибки патчей требуют ручного разрешения. Подробности — в
[политике синхронизации](docs/sync-policy.md).

### Контрибьютинг

Предложения и pull request приветствуются. Перед изменениями прочитайте
[CONTRIBUTING.md](CONTRIBUTING.md) и [политику синхронизации](docs/sync-policy.md).
Для проверки патчей и переводов используйте:

```bash
bash scripts/ryazhenka/apply-patches.sh --check
python3 scripts/ryazhenka/check_i18n.py
```

Проект распространяется по лицензии GPL-3.0, как и апстрим; полный текст —
[LICENSE](LICENSE).

### Благодарности

Этот форк основан на работе команды апстрима и участников сообщества:

- [HamletDuFromage](https://github.com/HamletDuFromage) — оригинальный
  AIO-Switch-Updater.
- [natinusala](https://github.com/natinusala) — UI-фреймворк borealis.
- [tiansongyu](https://github.com/tiansongyu) — мультиязычность и китайский
  перевод.
- [yyoossk](https://github.com/yyoossk), [sergiou87](https://github.com/sergiou87),
  [pedruhb](https://github.com/pedruhb), [AD2076](https://github.com/AD2076),
  [qazrfv1234](https://github.com/qazrfv1234),
  [Nota Inutilis](https://github.com/NotaInutilis/) — локализации.
- [Team Neptune](https://github.com/Team-Neptune) — код RCM.
- [fennectech](https://github.com/fennectech) — тестирование и отзывы.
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
