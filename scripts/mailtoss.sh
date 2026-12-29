#!/bin/bash

# Loopa igenom alla mappar i /home
for user_dir in /home/*; do
    # Kontrollera att det faktiskt är en mapp
    if [ -d "$user_dir" ]; then
        # Plocka ut själva användarnamnet (mappnamnet)
        username=$(basename "$user_dir")

        # Hoppa över systemmappen lost+found om den finns
        if [ "$username" = "lost+found" ]; then
            continue
        fi

        echo "Kör mailtoss för användare: $username"
        /usr/local/bin/mailtoss "$username"
    fi
done
