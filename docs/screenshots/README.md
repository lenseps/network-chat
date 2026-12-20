# Скриншоты и подтверждения

Оригиналы находятся в `docs/attachment/`. Их имена и расположение не менялись.

## UDP HELLO

![UDP HELLO в Wireshark](../attachment/udp_broadcaster_in_wireshark_hello_packet.png)

Wireshark показывает datagram от `198.18.0.1` к `255.255.255.255`, UDP destination port 49500, с payload `ITTOP|1|HELLO|1234|nickname|`. Снимок подтверждает видимую отправку HELLO и порядок полей, но не получение пакета другим экземпляром.

## UDP BYE

![UDP BYE в Wireshark](../attachment/udp_broadcaster_in_wireshark_bye_packet.png)

На снимке виден BYE к `255.255.255.255:49500` с пустым payload. Он не подтверждает удаление peer получателем или однократность отправки при shutdown.

## TCP MSG

![TCP MSG в Wireshark](../attachment/tcp_msg.png)

В данных loopback-пакета к порту 49500 виден `ITTOP|1|MSG|1234_1|nickname|Hi` с байтом LF в конце. В таблице кадров также показаны SYN, SYN/ACK и ACK перед передачей данных. Снимок подтверждает видимый TCP handshake и содержимое захваченного кадра, но не его обработку сервером.

## TCP ACK

![TCP ACK в Wireshark](../attachment/tcp_ack.png)

В ответном пакете видны `ITTOP|1|ACK|1234_0|nickname|` и LF. Снимок показывает пустой payload ACK, но не проверку ответа клиентом.

## Потоки в отладчике

![Список потоков в отладчике](../attachment/ide_threads.png)

Снимок VS Code/GDB показывает breakpoint в `TcpServer::_listen()` на строке настройки send timeout, стек вызовов и список потоков. В списке есть системные кадры Windows; приписать все показанные потоки Network Chat нельзя. Скриншот не доказывает корректное завершение потоков.

## Отсутствующие доказательства

Нет изображений `/list`/`/msg` end-to-end обмена, удаления peer после BYE, удаления по timeout, отказа при заполненном клиентском лимите, кадра ровно 64 KiB и кадра сверх лимита, закрытия сервера с активными клиентами или измерений использования памяти/дескрипторов. Эти проверки требуют новых воспроизводимых запусков; фиктивные изображения не добавлялись.
