# LumaFir

В этой ветке реализованы новые «Змейка» и «3D-Спираль». Выполняются программные проверки; физические испытания новой реализации ещё не проведены. См. [отчёт](docs/MOVING_EFFECTS.md).

<img src="assets/branding/LumaFir_logo_black_outline.png" alt="LumaFir" width="144">

**LumaFir — открытый контроллер адресной ёлочной гирлянды с 2D/3D-эффектами**

[English](README.md)

ESP8266 рассчитывает эффекты на самой гирлянде. Из Home Assistant можно выбрать эффект, отредактировать его параметры и составить плейлист. На демонстрационной ёлке установлены 395 адресных светодиодов.

## Демонстрация на реальной гирлянде

[![Кольца на ёлке из 395 светодиодов](assets/effects/rings.jpg)](https://github.com/Egorka555/LumaFir/releases/download/v0.5.6-beta.1/LumaFir_Rings.mp4)

[Смотреть оригинальное видео «Кольца»](https://github.com/Egorka555/LumaFir/releases/download/v0.5.6-beta.1/LumaFir_Rings.mp4) · [Все девять эффектов](#эффекты)

LumaFir — независимый открытый проект на основе GyverTwink Алекса Гайвера. Концепция, оригинальная аппаратная часть, схемы подключения и базовая прошивка происходят из GyverTwink. LumaFir развивает эту основу своими эффектами и возможностями Home Assistant и опирается на другие открытые разработки. Авторы и компоненты перечислены в разделе [«Авторы и лицензии»](#авторы-и-лицензии).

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
- Панель Home Assistant на русском, литовском и английском. Домен, идентификаторы сущностей и API совместимы с прежней интеграцией.

## Оборудование и прошивка

[Список деталей, схемы и расчёт питания](docs/hardware/README.md). Проверенный вариант — D1 mini с Flash 4 МиБ и GPIO5 (D1). Напряжение, тип и порядок цветов уточняются для конкретной гирлянды. Для NodeMCU нужно проверить профиль платы и разметку Flash. ESP32-WROOM-32U остаётся будущей платформой.

[Первая запись](docs/INSTALL.md#first-flash). Настройте свой приватный профиль, соберите прошивку PlatformIO и загрузите по USB. Готовый общедоступный бинарник беты служит для проверки сборки с пустой конфигурацией.

## Home Assistant и калибровка

[Установите интеграцию вручную или через HACS](docs/INSTALL.md#home-assistant), затем [сделайте 2D- или 3D-карту](docs/INSTALL.md#calibration). Проверено с Home Assistant Core 2026.11.2. После развешивания гирлянды заново сохраните карту для пространственных эффектов.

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
- **Почему перепутаны красный и зелёный?** Проверьте по отдельности основные цвета и укажите корректный `GT_LED_ORDER` в локальном профиле прошивки.
- **Как обновиться?** Используйте [инструкцию для OTA и USB](docs/INSTALL.md#updates-and-recovery). Сведения о версиях и аппаратных испытаниях — в [истории изменений](CHANGELOG.md). Уязвимости можно сообщить через [политику безопасности](SECURITY.md).

## Поддержать LumaFir

Если проект понравился, вы можете угостить разработчика кофе или добровольно поддержать работу через [Revolut](https://revolut.me/petrovskij) или кнопкой **Sponsor** вверху страницы. Поддержка необязательна, проект полностью бесплатен.

Отсканируйте код, чтобы перевести деньги через Revolut, даже без аккаунта Revolut:

<img src="docs/images/revolut-qr.png" alt="QR-код Revolut для @petrovskij" width="220">

## Авторы и лицензии

[AlexGyver / GyverTwink](https://github.com/AlexGyver/GyverTwink) — исходная идея, прошивка и схемы. [greed54 / ha-gyver-twink](https://github.com/Greed54/ha-gyver-twink) — основа части панели и интеграции. [AlexGyver / FireFX](https://github.com/AlexGyver/FireFX) — источник идей для пространственного огня. См. [MIT License](LICENSE) и [уведомления о сторонних материалах](THIRD_PARTY_NOTICES.md).
