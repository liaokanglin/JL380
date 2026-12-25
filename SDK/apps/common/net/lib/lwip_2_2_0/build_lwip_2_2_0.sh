#!/bin/sh
# 由 tools/export_src_lib.py 生成,用于在导出包内做干净环境自检。
set -e
SCRIPT_DIR=$(cd "$(dirname "$0")" && pwd)
cd "$SCRIPT_DIR/../../../../.."
CC="${CC:-/opt/reltool/pi32v2/bin/clang}"
CXX="${CXX:-/opt/reltool/pi32v2/bin/clang}"
AR="${AR:-/opt/pi32v2/bin/lto-ar}"
LIB="cpu/br33/liba/lwip_2_2_0.a"
RSP="$SCRIPT_DIR/lwip_2_2_0_flags.rsp"

mkdir -p "$(dirname "cpu/br33/liba/lwip_2_2_0.a")"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/apps/cdp/cdp_server.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/apps/cdp/cdp_server.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/apps/cdp/cdp_server.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/apps/ctp/ctp_client.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/apps/ctp/ctp_client.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/apps/ctp/ctp_client.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/apps/ctp/ctp_clinent.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/apps/ctp/ctp_clinent.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/apps/ctp/ctp_clinent.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/apps/ctp/ctp_server.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/apps/ctp/ctp_server.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/apps/ctp/ctp_server.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/apps/dhcp_srv/dhcp_srv.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/apps/dhcp_srv/dhcp_srv.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/apps/dhcp_srv/dhcp_srv.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/apps/ntp/ntp.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/apps/ntp/ntp.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/apps/ntp/ntp.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/apps/ntp/time.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/apps/ntp/time.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/apps/ntp/time.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/apps/sock_api/sock_api.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/apps/sock_api/sock_api.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/apps/sock_api/sock_api.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/api/api_lib.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/api/api_lib.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/api/api_lib.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/api/api_msg.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/api/api_msg.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/api/api_msg.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/api/err.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/api/err.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/api/err.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/api/if_api.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/api/if_api.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/api/if_api.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/api/netbuf.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/api/netbuf.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/api/netbuf.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/api/netdb.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/api/netdb.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/api/netdb.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/api/netifapi.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/api/netifapi.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/api/netifapi.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/api/sockets.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/api/sockets.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/api/sockets.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/api/tcpip.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/api/tcpip.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/api/tcpip.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/altcp.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/core/altcp.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/altcp.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/altcp_alloc.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/core/altcp_alloc.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/altcp_alloc.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/altcp_tcp.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/core/altcp_tcp.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/altcp_tcp.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/def.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/core/def.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/def.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/dns.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/core/dns.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/dns.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/inet_chksum.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/core/inet_chksum.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/inet_chksum.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/init.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/core/init.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/init.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ip.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/core/ip.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ip.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv4/acd.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/core/ipv4/acd.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv4/acd.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv4/autoip.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/core/ipv4/autoip.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv4/autoip.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv4/dhcp.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/core/ipv4/dhcp.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv4/dhcp.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv4/etharp.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/core/ipv4/etharp.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv4/etharp.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv4/icmp.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/core/ipv4/icmp.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv4/icmp.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv4/igmp.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/core/ipv4/igmp.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv4/igmp.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv4/ip4.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/core/ipv4/ip4.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv4/ip4.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv4/ip4_addr.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/core/ipv4/ip4_addr.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv4/ip4_addr.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv4/ip4_frag.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/core/ipv4/ip4_frag.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv4/ip4_frag.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv6/dhcp6.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/core/ipv6/dhcp6.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv6/dhcp6.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv6/ethip6.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/core/ipv6/ethip6.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv6/ethip6.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv6/icmp6.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/core/ipv6/icmp6.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv6/icmp6.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv6/inet6.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/core/ipv6/inet6.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv6/inet6.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv6/ip6.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/core/ipv6/ip6.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv6/ip6.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv6/ip6_addr.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/core/ipv6/ip6_addr.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv6/ip6_addr.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv6/ip6_frag.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/core/ipv6/ip6_frag.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv6/ip6_frag.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv6/mld6.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/core/ipv6/mld6.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv6/mld6.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv6/nd6.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/core/ipv6/nd6.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv6/nd6.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/mem.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/core/mem.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/mem.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/memp.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/core/memp.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/memp.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/memp_config_default.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/core/memp_config_default.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/memp_config_default.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/netif.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/core/netif.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/netif.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/pbuf.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/core/pbuf.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/pbuf.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/raw.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/core/raw.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/raw.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/stats.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/core/stats.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/stats.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/sys.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/core/sys.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/sys.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/tcp.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/core/tcp.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/tcp.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/tcp_in.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/core/tcp_in.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/tcp_in.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/tcp_out.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/core/tcp_out.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/tcp_out.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/timeouts.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/core/timeouts.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/timeouts.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/udp.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/core/udp.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/udp.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/bridgeif.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/netif/bridgeif.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/bridgeif.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/bridgeif_fdb.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/netif/bridgeif_fdb.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/bridgeif_fdb.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ethernet.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/netif/ethernet.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ethernet.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/lowpan6.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/netif/lowpan6.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/lowpan6.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/lowpan6_ble.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/netif/lowpan6_ble.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/lowpan6_ble.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/lowpan6_common.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/netif/lowpan6_common.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/lowpan6_common.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/auth.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/netif/ppp/auth.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/auth.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/ccp.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/netif/ppp/ccp.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/ccp.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/chap-md5.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/netif/ppp/chap-md5.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/chap-md5.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/chap-new.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/netif/ppp/chap-new.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/chap-new.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/chap_ms.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/netif/ppp/chap_ms.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/chap_ms.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/demand.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/netif/ppp/demand.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/demand.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/eap.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/netif/ppp/eap.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/eap.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/ecp.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/netif/ppp/ecp.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/ecp.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/eui64.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/netif/ppp/eui64.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/eui64.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/fsm.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/netif/ppp/fsm.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/fsm.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/ipcp.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/netif/ppp/ipcp.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/ipcp.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/ipv6cp.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/netif/ppp/ipv6cp.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/ipv6cp.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/lcp.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/netif/ppp/lcp.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/lcp.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/magic.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/netif/ppp/magic.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/magic.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/mppe.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/netif/ppp/mppe.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/mppe.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/multilink.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/netif/ppp/multilink.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/multilink.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/polarssl/arc4.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/netif/ppp/polarssl/arc4.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/polarssl/arc4.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/polarssl/des.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/netif/ppp/polarssl/des.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/polarssl/des.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/polarssl/md4.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/netif/ppp/polarssl/md4.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/polarssl/md4.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/polarssl/md5.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/netif/ppp/polarssl/md5.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/polarssl/md5.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/polarssl/sha1.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/netif/ppp/polarssl/sha1.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/polarssl/sha1.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/ppp.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/netif/ppp/ppp.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/ppp.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/pppapi.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/netif/ppp/pppapi.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/pppapi.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/pppcrypt.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/netif/ppp/pppcrypt.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/pppcrypt.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/pppoe.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/netif/ppp/pppoe.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/pppoe.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/pppol2tp.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/netif/ppp/pppol2tp.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/pppol2tp.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/pppos.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/netif/ppp/pppos.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/pppos.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/upap.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/netif/ppp/upap.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/upap.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/utils.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/netif/ppp/utils.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/utils.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/vj.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/netif/ppp/vj.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/vj.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/slipif.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/netif/slipif.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/slipif.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/zepif.c.o")"
"$CC" @"$RSP" -c "apps/common/net/lib/lwip_2_2_0/src/netif/zepif.c" -o "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/zepif.c.o"
mkdir -p "$(dirname "obj/lwip_2_2_0/version.z.o")"
"$CC" @"$RSP" -D__ASSEMBLY__ -c "apps/common/net/lib/lwip_2_2_0/version.z.S" -o "obj/lwip_2_2_0/version.z.o"

: > lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/apps/cdp/cdp_server.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/apps/ctp/ctp_client.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/apps/ctp/ctp_clinent.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/apps/ctp/ctp_server.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/apps/dhcp_srv/dhcp_srv.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/apps/ntp/ntp.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/apps/ntp/time.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/apps/sock_api/sock_api.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/api/api_lib.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/api/api_msg.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/api/err.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/api/if_api.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/api/netbuf.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/api/netdb.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/api/netifapi.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/api/sockets.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/api/tcpip.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/altcp.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/altcp_alloc.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/altcp_tcp.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/def.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/dns.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/inet_chksum.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/init.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ip.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv4/acd.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv4/autoip.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv4/dhcp.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv4/etharp.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv4/icmp.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv4/igmp.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv4/ip4.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv4/ip4_addr.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv4/ip4_frag.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv6/dhcp6.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv6/ethip6.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv6/icmp6.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv6/inet6.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv6/ip6.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv6/ip6_addr.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv6/ip6_frag.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv6/mld6.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/ipv6/nd6.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/mem.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/memp.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/memp_config_default.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/netif.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/pbuf.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/raw.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/stats.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/sys.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/tcp.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/tcp_in.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/tcp_out.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/timeouts.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/core/udp.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/bridgeif.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/bridgeif_fdb.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ethernet.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/lowpan6.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/lowpan6_ble.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/lowpan6_common.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/auth.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/ccp.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/chap-md5.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/chap-new.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/chap_ms.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/demand.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/eap.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/ecp.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/eui64.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/fsm.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/ipcp.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/ipv6cp.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/lcp.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/magic.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/mppe.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/multilink.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/polarssl/arc4.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/polarssl/des.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/polarssl/md4.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/polarssl/md5.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/polarssl/sha1.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/ppp.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/pppapi.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/pppcrypt.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/pppoe.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/pppol2tp.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/pppos.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/upap.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/utils.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/ppp/vj.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/slipif.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/apps/common/net/lib/lwip_2_2_0/src/netif/zepif.c.o" >> lwip_2_2_0_objs.rsp
echo "obj/lwip_2_2_0/version.z.o" >> lwip_2_2_0_objs.rsp
rm -f "$LIB"
"$AR" -r -s "$LIB" @lwip_2_2_0_objs.rsp
rm -f lwip_2_2_0_objs.rsp
echo "Library rebuilt: $LIB"
