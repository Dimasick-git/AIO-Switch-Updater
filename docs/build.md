# Сборка из исходников

## Что нужно

- [devkitPro](https://devkitpro.org/wiki/Getting_Started): devkitA64, libnx,
  deko3d, uam и библиотеки `switch-curl`, `switch-mbedtls`, `switch-zlib`,
  `switch-minizip`;
- devkitARM — для помощника перезагрузки (подмодуль `TegraExplorer`);
- GNU `make`, `zip`.

## Быстрый старт

```bash
git clone --recursive https://github.com/Dimasick-git/AIO-Switch-Updater
cd AIO-Switch-Updater
make
bash scripts/ryazhenka/pack-release.sh
```

`make` сначала собирает помощника перезагрузки (`resources/aio_rcm.bin`), затем
шейдеры и саму программу. Результат — `ryazhenka-updater.nro` в корне.
`pack-release.sh` кладёт его в `Ryazhenka_AIO.zip` по пути
`switch/aio-switch-updater/aio-switch-updater.nro`: под этим именем программа
обновляет сама себя, поэтому менять его нельзя.

Число потоков (`make -j4`) подбирайте по памяти: некоторым файлам при сборке
нужно больше гигабайта.

## В контейнере

CI собирает в образе `devkitpro/devkita64:latest`. То же самое у себя:

```bash
docker run --rm -it -v "$PWD:/work" -w /work devkitpro/devkita64:latest bash -c '
    git config --global --add safe.directory /work
    git config --global --add safe.directory /work/TegraExplorer
    make -j2
    bash scripts/ryazhenka/pack-release.sh
'
```

## Где что лежит

| Папка | Что в ней |
|---|---|
| `source/ryz/` | интерфейс: рисование на deko3d, текст, звук, страницы |
| `source/`, `include/` | загрузка, распаковка, копии, модули, перезагрузка |
| `resources/` | попадает в romfs: картинки, шейдер, списки прошлых выпусков |
| `resources/avatars/` | картинки плиток, у каждой три размера: 62, 168 и 236 точек |
| `nx-links/` | каталог загрузок, который программа берёт с GitHub |
| `tests/` | проверки логики установки, собираются обычным `g++` |

## Проверки

```bash
g++ -std=c++17 -Iinclude tests/kip_update.cpp -o /tmp/t && /tmp/t
g++ -std=c++20 -Iinclude tests/leftovers.cpp  -o /tmp/t && /tmp/t
g++ -std=c++20 -Iinclude tests/settings.cpp   -o /tmp/t && /tmp/t
g++ -std=c++20 -Iinclude tests/staged.cpp     -o /tmp/t && /tmp/t
g++ -std=c++20 -Itests/shim -Isource/ryz tests/load.cpp -o /tmp/t && /tmp/t
g++ -std=c++20 -Itests/shim -Isource/ryz tests/pads.cpp -o /tmp/t && /tmp/t
g++ -std=c++20 -Isource/ryz tests/rails.cpp   -o /tmp/t && /tmp/t
g++ -std=c++20 -Isource/ryz tests/unpacked.cpp -o /tmp/t && /tmp/t
g++ -std=c++20 -Iinclude tests/version.cpp    -o /tmp/t && /tmp/t
g++ -std=c++20 -pthread -Iinclude tests/later.cpp -o /tmp/t && /tmp/t
```

Первая следит, что настроенный загрузчик не теряет настройки, вторая — какие
старые файлы убираются, третья — какие настройки остаются, четвёртая — что
перезагрузка доделывает только последнюю установку, пятая — что программа
слушается любого сочетания контроллеров, шестая — что Joy-Con на рельсах не
пропадают с картинки после сна, седьмая — что версия Ряженки читается из
`atmosphere/package3`, восьмая — что долгая работа в отдельном потоке никого не
задерживает. Седьмой можно дать и свой файл: `/tmp/t package3 v8.1.5`.
Запускайте из корня репозитория: проверки читают файлы из `resources/`.

## Версия и выпуск

Версия записана в `APP_VERSION` в `Makefile`. Выпуск `v<версия>` создаётся сам,
когда в `main` приходит версия, которой ещё нет среди тегов. Пуш без новой
версии только собирает программу: результат лежит в Actions → нужный запуск →
Artifacts.
