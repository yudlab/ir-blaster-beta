# IR recorder and universal remote

Home > IR contains Copy IR, Run saved IR, Universal database, Run IR from SD folder.

- Copy IR: point the remote at the receiver and press a button. Raw waveform saved to /IR/commands/Command_000001.ir (next free name). Back cancels pending capture. Existing files are never overwritten.
- Run saved IR: browse /IR/commands, including subfolders. Select any recording to transmit once, then return to the same item for repeat.
- Universal database: copy the codes folder from https://github.com/probonopd/irdb onto the SD root. Browse manufacturer/device/CSV, select a named button. CSV header must be functionname,protocol,device,subdevice,function. Pages hold up to 32 entries; no recursive index. Unsupported protocols are labelled and never transmitted.
- Run IR from SD folder: browse from /, enter any directory, and select IRBLASTER1 recordings. SD Toolbox File Manager also runs IRBLASTER1 files or opens compatible IRDB CSV files directly.

Renaming or moving an IRBLASTER1 file does not change its waveform. File detection reads the magic header rather than relying on a name or extension, including extensionless files. Old sequence folders can be browsed and each renamed command played individually; automatic numbered sequence playback is no longer offered in the simplified menu. Existing files are untouched. Other .ir formats (e.g. Flipper) are not automatically converted.

Universal database supports NEC/NEC1/NEC2/NECx1/NECx2 (one full frame per selection), Sony12/15/20 (three frames), JVC, RC5 and RC6 mode 0, within parameter ranges. Unsupported variants are rejected, not guessed. Protocol encoding is based on the existing ESP32IRPulseKit API and IRDB parameter notation. Hardware timing/reception must be tested. Raw captures use 10us ticks and default 38kHz carrier, not measured carrier frequency.

Controls: UP/DOWN navigate; RIGHT select; LEFT back; BOOT/ball double press selects, single press goes back, hold returns Home. No automatic bulk transmission. Successful send indicates local TX success only, not appliance response.

IR RX/TX wiring unchanged (GPIO2/GPIO1). See HARDWARE-PINOUT.md.

## Replay reliability and alphabetical index

Recorded files retain the IRBLASTER1 format. Known protocol metadata is used to regenerate a clean frame, with inferred standard carrier and three frames for Sony SIRC. Unknown/unencodable signals use raw timing data. Legacy recordings can be replayed without rewriting them; trailing zero ticks are removed, invalid internal zero ticks are rejected for raw replay. Capture rejects overflow/truncation and skips short/repeat fragments. Native USB CDC logs protocol, bits, value, carrier, raw/decoded path and transmission failures. A demodulating receiver does not measure carrier; unknown protocols retain the stored carrier (default 38 kHz). Local transmission is not proof of appliance response. Universal remote first lists present initials A–Z and # for non-letter brands, then sorted brands with 32-item pagination and bounded memory.
