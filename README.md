# Nebula VPN — 0.1.0 engineering preview

Windows 10/11 x64 client with original Qt 6 Widgets interface and the official embedded WireGuardNT tunnel service. Linux server and authenticated Node.js administration API. This repository is **source code**, not a tested Windows binary.

## Быстрый старт для Switched.cloud

1. Проверь в панели, что **VPS_IP:20021 UDP** проброшен на внутренний порт 20021. Если внутренний порт иной, укажи его первым аргументом install.sh, а внешний endpoint вторым. SSH: VPS_IP:SSH_PORT. Замени VPS_IP, SSH_PORT и путь к ключу своими значениями. Не изменяй SSH-конфигурацию.
2. Распакуй архив на Windows. В PowerShell из каталога проекта:

```powershell
scp -i "$env:USERPROFILE\.ssh\your_ssh_key" -P SSH_PORT -r server root@VPS_IP:/root/nebula-server
ssh -i "$env:USERPROFILE\.ssh\your_ssh_key" -p SSH_PORT root@VPS_IP
```

3. В SSH, только если порт свободен:

```bash
bash /root/nebula-server/install.sh 20021 VPS_IP:20021
/opt/nebula-vpn/manage.sh status
```

Если ранее был поднят wg0 с этим портом, не удаляй его вслепую: установщик остановится, когда UDP уже занят. Новый интерфейс называется nebula0. Маршрутизация IPv4 через NAT, MTU 1340. IPv6-интернет не реализован. API слушает строго 127.0.0.1:8787. Сервисные ключи создаются непосредственно на твоём сервере. Настройка не требует systemd, Docker, дополнительных публичных портов или стороннего VPN-клиента.

4. В отдельном PowerShell открой защищённое локальное перенаправление, оставь окно открытым:

```powershell
ssh -i "$env:USERPROFILE\.ssh\your_ssh_key" -p SSH_PORT -o ExitOnForwardFailure=yes -N -L 127.0.0.1:8787:127.0.0.1:8787 root@VPS_IP
```

5. В исходной SSH-сессии выведи токен **только у себя**:

```bash
cat /etc/nebula-vpn/api.token
```

6. Собери Windows-приложение (см. ниже), установи EXE. Открой Settings, вставь токен, нажми Register device. Закрой SSH-перенаправление после успешной регистрации (оно больше не нужно для VPN). На Connection нажми Connect. Статус Connected отображается только после реального handshake. Серверный API не получает приватный ключ клиента и не хранит его. Не отправляй токен и ключи в чат.

## Сборка Windows

Потребуются Windows x64 с Git, Visual Studio 2022 C++ Desktop, Windows SDK, CMake, Qt 6.8.3 MSVC x64, vcpkg и Inno Setup 6. В PATH должны быть cmake, windeployqt и git. Скрипты скачивают официальные upstream компоненты; при проверке подписи DLL ошибка приведёт к остановке. Для строгого контроля происхождения SDK передай проверенный SHA-256 через -NtSha256. CI использует официальный источник по HTTPS и проверку подписи драйвера/DLL, но хеш SDK по умолчанию не закреплён.

```powershell
./scripts/fetch-wireguard.ps1
./scripts/build-windows.ps1
& "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe" installer/NebulaVPN.iss
```

При необходимости передай -QtDir (каталог Qt6Config.cmake) и -VcpkgRoot. В GitHub создай приватный репозиторий, загрузив **содержимое** nebula-vpn (включая .github). Workflow Nebula CI собирает Windows EXE-установщик, запускает тесты и сохраняет artifact NebulaVPN-Setup-x64. CI здесь подготовлен, но не запущен; сборка Windows не проверена. Приложение и установщик пока не имеют собственной Authenticode-подписи. Не раздавай неподписанный preview другим пользователям.

## Режимы и безопасность

- Full tunnel: IPv4 default + IPv6 default, штатный WireGuard Windows firewall (Kill Switch пока жив сервис), DNS 1.1.1.1/1.0.0.1. IPv6 направляется в туннель, но сервер не маршрутизирует его; подтвердить отсутствие утечки на Windows перед эксплуатацией.
- Split tunnel: включающие IPv4 CIDR, не список EXE. Обычный системный DNS и прочие маршруты могут идти напрямую. Kill Switch отключён; режимы взаимоисключающие.
- Kill Switch не является постоянной политикой блокировки после остановки или аварии сервиса. Проверить поведение при падении, перезагрузке и в моменты старта/остановки. Никогда не считать защиту подтверждённой только по индикатору.
- Приложение запускается с UAC и устанавливает временный системный tunnel service. Закрытие окна не останавливает активное подключение. Disconnect останавливает и удаляет сервис.
- Ключ клиента создаётся локально через libsodium X25519. Windows DPAPI (machine scope, для LocalSystem) и защищённый ACL в ProgramData/NebulaVPN. Администратор компьютера всё равно может достать ключ. Нет гарантии очистки всех копий в RAM.
- API использует токен администратора; только владелец сервера и доверенный Windows ПК должны иметь доступ. Не открывай 8787 наружу. SSH agent forwarding не нужен.
- VPN-клиентам по умолчанию запрещён доступ к RFC1918/CGNAT/link-local сетям через туннель и к локальным службам сервера. Не добавляй публичное API без TLS, отдельной аутентификации и аудита.
- Программа не содержит ранее присланных SSH-ключей. Удали прежний раскрытый ключ из authorized_keys, если ещё не сделал.

## Обслуживание без systemd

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
- Qt 6, libsodium, Inno Setup. Third-party dependencies retain their own licenses. Before redistribution, review Qt LGPL/GPL/commercial terms, provide required notices and corresponding source/offer as applicable. This preview does not assert redistribution compliance or contain third-party binaries.
