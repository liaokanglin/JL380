@echo off
setlocal
cd /d "%~dp0..\..\..\..\.."
set CC=C:\JL\pi32\bin\clang.exe
set CXX=C:\JL\pi32\bin\clang.exe
set AR=C:\JL\pi32\bin\pi32v2-lto-ar.exe
set LIB=cpu\br33\liba\lwip_2_2_0.a
set RSP=%~dp0lwip_2_2_0_flags_win.rsp

del /q "%LIB%" 2>nul

if not exist "cpu\br33\liba" mkdir "cpu\br33\liba"
if not exist "obj\lwip_2_2_0" mkdir "obj\lwip_2_2_0"
if not exist "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\apps\cdp" mkdir "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\apps\cdp"
if not exist "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\apps\ctp" mkdir "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\apps\ctp"
if not exist "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\apps\dhcp_srv" mkdir "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\apps\dhcp_srv"
if not exist "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\apps\ntp" mkdir "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\apps\ntp"
if not exist "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\apps\sock_api" mkdir "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\apps\sock_api"
if not exist "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\api" mkdir "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\api"
if not exist "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core" mkdir "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core"
if not exist "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\ipv4" mkdir "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\ipv4"
if not exist "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\ipv6" mkdir "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\ipv6"
if not exist "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif" mkdir "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif"
if not exist "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp" mkdir "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp"
if not exist "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\polarssl" mkdir "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\polarssl"

"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\apps\cdp\cdp_server.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\apps\cdp\cdp_server.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\apps\ctp\ctp_client.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\apps\ctp\ctp_client.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\apps\ctp\ctp_clinent.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\apps\ctp\ctp_clinent.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\apps\ctp\ctp_server.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\apps\ctp\ctp_server.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\apps\dhcp_srv\dhcp_srv.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\apps\dhcp_srv\dhcp_srv.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\apps\ntp\ntp.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\apps\ntp\ntp.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\apps\ntp\time.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\apps\ntp\time.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\apps\sock_api\sock_api.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\apps\sock_api\sock_api.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\api\api_lib.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\api\api_lib.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\api\api_msg.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\api\api_msg.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\api\err.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\api\err.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\api\if_api.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\api\if_api.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\api\netbuf.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\api\netbuf.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\api\netdb.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\api\netdb.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\api\netifapi.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\api\netifapi.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\api\sockets.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\api\sockets.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\api\tcpip.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\api\tcpip.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\core\altcp.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\altcp.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\core\altcp_alloc.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\altcp_alloc.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\core\altcp_tcp.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\altcp_tcp.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\core\def.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\def.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\core\dns.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\dns.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\core\inet_chksum.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\inet_chksum.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\core\init.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\init.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\core\ip.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\ip.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\core\ipv4\acd.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\ipv4\acd.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\core\ipv4\autoip.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\ipv4\autoip.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\core\ipv4\dhcp.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\ipv4\dhcp.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\core\ipv4\etharp.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\ipv4\etharp.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\core\ipv4\icmp.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\ipv4\icmp.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\core\ipv4\igmp.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\ipv4\igmp.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\core\ipv4\ip4.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\ipv4\ip4.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\core\ipv4\ip4_addr.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\ipv4\ip4_addr.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\core\ipv4\ip4_frag.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\ipv4\ip4_frag.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\core\ipv6\dhcp6.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\ipv6\dhcp6.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\core\ipv6\ethip6.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\ipv6\ethip6.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\core\ipv6\icmp6.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\ipv6\icmp6.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\core\ipv6\inet6.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\ipv6\inet6.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\core\ipv6\ip6.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\ipv6\ip6.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\core\ipv6\ip6_addr.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\ipv6\ip6_addr.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\core\ipv6\ip6_frag.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\ipv6\ip6_frag.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\core\ipv6\mld6.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\ipv6\mld6.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\core\ipv6\nd6.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\ipv6\nd6.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\core\mem.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\mem.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\core\memp.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\memp.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\core\memp_config_default.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\memp_config_default.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\core\netif.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\netif.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\core\pbuf.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\pbuf.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\core\raw.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\raw.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\core\stats.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\stats.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\core\sys.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\sys.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\core\tcp.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\tcp.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\core\tcp_in.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\tcp_in.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\core\tcp_out.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\tcp_out.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\core\timeouts.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\timeouts.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\core\udp.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\udp.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\netif\bridgeif.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\bridgeif.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\netif\bridgeif_fdb.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\bridgeif_fdb.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\netif\ethernet.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ethernet.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\netif\lowpan6.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\lowpan6.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\netif\lowpan6_ble.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\lowpan6_ble.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\netif\lowpan6_common.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\lowpan6_common.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\netif\ppp\auth.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\auth.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\netif\ppp\ccp.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\ccp.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\netif\ppp\chap-md5.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\chap-md5.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\netif\ppp\chap-new.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\chap-new.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\netif\ppp\chap_ms.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\chap_ms.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\netif\ppp\demand.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\demand.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\netif\ppp\eap.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\eap.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\netif\ppp\ecp.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\ecp.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\netif\ppp\eui64.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\eui64.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\netif\ppp\fsm.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\fsm.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\netif\ppp\ipcp.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\ipcp.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\netif\ppp\ipv6cp.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\ipv6cp.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\netif\ppp\lcp.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\lcp.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\netif\ppp\magic.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\magic.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\netif\ppp\mppe.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\mppe.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\netif\ppp\multilink.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\multilink.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\netif\ppp\polarssl\arc4.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\polarssl\arc4.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\netif\ppp\polarssl\des.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\polarssl\des.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\netif\ppp\polarssl\md4.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\polarssl\md4.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\netif\ppp\polarssl\md5.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\polarssl\md5.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\netif\ppp\polarssl\sha1.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\polarssl\sha1.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\netif\ppp\ppp.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\ppp.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\netif\ppp\pppapi.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\pppapi.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\netif\ppp\pppcrypt.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\pppcrypt.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\netif\ppp\pppoe.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\pppoe.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\netif\ppp\pppol2tp.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\pppol2tp.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\netif\ppp\pppos.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\pppos.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\netif\ppp\upap.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\upap.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\netif\ppp\utils.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\utils.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\netif\ppp\vj.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\vj.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\netif\slipif.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\slipif.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -c "apps\common\net\lib\lwip_2_2_0\src\netif\zepif.c" -o "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\zepif.c.o"
if errorlevel 1 goto :failed
"%CC%" @"%RSP%" -D__ASSEMBLY__ -c "apps\common\net\lib\lwip_2_2_0\version.z.S" -o "obj\lwip_2_2_0\version.z.o"
if errorlevel 1 goto :failed

