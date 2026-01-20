#!/bin/bash
# STS BBS Integration Test Suite
# Tests user authentication, file operations, and BBS functionality

echo "=== STS BBS Integration Test Suite ==="

# Start server in background
STS_BBS_SERVER=1 STS_BBS_PORT=9999 STS_DEFAULT_PROTOCOL=telnet ./src/sts-linux &
SERVER_PID=$!

sleep 3

echo "1. Testing user registration..."
echo "/REGISTER testuser testpass" | timeout 2 nc localhost 9999 > /dev/null
sleep 1
if [ -f users.txt ] && grep -q "testuser" users.txt; then
    echo "✓ User registration works"
else
    echo "✗ User registration failed"
fi

echo "2. Testing login..."
echo "/LOGIN testuser testpass" | timeout 2 nc localhost 9999 > /dev/null
sleep 1
echo "/WHOAMI" | timeout 2 nc localhost 9999 | grep -q "testuser"
if [ $? -eq 0 ]; then
    echo "✓ Login works"
else
    echo "✗ Login failed"
fi

echo "3. Testing file operations..."
echo "/FILES" | timeout 2 nc localhost 9999 | grep -q "readme.txt"
if [ $? -eq 0 ]; then
    echo "✓ File listing works"
else
    echo "✗ File listing failed"
fi

echo "4. Testing admin commands..."
echo "/LOGIN admin admin123" | timeout 2 nc localhost 9999 > /dev/null
sleep 1
echo "/STATS" | timeout 2 nc localhost 9999 | grep -q "System Statistics"
if [ $? -eq 0 ]; then
    echo "✓ Admin commands work"
else
    echo "✗ Admin commands failed"
fi

# Cleanup
kill $SERVER_PID 2>/dev/null
wait $SERVER_PID 2>/dev/null

echo "=== Test Suite Complete ==="