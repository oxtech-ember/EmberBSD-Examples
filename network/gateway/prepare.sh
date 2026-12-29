#!/bin/sh
# SPDX-License-Identifier: MIT
# Write an IPv4 gateway example without changing the host.
set -eu
die() { echo "$*" >&2; exit 2; }
case $# in
    3|4) ;;
    *) die "usage: $0 LAN_INTERFACE WAN_INTERFACE NEW_DIRECTORY [TUN_INTERFACE]" ;;
esac
lan=$1 wan=$2 out=$3 tunnel=${4-}
for dev in "$lan" "$wan"; do
    case "$dev" in
    ''|*[!a-zA-Z0-9_]*|lo[0-9]*) die "invalid interface: $dev" ;;
    esac
done
[ "$lan" != "$wan" ] || die "LAN and WAN must be distinct"
case "$out" in ''|-*) die "invalid output directory" ;; esac
tunnel_rules=
if [ "$#" = 4 ]; then
    case "$tunnel" in
        tun[0-9]|tun[0-9][0-9]) ;;
        *) die "invalid tunnel interface" ;;
    esac
    [ "$tunnel" != "$lan" ] && [ "$tunnel" != "$wan" ] || die "tunnel must be separate"
    tunnel_rules="    pass on $tunnel family inet4 from 10.24.0.2 to 10.24.0.1
    pass on $tunnel family inet4 from 10.24.0.1 to 10.24.0.2"
fi
umask 077
mkdir "$out"

cat >"$out/npf.conf" <<RULES
\$lan = "$lan"
\$wan = "$wan"
\$clients = { 10.23.0.0/24 }
map \$wan dynamic \$clients -> inet4(\$wan)
group "external" on \$wan {
    pass stateful out family inet4 all
    block in all
}
group "internal" on \$lan {
    pass in family inet4 proto udp from any port 68 to any port 67
    pass in family inet4 from \$clients
    pass out family inet4 all
}
group default {
    block all
    pass on lo0 all
$tunnel_rules
}
RULES

cat >"$out/dhcpd.conf" <<'DHCP'
authoritative;
default-lease-time 3600;
max-lease-time 86400;
subnet 10.23.0.0 netmask 255.255.255.0 {
    range 10.23.0.100 10.23.0.199;
    option routers 10.23.0.1;
    option domain-name-servers 10.23.0.1;
}
DHCP

cat >"$out/lan.conf" <<'DNS'
server:
    interface: 127.0.0.1
    interface: 10.23.0.1
    access-control: 127.0.0.0/8 allow
    access-control: 10.23.0.0/24 allow
    access-control: 0.0.0.0/0 refuse
    local-zone: "gateway.home.arpa." static
    local-data: "gateway.home.arpa. 60 IN A 10.23.0.1"
DNS
