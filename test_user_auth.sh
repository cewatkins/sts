#!/bin/bash
echo "Testing user authentication commands..."
sleep 2

# Send commands to telnet
exec 3<>/dev/tcp/localhost/2323

# Send commands with delays
echo "/REGISTER testuser testpass" >&3
sleep 1
echo "/WHOAMI" >&3
sleep 1
echo "/USERS" >&3
sleep 1
echo "/LOGIN testuser testpass" >&3
sleep 1
echo "/WHOAMI" >&3
sleep 1
echo "/USERS" >&3
sleep 1
echo "/LOGOUT" >&3
sleep 1
echo "/WHOAMI" >&3
sleep 1
echo "/QUIT" >&3

# Read responses
timeout 10 cat <&3

exec 3>&-
