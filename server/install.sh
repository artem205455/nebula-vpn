#!/usr/bin/env bash
set -euo pipefail
[[ $EUID == 0 ]] || { echo 'Run as root'; exit 1; }
PORT=${1:-20021}
ENDPOINT=${2:?Usage: install.sh INTERNAL_UDP_PORT PUBLIC_HOST:PUBLIC_PORT}
[[ $PORT =~ ^[0-9]+$ ]] && (( PORT>=1 && PORT<=65535 )) || exit 1
[[ $ENDPOINT =~ ^[a-zA-Z0-9.-]+:[0-9]+$ ]] || exit 1
apt-get update
apt-get install -y wireguard-tools iptables nodejs openssl iproute2
node -e 'if(+process.versions.node.split(".")[0]<20)process.exit(1)'
umask 077
D=/etc/nebula-vpn
[[ ! -e $D ]] || { echo 'Existing installation; refusing overwrite'; exit 1; }
[[ -z "$(ss -H -lun "sport = :$PORT")" ]] || { echo 'UDP port already used'; exit 1; }
install -d -m 700 "$D" /etc/wireguard
install -d -m 755 /opt/nebula-vpn
install -m 644 "$(dirname "$0")/api.mjs" /opt/nebula-vpn/api.mjs
install -m 755 "$(dirname "$0")/manage.sh" /opt/nebula-vpn/manage.sh
wg genkey > "$D/server.key"
wg pubkey < "$D/server.key" > "$D/server.pub"
openssl rand -hex 32 > "$D/api.token"
printf '[]\n' > "$D/peers.json"
WAN=$(ip -4 route show default | awk 'NR==1 {print $5}')
[[ $WAN =~ ^[a-zA-Z0-9_.-]+$ ]] || exit 1
test ! -e /etc/wireguard/nebula0.conf
cat > /etc/wireguard/nebula0.conf <<CONF
[Interface]
Address = 10.66.66.1/24
ListenPort = $PORT
PrivateKey = $(cat "$D/server.key")
MTU = 1340
PostUp = sysctl -w net.ipv4.ip_forward=1
PostUp = iptables -I FORWARD -i %i -o $WAN -s 10.66.66.0/24 -j ACCEPT
PostUp = iptables -I FORWARD -i $WAN -o %i -d 10.66.66.0/24 -m conntrack --ctstate RELATED,ESTABLISHED -j ACCEPT
PostUp = iptables -I INPUT -i %i -j REJECT
PostUp = iptables -I FORWARD -i %i -d 10.0.0.0/8 -j REJECT
PostUp = iptables -I FORWARD -i %i -d 172.16.0.0/12 -j REJECT
PostUp = iptables -I FORWARD -i %i -d 192.168.0.0/16 -j REJECT
PostUp = iptables -I FORWARD -i %i -d 169.254.0.0/16 -j REJECT
PostUp = iptables -I FORWARD -i %i -d 100.64.0.0/10 -j REJECT
PostUp = iptables -t nat -A POSTROUTING -s 10.66.66.0/24 -o $WAN -j MASQUERADE
PostDown = iptables -D FORWARD -i %i -o $WAN -s 10.66.66.0/24 -j ACCEPT
PostDown = iptables -D FORWARD -i $WAN -o %i -d 10.66.66.0/24 -m conntrack --ctstate RELATED,ESTABLISHED -j ACCEPT
PostDown = iptables -D INPUT -i %i -j REJECT
PostDown = iptables -D FORWARD -i %i -d 10.0.0.0/8 -j REJECT
PostDown = iptables -D FORWARD -i %i -d 172.16.0.0/12 -j REJECT
PostDown = iptables -D FORWARD -i %i -d 192.168.0.0/16 -j REJECT
PostDown = iptables -D FORWARD -i %i -d 169.254.0.0/16 -j REJECT
PostDown = iptables -D FORWARD -i %i -d 100.64.0.0/10 -j REJECT
PostDown = iptables -t nat -D POSTROUTING -s 10.66.66.0/24 -o $WAN -j MASQUERADE
CONF
printf '{"serverPublicKey":"%s","endpoint":"%s"}\n' "$(cat "$D/server.pub")" "$ENDPOINT" > "$D/server.json"
/opt/nebula-vpn/manage.sh start
echo 'Installed. Read the API token locally with: cat /etc/nebula-vpn/api.token'
