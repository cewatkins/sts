#!/bin/bash
# STS BBS Performance Test
# Tests concurrent connections and load handling

echo "=== STS BBS Performance Test ==="

# Start server
STS_BBS_SERVER=1 STS_BBS_PORT=9999 STS_DEFAULT_PROTOCOL=telnet ./src/sts-linux &
SERVER_PID=$!

sleep 3

echo "Testing concurrent connections..."
for i in {1..10}; do
    (echo "/WHOAMI" | nc -q 1 localhost 9999 > /dev/null) &
done

wait

echo "Testing sustained load..."
timeout 30 bash -c '
while true; do
    echo "/TIME" | nc -q 1 localhost 9999 > /dev/null
    sleep 0.1
done
' &

LOAD_PID=$!
sleep 10
kill $LOAD_PID 2>/dev/null

# Cleanup
kill $SERVER_PID 2>/dev/null
wait $SERVER_PID 2>/dev/null

echo "=== Performance Test Complete ==="