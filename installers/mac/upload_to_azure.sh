#!/bin/bash

# Uploads the installer zip to Azure Storage
# Usage: ./upload_to_azure.sh <path_to_zip>

ZIP_FILE="$1"
STORAGE_ACCOUNT="nullinvea6mnr54in6es"
CONTAINER="downloads"

if [ -z "$ZIP_FILE" ]; then
    echo "Error: No zip file provided."
    echo "Usage: ./upload_to_azure.sh <path_to_zip>"
    exit 1
fi

if [ ! -f "$ZIP_FILE" ]; then
    echo "Error: File not found: $ZIP_FILE"
    exit 1
fi

echo "----------------------------------------------------------------"
echo "Azure Upload"
echo "----------------------------------------------------------------"
echo "Target: $STORAGE_ACCOUNT/$CONTAINER"
echo "File:   $(basename "$ZIP_FILE")"
echo "----------------------------------------------------------------"

# Check if logged in
az account show > /dev/null 2>&1
if [ $? -ne 0 ]; then
    echo "Error: You are not logged into Azure CLI. Please run 'az login'."
    exit 1
fi

# Upload
echo "Uploading..."
az storage blob upload \
    --account-name "$STORAGE_ACCOUNT" \
    --container-name "$CONTAINER" \
    --file "$ZIP_FILE" \
    --name "$(basename "$ZIP_FILE")" \
    --overwrite \
    --auth-mode key

if [ $? -eq 0 ]; then
    echo "✅ Upload successful!"
    echo "URL: https://$STORAGE_ACCOUNT.blob.core.windows.net/$CONTAINER/$(basename "$ZIP_FILE")"
else
    echo "❌ Upload failed."
    exit 1
fi
