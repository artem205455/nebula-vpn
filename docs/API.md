# Local administrative API

Base: http://127.0.0.1:8787 (server loopback; use SSH local forwarding).
All endpoints require Authorization: Bearer <token>. POST requires application/json.

| Route | Method | Purpose |
|---|---|---|
| /v1/health | GET | API health |
| /v1/peers | GET | List registered public keys and IP slots |
| /v1/enroll | POST | Idempotent registration using {"publicKey":"..."} |
| /v1/revoke | POST | Remove device by public key |

Server-generated response includes address, serverPublicKey, endpoint, public DNS and MTU. Administration token is global; do not give it to untrusted users. Private keys are never part of API responses. Use a new token if disclosed: stop service, regenerate /etc/nebula-vpn/api.token with openssl rand -hex 32, start service. Never paste its value into a shell history or screenshots.
