# Edit AMS in Prepare

This branch adds an **Edit AMS** button next to **Project Filaments** in Bambu Studio 2.9.2.65. The button appears for Bambu printer presets.

1. Connect your printer in Studio. A fresh portable copy needs its own setup and Bambu networking plug-in.
2. In **Prepare**, click **Edit AMS**. Check the printer name and the last four characters of its ID. Choosing another printer changes Studio's active device.
3. Select the physical slot, for example **A3**. For an untagged spool, choose the filament and colour in the same editor used by Device. Confirming updates the printer's slot information. It does not move filament through the extruder.
4. Wait for the slot list to reflect the printer's report. Use **Close** to leave the plate alone, or **Sync project filaments** to open Studio's usual sync dialog.

Empty slots, RFID reads and slots in use are unavailable. Firmware printing restrictions and Bambu RFID rules still apply. External spools are outside this picker. If the printer or slot changes while you edit, reopen the slot and check its details before saving. A physical swap that the printer reports with identical details cannot be detected.

## Separate Windows build

Start from this branch and use the upstream Windows x64 build instructions with the matching release dependencies. Set a separate CMake install prefix. The Windows option `PREPARE_AMS_STANDALONE` defaults to ON. It gives the window a **[Prepare AMS]** label, uses a separate app name and skips importing existing file associations at first launch.

Create an empty `configuration` directory beside `bambu-studio.exe` before launching for portable storage. Keep the program, DLLs and resources together in a writable folder. Avoid copying login tokens or printer access codes. Leave file associations unchecked to keep your existing defaults. The networking plug-in is supplied separately by Bambu.

## Verification

From a Visual Studio x64 developer prompt at the repository root, run the offline tests with

```bat
cl /EHsc /std:c++17 /utf-8 /Fe:prepare_ams_tests.exe tests\prepare_ams_tests.cpp
prepare_ams_tests.exe
```

The same target is registered as `prepare_ams` in CTest when tests are enabled. The test fixture exercises printer and slot selection, readiness, stale data, empty and active slots, RFID reads, multiple units, external spools and malformed IDs. It does not use the network or send commands.

For a connected acceptance check on a test printer, compare the picker against Device, cancel an edit and confirm the slot is unchanged. Check a permitted edit on an untagged spool, wait for its updated colour and material, then verify that the plate stays unchanged until sync. Check the native RFID restrictions, a disconnected printer and switching between printers with the same slot labels.
