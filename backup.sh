#!/bin/bash
# STS BBS Backup Script for Public Deployment
# Creates encrypted backups of user data and content

BACKUP_DIR="/var/backups/sts-bbs"
DATE=$(date +%Y%m%d_%H%M%S)
BACKUP_FILE="$BACKUP_DIR/sts-bbs_$DATE.tar.gz"

# Create backup directory
mkdir -p $BACKUP_DIR

# Create backup
tar -czf $BACKUP_FILE \
    --exclude='*.log' \
    --exclude='*.tmp' \
    /home/oo/src/sts/toshok/users.txt \
    /var/sts-bbs/files/ \
    /var/sts-bbs/uploads/ \
    /var/log/sts-bbs/

# Encrypt backup (requires gpg)
if command -v gpg &> /dev/null; then
    gpg --encrypt --recipient admin@yourdomain.com $BACKUP_FILE
    rm $BACKUP_FILE
    BACKUP_FILE="$BACKUP_FILE.gpg"
fi

# Upload to remote storage (example with rclone)
if command -v rclone &> /dev/null; then
    rclone copy $BACKUP_FILE remote:backups/
fi

# Cleanup old backups (keep last 7 days)
find $BACKUP_DIR -name "sts-bbs_*.tar.gz*" -mtime +7 -delete

echo "Backup completed: $BACKUP_FILE"

# Log backup
echo "$(date): Backup created - $BACKUP_FILE" >> /var/log/sts-bbs/backup.log