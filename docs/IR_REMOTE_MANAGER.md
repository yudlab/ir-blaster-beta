# IR command recorder

The IR menu has three actions:

- Save IR Command: capture one remote-button press and save the raw waveform.
- Save Multiple Commands: capture a command, then choose Capture next command or Finish. Failed captures can be retried. Back or hold BOOT preserves completed captures and stops recording.
- Replay IR Commands: select an individual command or a sequence. A sequence transmits its commands in capture order, with a fixed 300 ms gap after each transmission. Back or hold BOOT stops the sequence between transmissions.

Controls: trackball UP/DOWN to navigate, RIGHT to select, LEFT to go back. BOOT double press selects, single press goes back, hold returns Home.

## SD storage

New files are automatically named without overwriting existing recordings:

    /IR/commands/Command_000001.ir
    /IR/commands/Sequence_000001/Command_000001.ir
    /IR/commands/Sequence_000001/Command_000002.ir

A sequence is recorded incrementally; already saved commands survive cancellation or power loss. Do not remove individual files from a sequence, because playback ends at the first missing numbered command. Replay lists 32 recordings per page. The existing IRBLASTER1 raw format is retained. Unknown protocols are saved as raw timing data; truncated captures are rejected. The original timing between separate button presses is not recorded. Local TX completion does not prove that the target appliance responded.

Legacy /codes, /IR/remotes, /IR/database, /IR/scripts and /IR/shortcuts.txt data are left untouched, but not indexed or replayed by the new menu. The old database, matching, shortcut, scripting and serial IR commands are removed. Serial navigation and LED commands remain.

## Wiring

See HARDWARE-PINOUT.md for the current pinout. IR TX and RX use native ESP32-S3 RMT GPIO1 and GPIO2, not the expansion board. Connect grounds; keep receiver output within 3.3V limits and use an appropriate transistor driver for the IR LED.

## Regression checks

Capture and replay one command; capture multiple commands and verify order; retry a truncated capture; cancel a pending capture and partial sequence; cancel replay between commands; test empty SD and pagination; verify old files remain intact. Build and test on the ESP32-S3 before relying on replay.
