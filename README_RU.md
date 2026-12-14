# LumaFir

<img src="assets/branding/LumaFir_logo_black_outline.png" alt="LumaFir" width="144">

**LumaFir — открытый контроллер адресной ёлочной гирлянды с 2D/3D-эффектами**

[English](README.md)

ESP8266 рассчитывает эффекты на самой гирлянде. Управлять можно из приложения для Android и из Home Assistant: эффекты, их параметры, плейлисты и расписание. На демонстрационной ёлке установлены 395 адресных светодиодов.

## Быстрый старт

Подробные инструкции написаны на английском; ниже — короткий путь.

1. **Собрать:** Wemos D1 mini, адресная гирлянда и блок питания. [Инструкция по сборке и пайке со схемами](docs/hardware/README.md).
2. **Прошить** готовую прошивку прямо из браузера, без компиляции: [установка, шаг 2](docs/INSTALL.md#2-flash-the-firmware).
3. **Подключить** к Wi‑Fi через приложение или любой браузер: гирлянда откроет сеть `LumaFir Setup`. Приложение и Home Assistant получают доступ сами, вводить пароли и токены не нужно: [шаг 3](docs/INSTALL.md#3-connect-the-garland-to-wi-fi).
4. **Управлять** из [приложения для Android](docs/INSTALL.md#4-install-the-phone-app) и [Home Assistant](docs/INSTALL.md#5-add-the-garland-to-home-assistant), затем [проверить, что всё работает](docs/INSTALL.md#6-check-that-everything-works).

## Скачать

Последняя версия **v0.7.0-beta.1** ([все выпуски](https://github.com/Egorka555/LumaFir/releases)):

| | Скачать |
| --- | --- |
| Прошивка (D1 mini) | [Страница выпуска](https://github.com/Egorka555/LumaFir/releases/tag/v0.7.0-beta.1): файл `LumaFir-0.7.0-<число LED>-<порядок>.bin` ([какой выбрать](docs/INSTALL.md#which-firmware-file)) |
| Приложение для Android | [LumaFir-0.6.0.apk](https://github.com/Egorka555/LumaFir/releases/download/v0.7.0-beta.1/LumaFir-0.6.0.apk) |
| Home Assistant | [LumaFir-HomeAssistant-0.9.0.zip](https://github.com/Egorka555/LumaFir/releases/download/v0.7.0-beta.1/LumaFir-HomeAssistant-0.9.0.zip) или HACS |

## Демонстрация на реальной гирлянде

[![Кольца на ёлке из 395 светодиодов](assets/effects/rings.jpg)](https://github.com/Egorka555/LumaFir/releases/download/v0.5.6-beta.1/LumaFir_Rings.mp4)

[Смотреть оригинальное видео «Кольца»](https://github.com/Egorka555/LumaFir/releases/download/v0.5.6-beta.1/LumaFir_Rings.mp4) · [Все девять эффектов](#эффекты)

LumaFir — независимый открытый проект на основе GyverTwink Алекса Гайвера. Концепция, оригинальная аппаратная часть, схемы подключения и базовая прошивка происходят из GyverTwink. LumaFir развивает эту основу своими эффектами и возможностями Home Assistant и опирается на другие открытые разработки. Авторы и компоненты перечислены в разделе [«Авторы и лицензии»](#авторы-и-лицензии).

- [Быстрый старт](#быстрый-старт) · [Скачать](#скачать)
- [Возможности](#возможности)
- [Оборудование и прошивка](#оборудование-и-прошивка)
- [Home Assistant и калибровка](#home-assistant-и-калибровка)
- [Эффекты](#эффекты)
- [Обновления и вопросы](#обновления-и-вопросы)
- [Поддержать LumaFir](#поддержать-lumafir)
- [Авторы и лицензии](#авторы-и-лицензии)

## Возможности

- 2D- и 3D-карты, палитры, предпросмотр и 10 пресетов на эффект при включённом проверенном профиле хранения.
- Четыре плейлиста и недельное расписание. После настройки контроллер может воспроизводить эффекты автономно.
- Приложение для Android: пульт, эффекты с предпросмотром, плейлисты, расписание, пресеты, палитры, калибровка камерой и настройка новой гирлянды.
- Настройка Wi‑Fi и автоматическая привязка после прошивки: в прошивке нет паролей.
- Панель Home Assistant на русском, литовском и английском. Домен, идентификаторы сущностей и API совместимы с прежней интеграцией.

## Оборудование и прошивка

[Список деталей, схемы подключения и таблица питания](docs/hardware/README.md). Контроллер — D1 mini (Flash 4 МиБ), данные гирлянды на D1 (GPIO5), кнопка по желанию на D3 (GPIO0) — та же схема, что у GyverTwink. Есть схемы для гирлянд на 5 В и 12 В.

Готовые прошивки на 50–500 светодиодов с порядком цветов GRB и RGB лежат на странице выпуска; [прошить из браузера](docs/INSTALL.md#2-flash-the-firmware). Другие варианты можно [собрать из исходников](docs/INSTALL.md#build-from-source).

## Home Assistant и калибровка

[Установите интеграцию вручную или через HACS](docs/INSTALL.md#5-add-the-garland-to-home-assistant), затем [сделайте 2D- или 3D-карту](docs/INSTALL.md#7-calibrate-the-2d3d-map). Проверено с Home Assistant Core 2026.11.2. После развешивания гирлянды заново сохраните карту для пространственных эффектов.

## Эффекты

Записи сняты на физической ёлке. Ссылки MP4 и GIF открывают файлы релиза, браузер может предложить скачать их.

| Эффект | Оригинал | Превью |
| --- | --- | --- |
| Кольца | [MP4](https://github.com/Egorka555/LumaFir/releases/download/v0.5.6-beta.1/LumaFir_Rings.mp4) | [GIF](https://github.com/Egorka555/LumaFir/releases/download/v0.5.6-beta.1/LumaFir_Rings.gif) |
| Закраска | [MP4](https://github.com/Egorka555/LumaFir/releases/download/v0.5.6-beta.1/LumaFir_Fill.mp4) | [GIF](https://github.com/Egorka555/LumaFir/releases/download/v0.5.6-beta.1/LumaFir_Fill.gif) |
| Снегопад | [MP4](https://github.com/Egorka555/LumaFir/releases/download/v0.5.6-beta.1/LumaFir_Snowfall.mp4) | [GIF](https://github.com/Egorka555/LumaFir/releases/download/v0.5.6-beta.1/LumaFir_Snowfall.gif) |
| Огонь | [MP4](https://github.com/Egorka555/LumaFir/releases/download/v0.5.6-beta.1/LumaFir_Fire.mp4) | [GIF](https://github.com/Egorka555/LumaFir/releases/download/v0.5.6-beta.1/LumaFir_Fire_Effect.gif) |
| Мерцание | [MP4](https://github.com/Egorka555/LumaFir/releases/download/v0.5.6-beta.1/LumaFir_Twinkle.mp4) | [GIF](https://github.com/Egorka555/LumaFir/releases/download/v0.5.6-beta.1/LumaFir_Twinkle.gif) |
| Шум | [MP4](https://github.com/Egorka555/LumaFir/releases/download/v0.5.6-beta.1/LumaFir_Noise.mp4) | [GIF](https://github.com/Egorka555/LumaFir/releases/download/v0.5.6-beta.1/LumaFir_Noise.gif) |
| Диагональный градиент | [MP4](https://github.com/Egorka555/LumaFir/releases/download/v0.5.6-beta.1/LumaFir_Diagonal_Gradient.mp4) | [GIF](https://github.com/Egorka555/LumaFir/releases/download/v0.5.6-beta.1/LumaFir_Diagonal_Gradient.gif) |
| Волна по глубине | [MP4](https://github.com/Egorka555/LumaFir/releases/download/v0.5.6-beta.1/LumaFir_Depth_Wave.mp4) | [GIF](https://github.com/Egorka555/LumaFir/releases/download/v0.5.6-beta.1/LumaFir_Depth_Wave.gif) |
| Радуга | [MP4](https://github.com/Egorka555/LumaFir/releases/download/v0.5.6-beta.1/LumaFir_Rainbow.mp4) | [GIF](https://github.com/Egorka555/LumaFir/releases/download/v0.5.6-beta.1/LumaFir_Rainbow.gif) |

Эффект сплошного цвета доступен для постоянного свечения и проверки порядка каналов.

## Обновления и вопросы

- **Как запустить эффекты по очереди?** Во вкладке «Плейлисты» добавьте эффекты или пресеты, укажите длительность каждого шага, сохраните список и активируйте его во вкладке «Управление».
- **Почему не виден пространственный эффект?** Сохраните подходящую карту на ESP и проверьте её статус в панели.
- **Почему перепутаны красный и зелёный?** У гирлянды другой порядок цветов. Прошейте файл с другим порядком (GRB ↔ RGB), настройки сохранятся.
- **Есть ли приложение для iPhone?** Пока нет. На iPhone используйте Home Assistant.
- **Как обновиться?** Используйте [инструкцию по обновлению](docs/INSTALL.md#8-updates-and-recovery). Сведения о версиях и аппаратных испытаниях — в [истории изменений](CHANGELOG.md). Уязвимости можно сообщить через [политику безопасности](SECURITY.md).

## Поддержать LumaFir

Если проект понравился, вы можете угостить разработчика кофе или добровольно поддержать работу через [Revolut](https://revolut.me/petrovskij) или кнопкой **Sponsor** вверху страницы. Поддержка необязательна, проект полностью бесплатен.

Отсканируйте код, чтобы перевести деньги через Revolut, даже без аккаунта Revolut:

<img src="docs/images/revolut-qr.png" alt="QR-код Revolut для @petrovskij" width="220">

## Авторы и лицензии

[AlexGyver / GyverTwink](https://github.com/AlexGyver/GyverTwink) — исходная идея, прошивка и схемы. [greed54 / ha-gyver-twink](https://github.com/Greed54/ha-gyver-twink) — основа части панели и интеграции. [AlexGyver / FireFX](https://github.com/AlexGyver/FireFX) — источник идей для пространственного огня. См. [MIT License](LICENSE) и [уведомления о сторонних материалах](THIRD_PARTY_NOTICES.md).
