#!/bin/bash
# STS BBS Rapid Public Deployment Script
# Uses unlimited budget approach - cloud infrastructure, monitoring, security

echo "=== STS BBS Unlimited Budget Rapid Deployment ==="

# AWS Infrastructure Setup (example - adapt for your cloud provider)
echo "Setting up AWS infrastructure..."

# EC2 Instance
INSTANCE_ID=$(aws ec2 run-instances \
    --image-id ami-0abcdef1234567890 \
    --count 1 \
    --instance-type t3.medium \
    --key-name your-key-pair \
    --security-group-ids sg-12345678 \
    --subnet-id subnet-12345678 \
    --tag-specifications 'ResourceType=instance,Tags=[{Key=Name,Value=STS-BBS}]' \
    --query 'Instances[0].InstanceId' \
    --output text)

echo "Created EC2 instance: $INSTANCE_ID"

# Elastic IP
ALLOCATION_ID=$(aws ec2 allocate-address --query 'AllocationId' --output text)
ASSOCIATION_ID=$(aws ec2 associate-address --instance-id $INSTANCE_ID --allocation-id $ALLOCATION_ID --query 'AssociationId' --output text)
PUBLIC_IP=$(aws ec2 describe-addresses --allocation-ids $ALLOCATION_ID --query 'Addresses[0].PublicIp' --output text)

echo "Public IP allocated: $PUBLIC_IP"

# Security Group Rules
aws ec2 authorize-security-group-ingress --group-id sg-12345678 --protocol tcp --port 22 --cidr 0.0.0.0/0
aws ec2 authorize-security-group-ingress --group-id sg-12345678 --protocol tcp --port 80 --cidr 0.0.0.0/0
aws ec2 authorize-security-group-ingress --group-id sg-12345678 --protocol tcp --port 443 --cidr 0.0.0.0/0
aws ec2 authorize-security-group-ingress --group-id sg-12345678 --protocol tcp --port 8888 --cidr 0.0.0.0/0

# RDS Database (for future scaling)
DB_INSTANCE=$(aws rds create-db-instance \
    --db-instance-identifier sts-bbs-db \
    --db-instance-class db.t3.micro \
    --engine mysql \
    --master-username admin \
    --master-user-password $(openssl rand -base64 12) \
    --allocated-storage 20 \
    --query 'DBInstance.DBInstanceIdentifier' \
    --output text)

echo "Created RDS instance: $DB_INSTANCE"

# S3 Bucket for backups
BUCKET_NAME="sts-bbs-backups-$(date +%s)"
aws s3 mb s3://$BUCKET_NAME
aws s3api put-bucket-versioning --bucket $BUCKET_NAME --versioning-configuration Status=Enabled

echo "Created S3 bucket: $BUCKET_NAME"

# CloudWatch Monitoring
aws logs create-log-group --log-group-name sts-bbs-logs

# Output connection info
echo "=== Deployment Complete ==="
echo "Public IP: $PUBLIC_IP"
echo "SSH: ssh -i your-key.pem ubuntu@$PUBLIC_IP"
echo "BBS URL: telnet $PUBLIC_IP 8888"
echo "Next steps:"
echo "1. SSH to instance and run deployment scripts"
echo "2. Configure domain DNS to point to $PUBLIC_IP"
echo "3. Set up monitoring dashboards in CloudWatch"
echo "4. Configure auto-scaling group for high availability"