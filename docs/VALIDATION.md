# Acceptance checklist

Local verified: Node.js integration tests against real HTTP listener and fake wg command executor; shell syntax checks. No access to Windows toolchain or real VPS in this environment. Test results do not demonstrate successful WireGuard connectivity.

Before declaring a release:
- [ ] Windows GitHub Actions build, Qt unit test and Inno installer succeed.
- [ ] Install on a clean Windows 10/11 x64 machine; verify UI sizing at 100/125/150% DPI.
- [ ] Check DLL signatures and installation directory ACL, run application only from protected Program Files.
- [ ] Register through SSH, inspect filesystem ACL and encrypted config. Verify server only sees public key.
- [ ] Verify /opt/nebula-vpn/manage.sh status shows authenticated handshake and traffic counters.
- [ ] Verify public IPv4 changes to expected server egress, not necessarily inbound NAT IP.
- [ ] With Full tunnel active, simulate UDP loss and test IPv4, DNS, IPv6 leak with multiple network adapters; confirm traffic cannot bypass while service remains running.
- [ ] Simulate service crash, reboot, sleep/resume, graceful disconnect; document exposure windows. No always-on fail-closed claim.
- [ ] Split routes: only selected CIDRs traverse VPN; test DNS and IPv6 direct behavior.
- [ ] Revoke device; verify it cannot handshake again. Restart server API and confirm remaining peers restored.
- [ ] Assess install/uninstall with active service, confirm no leftover SCM entry, review Qt deployment and runtime licenses.
- [ ] Perform security review and performance benchmarks before broad distribution.
