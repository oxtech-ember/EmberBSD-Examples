# Two-interface IPv4 gateway

Use a console and two isolated wired networks. The base system supplies NPF,
dhcpd and Unbound. The optional `gateway` set adds `wg` and `wireguard-go`.
No access point, web service or remote management port is enabled.

Give the LAN interface `10.23.0.1/24` and assign the WAN interface an address
and a default route on a different subnet. Never connect this DHCP server to
a network with an existing DHCP service. The following commands generate
files in a new directory and validate them without replacing system files.

```sh
sh prepare.sh vioif0 vioif1 lab
npfctl validate lab/npf.conf
dhcpd -t -cf "$PWD/lab/dhcpd.conf"
```

Review the rules and adapt the addresses before enabling the services.
Include the absolute path to `lan.conf` in the Unbound configuration and
validate the complete file with `unbound-checkconf`. The resolver listens on
loopback and LAN only. Start Unbound and run dhcpd on the LAN interface only.
Load the rules with `npfctl reload lab/npf.conf`, start NPF and enable
IPv4 forwarding with `sysctl -w net.inet.ip.forwarding=1`. The rules allow
LAN traffic and stateful outbound IPv4 traffic, translate LAN addresses on
the WAN and drop unsolicited inbound WAN traffic. IPv6 forwarding is outside
this example. Keep the console available while testing.

A LAN client should receive an address from 10.23.0.100 through 10.23.0.199
and resolve `gateway.home.arpa` to 10.23.0.1. Check connectivity to a host
beyond the WAN, without adding a route back to the LAN on that host. Test
the inbound drop separately from that host.

To include a point-to-point tunnel, use `sh prepare.sh vioif0 vioif1 lab tun0`
when generating the files. Create `tun0` before loading the rules. This
allows only the inner pair 10.24.0.1 (gateway) and 10.24.0.2 (peer).

Generate a separate `wg genkey` key on
each endpoint with `umask 077` and exchange only public keys. Run `wireguard-go` for it. Use `wg set` to assign
the key via a file, limit each peer to its tunnel address with a /32 and set
the remote endpoint on the gateway. Initiate traffic from the gateway,
then verify the handshake and ping both inner addresses. This keeps the
WAN closed to unsolicited connections. Forwarding LAN clients into the
tunnel requires a separate routing and filtering policy.
