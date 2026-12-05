# Wi-Fi Explorer

Open Home > Wi-Fi Explorer. Choose ESP Hotspot or Connect to network **every time**. The previous successful mode is highlighted, never started automatically.

- Hotspot: join the ESP-Explorer-XXXX 2.4 GHz hotspot using the displayed random password. Open the displayed IP (normally http://192.168.4.1).
- Network: choose the saved SSID or Set up new network. For setup, join the temporary hotspot, visit its IP, log in, and enter the target network credentials in the browser. On success the ESP switches to station mode; reconnect your phone/computer to that network and use the IP shown on the ESP. Failed connections time out after 20 seconds and do not replace a previously working profile.
- For either mode, log in to the browser as admin with the password shown on the TFT. A fresh random session password is generated each time. Back or hold BOOT to leave; Wi-Fi and the server shut down.

The responsive web UI supports folder navigation, breadcrumbs, 40-entry pages, storage usage, downloads, multiple file uploads (sequential, with progress and drag-and-drop), rename, new folders and deletion. Directories must be empty to delete. Existing files are never overwritten by uploads or rename. Uploads are streamed to a temporary file and published only when complete; a stale temporary upload is discarded on the next upload.

The last successful mode and one saved SSID/password are stored in /WIFI.CFG on the SD card, with /WIFI.TMP and /WIFI.BAK used during replacement. These reserved paths and the upload staging file are blocked from the browser. Physical SD access (including local firmware file tools) can read or modify these credentials: they are not encrypted. Hotspot and browser passwords are session-only and not written to the card.

The server uses HTTP Basic authentication and mutation-specific request headers. HTTP is not encrypted, so use a private trusted LAN or the password-protected direct hotspot. Do not expose it via port forwarding. The browser interface is fully embedded in firmware; no CDN, internet service or extra SD web files are required. Use the IP manually; there is no captive portal or mDNS requirement.

Wi-Fi and HTTP processing are cooperative; transfers may temporarily block input while WebServer handles a request. File transfers are streamed rather than buffering the whole file. The SD format/remount and IR/USB menus are inaccessible during an active Explorer session. Back returns to the mode menu and stops the server; hold returns Home.

Hardware checks: both modes, saved credentials after reboot, invalid Wi-Fi password, session stop, no SD, file upload/download (including binary and large files), duplicate names, cancelled uploads, nonempty folder deletion, path traversal and access to reserved paths, navigation and Wi-Fi memory usage.
