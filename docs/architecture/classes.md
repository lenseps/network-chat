# Классы и компоненты

## Socket

`Socket` в `src/Socket.hpp` владеет дескриптором `SOCKET`. Копирование запрещено; move-конструктор передаёт дескриптор и устанавливает у исходного объекта `INVALID_SOCKET`. Деструктор вызывает `_close()`, который закрывает только валидный дескриптор, сообщает об ошибке `closesocket()` и затем помечает дескриптор недействительным.

Конструктор принимает `AddressFamily`, `SocketType` и `ProtocolType`. Основные операции: `_connect()`, `_bind()`, `_listen()`, `_accept()`, `_sendAll()`, `_receive()`, `_receiveFrom()`, `_sendTo()` и `_waitReadable()`. `_accept()` возвращает новый `Socket`, поэтому принятый дескриптор далее управляется RAII. В проекте этот класс используется обоими транспортами; специализированных классов `TcpSocket` или `UdpSocket` нет.

## WinsockRuntime

`WinsockRuntime` в `src/WinsockRuntime.hpp` управляет временем жизни Winsock для процесса. Конструктор вызывает `WSAStartup(MAKEWORD(2, 2), ...)` и выбрасывает исключение при ошибке. Копирование и перемещение запрещены. Деструктор вызывает `WSACleanup()`; если вызов завершается ошибкой, код Winsock выводится в stderr. Объект создаётся в `main()` до создания сокетов, поэтому сетевые объекты уничтожаются раньше него.

## Protocol, TopType и TopMessage

`TopType` перечисляет `Hello`, `Bye`, `Msg` и `Ack`. `TopMessage` хранит `type`, `sender_id`, `nickname`, `payload`. Пространство имён `Protocol` содержит `typeName()`, `parseType()`, `validate()`, `serialize()` и `deserialize()`, а также константы `Prefix`, `Version`, `Delimiter` и `MaxWireMessageSize`.

Это функции и структуры, не сетевой менеджер и не отдельная сущность с ресурсами. `TcpClient`, `TcpServer`, `Broadcaster` и `Listener` используют один и тот же сериализатор и валидатор.

## TcpServer

`TcpServer` слушает TCP-порт 49500. Публичные методы `_start()` и `_stop()` управляют accept-потоком и пулом клиентов. `_listen()` принимает соединения и помещает их в `_pending_clients`; `_clientWorker()` извлекает сокет и вызывает `_handleClient()`.

Пул ограничен четырьмя `_client_workers`, очередь ограничена четырьмя `_pending_clients`. При заполненной очереди сервер закрывает только что принятое соединение и пишет сообщение об отказе. На принятых сокетах задаётся `SO_SNDTIMEO` в 1000 мс. `_handleClient()` читает кадр до LF, ограничивает тело размером `Protocol::MaxWireMessageSize`, выводит валидный MSG, отправляет пустой ACK и возвращается. Соединение закрывается после обработки одного сообщения.

Сокет клиента локален для `_clientWorker()` и закрывается его деструктором после выхода из `_handleClient()`. Слушающий сокет закрывает `_stop()` после join потоков.

## TcpClient

`TcpClient` хранит IP, порт и `_expected_sender_id`. Конструктор принимает эти три параметра. `_sendMessage()` принимает `TopMessage` и ссылку для результата ACK; отправляет только корректный MSG, запрещает LF в сериализованном теле и ждёт ответ не дольше 5000 мс. Соединение создаётся локально и закрывается RAII при любом выходе из метода.

Успех возвращается только после проверки ACK: десериализация прошла, тип равен `Ack`, ID совпадает с ожидаемым, payload пуст. Остальные ответы считаются ошибкой доставки.

## Broadcaster

`Broadcaster` хранит sender ID, nickname, UDP `Socket`, флаг `_running`, поток `_worker`, `_wait_mutex`, `_send_mutex` и condition variable `_condition`. `_start()` запускает `_broadcast()`, который рассылает `HELLO` каждые три секунды. `_stop()` под `_send_mutex` один раз отправляет `BYE`, сбрасывает `_running`, уведомляет condition variable и join-ит поток. Деструктор вызывает `_stop()`.

## Listener и ActiveUser

`Listener` хранит локальный sender ID, UDP `Socket`, `_running`, поток `_worker`, таблицу `_users` и `_users_mutex`. `_listen()` принимает пакеты на 49500, вызывает `Protocol::deserialize()` и обновляет таблицу для HELLO/BYE. `_removeInactiveUsers()` удаляет записи старше 10 секунд. `_getUsers()` возвращает копию таблицы под mutex.

`ActiveUser` содержит `nickname`, IP отправителя и `last_seen`. Отдельного `PeerManager` нет; операции со списком пользователей реализованы внутри `Listener`.

## Console и main

`Console::write()` собирает запись в `std::ostringstream`, затем под общей функцией `Console::outputMutex()` атомарно выводит строку и сбрасывает поток. Это помогает не смешивать записи потоков приложения. Ввод команд через `std::getline()` остаётся в `main.cpp` и не удерживает mutex.

`main()` не принимает аргументы командной строки. Он управляет временем жизни компонентов, разбирает `/list`, `/msg <SENDER_ID> <text>` и `/exit`, затем останавливает TCP-сервер, broadcaster и listener. Конфигурация UTF-8 задаётся `configureConsoleUtf8()`.
