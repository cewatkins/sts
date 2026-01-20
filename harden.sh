#!/bin/bash
# STS BBS Security Hardening Script
# Prepares system for public internet exposure

echo "=== STS BBS Security Hardening ==="

# Update system
echo "Updating system packages..."
apt update && apt upgrade -y

# Install security tools
echo "Installing security tools..."
apt install -y fail2ban ufw iptables-persistent

# Configure firewall
echo "Configuring firewall..."
ufw default deny incoming
ufw default allow outgoing
ufw allow ssh
ufw allow 8888/tcp  # BBS port
ufw --force enable

# Configure fail2ban
echo "Configuring fail2ban..."
cat > /etc/fail2ban/jail.local << EOF
[sshd]
enabled = true
port = ssh
filter = sshd
logpath = /var/log/auth.log
maxretry = 3
bantime = 3600

[sts-bbs]
enabled = true
port = 8888
filter = sts-bbs
logpath = /var/log/sts-bbs/access.log
maxretry = 5
bantime = 86400
EOF

# Create fail2ban filter for BBS
cat > /etc/fail2ban/filter.d/sts-bbs.conf << EOF
[Definition]
failregex = ^.*Connection from <HOST>.*$
ignoreregex =
EOF

systemctl enable fail2ban
systemctl start fail2ban

# SSL/TLS setup (Let's Encrypt)
echo "Setting up SSL certificate..."
apt install -y certbot
# Note: Run 'certbot certonly --standalone -d yourdomain.com' manually

echo "Security hardening complete."
echo "Next steps:"
echo "1. Run: certbot certonly --standalone -d yourdomain.com"
echo "2. Configure SSL in protocol.c"
echo "3. Set up log rotation: logrotate /etc/logrotate.d/sts-bbs"
echo "4. Monitor with: journalctl -u sts-bbs -f"