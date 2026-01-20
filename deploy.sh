#!/bin/bash
# STS BBS Deployment Script
# Sets up production environment and starts the service

echo "=== STS BBS Deployment ==="

# Create necessary directories
mkdir -p /var/sts-bbs/files
mkdir -p /var/sts-bbs/uploads
mkdir -p /var/log/sts-bbs

# Copy files
cp -r files/* /var/sts-bbs/files/ 2>/dev/null || true
cp -r uploads/* /var/sts-bbs/uploads/ 2>/dev/null || true

# Set permissions
chmod 755 /var/sts-bbs
chmod 644 /var/sts-bbs/files/*
chmod 755 /var/sts-bbs/uploads

# Create systemd service
cat > /etc/systemd/system/sts-bbs.service << EOF
[Unit]
Description=STS BBS Server
After=network.target

[Service]
Type=simple
User=sts-bbs
WorkingDirectory=/home/oo/src/sts/toshok
Environment=STS_BBS_SERVER=1
Environment=STS_BBS_PORT=8888
Environment=STS_DEFAULT_PROTOCOL=telnet
ExecStart=/home/oo/src/sts/toshok/src/sts-linux
Restart=always
RestartSec=5

[Install]
WantedBy=multi-user.target
EOF

# Reload systemd
systemctl daemon-reload

echo "Deployment complete. Run 'systemctl start sts-bbs' to start the service."