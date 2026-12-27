# Nebula VPN — 0.2.0 engineering preview

Windows 10/11 x64, original Qt 6 Widgets interface, official embedded WireGuardNT tunnel service. The desktop client is offline-first and does not use an account, enrollment API or token. The optional legacy Node.js API remains available only for existing server administrators.

## Быстрый старт с уже настроенным WireGuard

1. Убедись, что сервер WireGuard запущен, UDP endpoint доступен через панель VPS, а публичный ключ клиента добавлен в peer на сервере. Для VPS без systemd используй `wg-quick up wg0` (если интерфейс ещё не поднят). Проверка: `wg show wg0`. Не запускай дополнительный сервис на занятом порту.
2. Скопируй свой приватный клиентский файл через SSH/SCP на доверенный ПК. Подставь собственные SSH-порт, адрес и путь к ключу:

```powershell
scp -i "$env:USERPROFILE\.ssh\your_ssh_key" -P SSH_PORT root@VPS_IP:/root/nebula-client.conf "$env:USERPROFILE\Downloads\nebula-client.conf"
```

3. Установи EXE из GitHub Actions (Artifacts → NebulaVPN-Setup-x64). Открой Settings, нажми Import .conf и выбери этот файл. Нажми большую кнопку на главном экране. При следующем запуске импорт не нужен.
4. Проверь статус Connected и свежий handshake на сервере через `wg show wg0`. После успешного импорта удали открытый файл с ПК, если он больше не нужен. Резервную копию храни только в защищённом хранилище. Конфигурацию и ключи не отправляй в чат и не добавляй в Git.

Поддерживается один IPv4 Interface и один Peer: PrivateKey, Address, DNS (IPv4), MTU, PublicKey, PresharedKey (необязательно), Endpoint (IPv4/DNS host:port), AllowedIPs и PersistentKeepalive. По умолчанию MTU 1340, DNS 1.1.1.1/1.0.0.1, keepalive 25. Скрипты, дополнительные peers, IPv6-адрес интерфейса и другие параметры не импортируются. Full tunnel добавляет IPv6 default route для блокирования прямого IPv6-трафика; сервер IPv6-интернет не предоставляет. Split tunnel поддерживает только IPv4 CIDR, системный DNS может идти напрямую. География — редактируемая подпись, не автоматическая проверка.

## Сборка Windows

Потребуются Windows x64 с Git, Visual Studio 2022 C++ Desktop, Windows SDK, CMake, Qt 6.8.3 MSVC x64, Inno Setup 6. В PATH должны быть cmake, windeployqt и git. Скрипты скачивают официальные upstream компоненты; при проверке подписи DLL ошибка приведёт к остановке. Для строгого контроля происхождения SDK передай проверенный SHA-256 через -NtSha256. CI использует официальный источник по HTTPS и проверку подписи драйвера/DLL, но хеш SDK по умолчанию не закреплён.

```powershell
./scripts/fetch-wireguard.ps1
./scripts/build-windows.ps1
& "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe" installer/NebulaVPN.iss
```

При необходимости передай -QtDir (каталог Qt6Config.cmake). Workflow Nebula CI собирает Windows EXE-установщик, запускает тесты и сохраняет artifact NebulaVPN-Setup-x64. Приложение и установщик пока не имеют собственной Authenticode-подписи. Не раздавай неподписанный preview другим пользователям.

## Режимы и безопасность

- Full tunnel: IPv4 default + IPv6 default, штатный WireGuard Windows firewall (Kill Switch пока жив сервис), DNS 1.1.1.1/1.0.0.1. IPv6 направляется в туннель, но сервер не маршрутизирует его; подтвердить отсутствие утечки на Windows перед эксплуатацией.
- Split tunnel: включающие IPv4 CIDR, не список EXE. Обычный системный DNS и прочие маршруты могут идти напрямую. Kill Switch отключён; режимы взаимоисключающие.
- Kill Switch не является постоянной политикой блокировки после остановки или аварии сервиса. Проверить поведение при падении, перезагрузке и в моменты старта/остановки. Никогда не считать защиту подтверждённой только по индикатору.
- Приложение запускается с UAC и устанавливает временный системный tunnel service. Закрытие окна не останавливает активное подключение. Disconnect останавливает и удаляет сервис.
- Ключ клиента импортируется из локального WireGuard-конфига. Windows DPAPI (machine scope, для LocalSystem) и защищённый ACL в ProgramData/NebulaVPN. Администратор компьютера всё равно может достать ключ. Нет гарантии очистки всех копий в RAM.
- API не требуется клиенту. Опциональный старый серверный API не следует выставлять наружу.
- Защиту доступа к внутренним сетям на самостоятельно настроенном сервере проверяй отдельно. Не добавляй публичное API без TLS, отдельной аутентификации и аудита.
- Программа не содержит ранее присланных SSH-ключей. Удали прежний раскрытый ключ из authorized_keys, если ещё не сделал.

## Обслуживание старого опционального серверного API (не нужно для wg0)

```bash
/opt/nebula-vpn/manage.sh status
/opt/nebula-vpn/manage.sh stop
/opt/nebula-vpn/manage.sh start
/opt/nebula-vpn/manage.sh restart
```

После перезапуска контейнера необходимо выполнить start через консоль панели либо настроить его в startup-механизме хостинга. Автозапуск не навязан: механизм провайдера не подтверждён. Состояние peers находится в /etc/nebula-vpn/peers.json, заново применяется при запуске API. /etc/wireguard/nebula0.conf содержит серверный ключ. Резервное копирование этих директорий — только в зашифрованное приватное хранилище. Следи за сроком аренды Switched.

Администратор может просматривать и отзывать устройства через API (см. docs/API.md). Удаление программы не удаляет ключи из ProgramData автоматически; отзыв на сервере и очистку выполняет владелец.

## Проверки

```bash
node --test server/tests/*.test.mjs
bash -n server/install.sh
bash -n server/manage.sh
```

См. docs/VALIDATION.md. Для продакшена необходимы ручные тесты Windows, проверка утечек, тест реального UDP и аудит безопасности.

## Dependencies

- [WireGuard Windows embeddable service](https://git.zx2c4.com/wireguard-windows/tree/embeddable-dll-service/README.md)
- [WireGuardNT SDK](https://download.wireguard.com/wireguard-nt/)
- [WireGuard Windows network and firewall behavior](https://git.zx2c4.com/wireguard-windows/about/docs/netquirk.md)
- Qt 6, Inno Setup. Third-party dependencies retain their own licenses. Before redistribution, review Qt LGPL/GPL/commercial terms, provide required notices and corresponding source/offer as applicable. This preview does not assert redistribution compliance or contain third-party binaries.
