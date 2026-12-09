# Wi-Fi Explorer

Open Home > Wi-Fi Explorer. Choose ESP Hotspot or Connect to network every time. The last successful mode is highlighted; Wi-Fi is never started automatically.

- ESP Hotspot: join ESP-Explorer-XXXX (2.4 GHz) with the displayed password. The first use generates a random password and saves it on SD; subsequent sessions and reboots reuse it. Open the displayed IP (normally http://192.168.4.1), login admin with that password.
- Connect to network: select any saved SSID (up to 32), or Set up / update network. The last successfully connected SSID is highlighted. Saved networks reconnect using their stored credentials. New setup uses the same persistent ESP hotspot password. Visit the displayed IP, log in, and enter the desired 2.4 GHz SSID/password in the browser. On success, reconnect your phone/computer to that network and use the IP and new browser login password shown on the ESP.
- Entering an already saved SSID updates its password only after successful connection. Failed connections time out after 20 seconds and leave working saved credentials unchanged. If the 32-profile limit is reached, existing entries may be updated. To clear the list, stop Wi-Fi Explorer and remove the reserved credential files from the SD card (this also resets the hotspot password).
- LAN browser login: admin with a fresh random password displayed for that LAN session; independent of the saved network password and persistent hotspot password. Back or hold BOOT stops Wi-Fi and the server.

## SD settings

The existing /WIFI.CFG is migrated from WIFI1 (one network) to WIFI2 automatically on the next successful save, retaining the existing network. The original firmware did not save hotspot passwords, so the first upgraded hotspot session generates a new one. WIFI2 uses bounded newline-separated fields: version, last mode, hotspot password, last successful SSID, profile count, then SSID/password pairs. Empty password lines represent open networks. Settings use /WIFI.TMP and /WIFI.BAK during replacement; valid backups are recovered when necessary. Unrecoverable settings are not silently overwritten; restore a valid backup or remove invalid settings manually. If SD saving fails, the screen warns that settings were not saved. Passwords are plaintext on SD; protect physical access. The browser blocks /WIFI.CFG, /WIFI.TMP, /WIFI.BAK and upload staging files from listing/download/upload/rename/delete. No passwords logged in serial.

The responsive web UI supports folder navigation, breadcrumbs, 40-entry pages, storage usage, downloads, sequential multiple uploads, rename, new folders and deletion. Directories must be empty to delete. Existing files are never overwritten by uploads or rename. Uploads stream to a temporary file and publish only when complete.

The server uses HTTP Basic authentication and mutation-specific request headers. HTTP is not encrypted: use private trusted LAN or the password-protected direct hotspot. Never port-forward it. The browser interface is embedded in firmware; no CDN, internet service or extra SD web files required.

Wi-Fi/HTTP processing is cooperative; transfers can temporarily block input. SD formatting/remount and other features are inaccessible during an active Explorer session. Devices/BTS7960 Wi-Fi configuration is separate and unchanged.

## Hardware checks

First hotspot session, repeat hotspot session after power cycle, existing WIFI1 migration, add two different networks, select either saved profile, change a password successfully, failed password leaves profile intact, SD save failure, corrupt primary/valid backup, reserved web paths, file transfers and session stop.
