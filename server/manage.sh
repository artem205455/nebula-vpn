#!/usr/bin/env bash
set -euo pipefail
umask 077
pidfile=/run/nebula-api.pid
running(){ [[ -s $pidfile ]] && [[ "$(cat "$pidfile")" =~ ^[0-9]+$ ]] && kill -0 "$(cat "$pidfile")" 2>/dev/null && grep -aq '/opt/nebula-vpn/api.mjs' "/proc/$(cat "$pidfile")/cmdline"; }
case "${1:-}" in
 start)
   if ! ip link show nebula0 >/dev/null 2>&1; then wg-quick up nebula0; fi
   if ! running; then
     nohup node /opt/nebula-vpn/api.mjs >> /var/log/nebula-api.log 2>&1 </dev/null &
     echo $! > "$pidfile"
     sleep 1
     running || { echo 'API failed; see /var/log/nebula-api.log'; exit 1; }
   fi
   ;;
 stop)
   if running; then kill "$(cat "$pidfile")"; fi
   rm -f "$pidfile"
   if ip link show nebula0 >/dev/null 2>&1; then wg-quick down nebula0; fi
   ;;
 restart) "$0" stop; "$0" start ;;
 status) wg show nebula0; if running; then echo 'API running'; else echo 'API stopped'; exit 1; fi ;;
 *) echo "Usage: $0 start|stop|restart|status"; exit 1 ;;
esac
