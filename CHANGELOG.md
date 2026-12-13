# Changelog

All notable changes to this project are in this file.

## [1.0.0] - 2026-12-13

### Added

- Dialogue graph editor with draggable nodes and links.
- Node properties: speaker, dialogue text and comments.
- Player options on each node. An option links to another node, starts combat, or ends the dialogue.
- Option links are drawn as edges in the graph and are used in the preview.
- Dialogue preview with restart and debug trace.
- Validation panel for empty fields, missing links, unreachable nodes and bad option targets.
- Save and load of `.f2dialogue` JSON projects.
- Import from Fan Made Fallout Dialogue Tool `.fmf` files. ANSI, UTF-16LE and UTF-16BE files are read.
- Export to Fallout 2 `.msg` files in `{id}{audio}{text}` format.
- Export to Fallout 2 `.ssl` dialogue scripts with `gsay_reply`, `gsay_option`, `Node998` and `Node999`.
- Windows installer build with CPack and NSIS. The setup program installs the Qt runtime, adds a Start Menu shortcut and includes an uninstaller.

### Notes

- INT, gender, reaction and condition checks from FMF files are copied into node comments. The editor does not model them.
- The `.msg` and `.ssl` export uses one message ID list. Use the same base name for both files.