"%AR%" -r "%LIB%" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\apps\cdp\cdp_server.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\apps\ctp\ctp_client.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\apps\ctp\ctp_clinent.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\apps\ctp\ctp_server.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\apps\dhcp_srv\dhcp_srv.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\apps\ntp\ntp.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\apps\ntp\time.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\apps\sock_api\sock_api.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\api\api_lib.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\api\api_msg.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\api\err.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\api\if_api.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\api\netbuf.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\api\netdb.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\api\netifapi.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\api\sockets.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\api\tcpip.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\altcp.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\altcp_alloc.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\altcp_tcp.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\def.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\dns.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\inet_chksum.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\init.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\ip.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\ipv4\acd.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\ipv4\autoip.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\ipv4\dhcp.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\ipv4\etharp.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\ipv4\icmp.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\ipv4\igmp.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\ipv4\ip4.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\ipv4\ip4_addr.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\ipv4\ip4_frag.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\ipv6\dhcp6.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\ipv6\ethip6.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\ipv6\icmp6.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\ipv6\inet6.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\ipv6\ip6.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\ipv6\ip6_addr.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\ipv6\ip6_frag.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\ipv6\mld6.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\ipv6\nd6.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\mem.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\memp.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\memp_config_default.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\netif.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\pbuf.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\raw.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\stats.c.o"
if errorlevel 1 goto :failed
"%AR%" -r "%LIB%" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\sys.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\tcp.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\tcp_in.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\tcp_out.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\timeouts.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\core\udp.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\bridgeif.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\bridgeif_fdb.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ethernet.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\lowpan6.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\lowpan6_ble.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\lowpan6_common.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\auth.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\ccp.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\chap-md5.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\chap-new.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\chap_ms.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\demand.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\eap.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\ecp.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\eui64.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\fsm.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\ipcp.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\ipv6cp.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\lcp.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\magic.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\mppe.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\multilink.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\polarssl\arc4.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\polarssl\des.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\polarssl\md4.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\polarssl\md5.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\polarssl\sha1.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\ppp.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\pppapi.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\pppcrypt.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\pppoe.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\pppol2tp.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\pppos.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\upap.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\utils.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\ppp\vj.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\slipif.c.o" "obj\lwip_2_2_0\apps\common\net\lib\lwip_2_2_0\src\netif\zepif.c.o" "obj\lwip_2_2_0\version.z.o"
if errorlevel 1 goto :failed
"%AR%" -s "%LIB%"
if errorlevel 1 goto :failed

echo Library rebuilt: "%LIB%"
exit /b 0
:failed
echo ERROR: library build failed.
exit /b 1
