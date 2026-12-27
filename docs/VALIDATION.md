# Acceptance checklist

Local verified: Node.js integration tests against real HTTP listener and fake wg command executor; shell syntax checks. No access to Windows toolchain or real VPS in this environment. Test results do not demonstrate successful WireGuard connectivity.

Before declaring a release:
- [ ] Windows GitHub Actions build, Qt unit test and Inno installer succeed.
- [ ] Install on a clean Windows 10/11 x64 machine; verify UI sizing at 100/125/150% DPI.
- [ ] Check DLL signatures and installation directory ACL, run application only from protected Program Files.
- [ ] Import a local .conf; restart the app and verify no reimport or API is needed. Inspect filesystem ACL and encrypted config.
- [ ] Verify wg show wg0 shows authenticated handshake and traffic counters.
- [ ] Verify public IPv4 changes to expected server egress, not necessarily inbound NAT IP.
- [ ] With Full tunnel active, simulate UDP loss and test IPv4, DNS, IPv6 leak with multiple network adapters; confirm traffic cannot bypass while service remains running.
- [ ] Simulate service crash, reboot, sleep/resume, graceful disconnect; document exposure windows. No always-on fail-closed claim.
- [ ] Split routes: only selected CIDRs traverse VPN; test DNS and IPv6 direct behavior.
- [ ] Remove the client's public key from WireGuard; verify it cannot handshake again. Verify peer persistence at restart.
- [ ] Assess install/uninstall with active service, confirm no leftover SCM entry, review Qt deployment and runtime licenses.
- [ ] Perform security review and performance benchmarks before broad distribution.
