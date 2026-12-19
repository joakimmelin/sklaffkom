#!/bin/bash

# 1. Define the usernames to preserve
KEEP_USERS=("root" "username1" "username2")

# 2. Safety toggle: Set to "false" to actually delete users and groups
DRY_RUN="true"

# Ensure the script is run as root
if [[ $EUID -ne 0 ]]; then
   echo "Error: This script must be run as root (use sudo)." 
   exit 1
fi

# Build a list of all groups currently used by protected users so we never delete them
PROTECTED_GROUPS=()
for p_user in "${KEEP_USERS[@]}"; do
    if id "$p_user" &>/dev/null; then
        for grp in $(id -Gn "$p_user"); do
            PROTECTED_GROUPS+=("$grp")
        done
    fi
done

echo "Scanning for regular users (UID >= 1000)..."

# Loop through /etc/passwd ($1 = username, $3 = UID)
awk -F: '$3 >= 1000 && $1 != "nobody" {print $1}' /etc/passwd | while read -r user; do
    
    # Check if the current user is in the KEEP_USERS array
    keep=false
    for protected in "${KEEP_USERS[@]}"; do
        if [[ "$user" == "$protected" ]]; then
            keep=true
            break
        fi
    done

    if [[ "$keep" == true ]]; then
        echo "[KEEP] Skipping protected user: $user"
        continue
    fi

    # Capture all groups the user belongs to before deleting the user
    user_groups=$(id -Gn "$user" 2>/dev/null)

    if [[ "$DRY_RUN" == "true" ]]; then
        echo "[DRY RUN] Would delete user and home directory: $user"
    else
        echo "[DELETING] Removing user: $user"
        userdel -r "$user" 2>/dev/null
    fi

    # Process each group connected to the deleted user
    for grp in $user_groups; do
        # Skip if the group is used by a protected user
        is_protected_grp=false
        for p_grp in "${PROTECTED_GROUPS[@]}"; do
            if [[ "$grp" == "$p_grp" ]]; then
                is_protected_grp=true
                break
            fi
        done

        if [[ "$is_protected_grp" == true ]]; then
            echo "  -> [KEEP GROUP] '$grp' is used by a protected user."
            continue
        fi

        # Check GID to ensure we don't delete system groups (GID < 1000)
        gid=$(getent group "$grp" | cut -d: -f3)
        if [[ -n "$gid" && "$gid" -ge 1000 ]]; then
            if [[ "$DRY_RUN" == "true" ]]; then
                echo "  -> [DRY RUN] Would delete group: $grp (GID: $gid)"
            else
                # Only delete if the group still exists (userdel may have already removed the primary group)
                if getent group "$grp" &>/dev/null; then
                    echo "  -> [DELETING GROUP] Removing group: $grp (GID: $gid)"
                    groupdel "$grp" 2>/dev/null
                fi
            fi
        else
            echo "  -> [SKIP SYSTEM GROUP] '$grp' (GID: ${gid:-unknown}) is a system group."
        fi
    done
done

if [[ "$DRY_RUN" == "true" ]]; then
    echo "---"
    echo "Dry run complete. No users or groups were deleted."
    echo "Edit the script and set DRY_RUN=\"false\" to execute."
fi
