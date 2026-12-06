#!/bin/bash

# The user who typed "sudo" (2026-11-14): "bolprocessor" belongs to their group.
# These scripts used to assume the user "linuxlite" of Linux Lite.
REAL_USER="${SUDO_USER:-$(logname 2>/dev/null)}"
if [ -z "$REAL_USER" ] || [ "$REAL_USER" = "root" ]; then
   echo "Please run this script with 'sudo' from your own account, not as root" 1>&2
   exit 1
fi
USER_GROUP=$(id -gn "$REAL_USER")

# Define the directory path
TARGET_DIR_NAME="bolprocessor/php"
TARGET_DIR=""

# Extract the top-level directory (first component of TARGET_DIR_NAME)
TOP_LEVEL_DIR=$(echo "$TARGET_DIR_NAME" | cut -d'/' -f1)

# Function to find the top-level target directory
find_target_directory() {
    TARGET_DIR=$(find / -type d -name "$TOP_LEVEL_DIR" 2>/dev/null | head -n 1)
    if [ -z "$TARGET_DIR" ]; then
        echo "Error: $TOP_LEVEL_DIR not found in the system."
        exit 1
    fi
}

# Find the target directory 
find_target_directory

# Make sure that user 'daemon' belongs to the user's group
usermod -aG "$USER_GROUP" daemon

# Change ownership to 'daemon' and permissions to '775' recursively
echo "Changing owner/group to 'daemon:$USER_GROUP' and permissions to '775' for all files and directories in $TARGET_DIR..."

sudo chown -R daemon:"$USER_GROUP" "$TARGET_DIR"
sudo chmod -R 775 "$TARGET_DIR"

echo "Completed changing owner and permissions for all files and directories in $TARGET_DIR."

# 2026-11-22 Allow the watchdog (php/watchdog.sh), run by Apache's user 'daemon', to restart Apache if it crashed or is stuck.
# watchdog_allow.sh is one of the Linux scripts: next to this one, or in /home where they are copied.
for WATCHDOG_ALLOW in "$(dirname "$(readlink -f "$0")")/watchdog_allow.sh" /home/watchdog_allow.sh; do
    if [ -f "$WATCHDOG_ALLOW" ]; then
        bash "$WATCHDOG_ALLOW"
        break
    fi
done
