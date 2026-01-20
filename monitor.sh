#!/bin/bash
# STS BBS Monitoring Script
# Checks service health and logs

echo "=== STS BBS Health Check ==="

# Check if service is running
if pgrep -f "sts-linux" > /dev/null; then
    echo "✓ BBS service is running"
else
    echo "✗ BBS service is not running"
    exit 1
fi

# Check port
if nc -z localhost 8888 2>/dev/null; then
    echo "✓ BBS port 8888 is open"
else
    echo "✗ BBS port 8888 is not accessible"
fi

# Check file permissions
if [ -r users.txt ] && [ -w users.txt ]; then
    echo "✓ User database is accessible"
else
    echo "✗ User database permissions issue"
fi

# Check log files
if [ -d logs ] && [ -w logs ]; then
    echo "✓ Log directory is writable"
else
    echo "✗ Log directory issue"
fi

# Connection test
echo "/PING" | nc -q 1 localhost 8888 | grep -q "Pong"
if [ $? -eq 0 ]; then
    echo "✓ BBS responds to ping"
else
    echo "✗ BBS ping failed"
fi

echo "=== Health Check Complete ==="