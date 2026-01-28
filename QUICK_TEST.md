# Quick Test Guide - STS BBS Server

## 1-Minute Server Test

```bash
cd /home/oo/src/sts/src

# Start server in background
./sts-linux &

# Give it 2 seconds to start
sleep 2

# Test basic commands
echo -e "/HELP\n/QUIT" | nc localhost 8888

# Clean up
pkill sts-linux
```

## 5-Minute Full Test

```bash
cd /home/oo/src/sts/src

# Start server
./sts-linux &
PID=$!
sleep 2

# Send all commands via telnet
(
  echo "/HELP"
  sleep 0.2
  echo "/REGISTER testuser testpass123"
  sleep 0.2
  echo "/LOGIN testuser testpass123"
  sleep 0.2
  echo "/WHOAMI"
  sleep 0.2
  echo "/STATUS"
  sleep 0.2
  echo "/STATS"
  sleep 0.2
  echo "/WHO"
  sleep 0.2
  echo "/QUIT"
) | nc localhost 8888

# Stop server
kill $PID 2>/dev/null
wait $PID 2>/dev/null
```

## Security Validation Tests

### Test 1: Input Validation (Max Length)
```bash
# Command input validation - test with >1000 chars should fail
./sts-linux &
sleep 2
python3 << 'EOF'
import socket
sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
sock.connect(('localhost', 8888))
sock.send(b'/LOGIN ' + b'a' * 2000 + b'\n')
response = sock.recv(1024)
print(response)
sock.close()
EOF
pkill sts-linux
```

### Test 2: Username Validation (Alphanumeric Only)
```bash
# Invalid username with special chars
./sts-linux &
sleep 2
echo "/REGISTER user@#$ pass123" | nc localhost 8888
pkill sts-linux
```

### Test 3: Path Traversal Protection
```bash
# Try to download with .. in filename
./sts-linux &
sleep 2
echo "/DOWNLOAD ../../../etc/passwd" | nc localhost 8888
pkill sts-linux
```

### Test 4: Login Rate Limiting (5 attempts / 5 min window)
```bash
# Attempt 6 logins rapidly - 6th should be rejected
./sts-linux &
sleep 2
for i in {1..6}; do
  echo "/LOGIN baduser wrongpass"
done | nc localhost 8888
pkill sts-linux
```

## Expected Results

| Test | Expected Behavior |
|------|-------------------|
| `/HELP` | Show command list |
| `/REGISTER alice alicepass` | User created |
| `/LOGIN alice alicepass` | User authenticated |
| `/WHOAMI` | Show "Welcome back, alice! (Level 1)" |
| `/REGISTER user@#$` | Reject: "invalid alphanumeric" |
| `/DOWNLOAD ../../../etc/passwd` | Reject: "Invalid filename" |
| 6th login attempt | Reject: "Too many login attempts" |
| File >1MB | Reject: "File too large (max 1MB)" |

## Load Test (Multiple Connections)

```bash
./sts-linux &
sleep 2

# Connect 10 simultaneous telnet sessions
for i in {1..10}; do
  (
    echo "/REGISTER user$i pass$i"
    sleep 0.5
    echo "/LOGIN user$i pass$i"
    sleep 0.5
    echo "/WHOAMI"
    sleep 0.5
    echo "/QUIT"
  ) | nc localhost 8888 &
done

wait
pkill sts-linux
```

## Mode Tests

### Server Mode (Default)
```bash
cd /home/oo/src/sts/src
./sts-linux
# Should output: [bbs-server] Listening on port 8888
```

### Server Mode (Explicit)
```bash
STS_BBS_SERVER=1 ./sts-linux
# Same as above
```

### Client Mode (To Remote Server)
```bash
STS_CLIENT=1 STS_PORT="telnet://example.com:9999" ./sts-linux
# Connects to example.com:9999 instead of listening
```

## Performance Baseline

- **Binary Size:** 85KB
- **Startup:** <100ms to listening
- **Max Connections:** 64 simultaneous
- **Command Latency:** <10ms per command
- **Memory Per Connection:** ~1KB
- **File Transfer:** 1MB limit, streaming via chunks

## Troubleshooting

| Issue | Solution |
|-------|----------|
| "Address already in use" | Wait 60s or use packet: `lsof -i :8888` |
| No response to `/HELP` | Check server started: `ps aux \| grep sts-linux` |
| Connection refused | Ensure `nc` is installed: `which nc` |
| Login fails | Verify username/password (case-sensitive) |
| Garbled output | Check terminal encoding: `echo $LANG` |
