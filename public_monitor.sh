#!/bin/bash
# STS BBS Public Monitoring Script
# Monitors uptime, connections, and security for public deployment

LOGFILE="/var/log/sts-bbs/monitor.log"
ALERT_EMAIL="admin@yourdomain.com"

log() {
    echo "$(date): $1" >> $LOGFILE
}

alert() {
    echo "STS BBS Alert: $1" | mail -s "STS BBS Alert" $ALERT_EMAIL
    log "ALERT: $1"
}

# Check service status
if ! pgrep -f "sts-linux" > /dev/null; then
    alert "BBS service is down!"
    systemctl restart sts-bbs
    log "Attempted service restart"
fi

# Check port accessibility
if ! nc -z localhost 8888 2>/dev/null; then
    alert "BBS port 8888 not responding!"
fi

# Check disk space
DISK_USAGE=$(df / | tail -1 | awk '{print $5}' | sed 's/%//')
if [ $DISK_USAGE -gt 90 ]; then
    alert "Disk usage is ${DISK_USAGE}% - clean up needed"
fi

# Check connection count (basic)
CONNECTIONS=$(netstat -tln | grep :8888 | wc -l)
if [ $CONNECTIONS -gt 100 ]; then
    log "High connection count: $CONNECTIONS"
fi

# Check for suspicious activity
if [ -f /var/log/sts-bbs/access.log ]; then
    SUSPICIOUS=$(tail -1000 /var/log/sts-bbs/access.log | grep -c "failed\|error\|attack")
    if [ $SUSPICIOUS -gt 10 ]; then
        alert "High error rate detected: $SUSPICIOUS errors in last 1000 requests"
    fi
fi

log "Monitoring check completed"