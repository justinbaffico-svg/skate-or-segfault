#!/bin/bash
# Serves the game on your Wi-Fi so a phone can open it. Close the window to stop.
cd "$(dirname "$0")/dist"; IP=$(ipconfig getifaddr en0 || ipconfig getifaddr en1)
echo; echo "  On your phone (same Wi-Fi), open:   http://$IP:8650"; echo; python3 -m http.server 8650 --bind 0.0.0.0
