# Документация Network Chat

Network Chat — консольное LAN-приложение на C++ для обнаружения экземпляров чата по UDP и отправки сообщений напрямую по TCP. Реализация использует Winsock и рассчитана на Windows.

## Возможности

- Периодическая рассылка `HELLO` и отправка `BYE` при штатной остановке.
- Обновление списка соседей по `HELLO`, удаление по `BYE` и после 10 секунд без активности.
- Отправка `MSG` с подтверждением `ACK`.
- Ограничение TCP-кадра размером 64 KiB, четыре рабочих потока TCP-сервера и очередь до четырёх ожидающих соединений.
- Консольные команды `/list`, `/msg` и `/exit`.

## Документы

- [Обзор архитектуры](architecture/overview.md)
- [Протокол ITTOP](architecture/protocol.md)
- [Классы и компоненты](architecture/classes.md)
- [Потоки и завершение](architecture/threading.md)
- [Сборка](guides/build.md)
- [Запуск и команды](guides/usage.md)
- [Отчёт о тестировании](testing/test-report.md)
- [Python-тесты и вспомогательный отправитель пакетов](testing/python-tests.md)
- [Проверки ресурсов](testing/resource-check.md)
- [Перечень скриншотов](screenshots/README.md)

Исходные изображения находятся в [docs/attachment/](attachment/).
