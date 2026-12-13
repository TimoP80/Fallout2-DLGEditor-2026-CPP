# VaultScript - Fallout 2 Dialogue & Scripting Toolkit

<img width="1344" height="756" alt="Gemini_Generated_Image_qgv6gaqgv6gaqgv6" src="https://github.com/user-attachments/assets/05782887-6e65-46a7-8a8f-a74fb1bfbe08" />

A Windows desktop editor for Fallout 2 dialogue trees. It is written in C++20 with Qt 6.

## Features

- Node-based dialogue graph. Drag nodes to move them. Drag from a node's output port to another node to make a link.
- Each node has a speaker, dialogue text and comments.
- Player options on each node. An option links to another node, starts combat, or ends the dialogue.
- Options appear as edges in the graph and as choices in the preview.
- Dialogue preview with restart and debug trace.
- Validation of empty text, missing links, unreachable nodes and bad option targets.
- Save and load projects as `.f2dialogue` JSON files.
- Import from Fan Made Fallout Dialogue Tool `.fmf` files.
- Export to Fallout 2 `.msg` text files.
- Export to Fallout 2 `.ssl` dialogue scripts.
- Windows installer build with CPack and NSIS.

## Requirements

- Windows
- Qt 6, built with the MinGW kit. The scripts use `C:/Qt/6.12.0/mingw_64`.
- CMake 3.21 or newer
- The MinGW compiler from the Qt kit
- NSIS, only for the installer

## Build

Edit the Qt and MinGW paths in the scripts if your folders are different, then run:

```
fallout2-dialogue-editor-build.bat
```

Or run CMake by hand:

```
cmake -G "MinGW Makefiles" -S . -B build -DCMAKE_PREFIX_PATH=C:/Qt/6.12.0/mingw_64
cmake --build build
```

## Run

```
fallout2-dialogue-editor-run.bat
```

Or start `build\fallout2-dialogue-editor.exe`.

## Build the installer

```
fallout2-dialogue-editor-installer.bat
```

The setup program is written to:

```
build\Fallout2DialogueEditor-1.0.0-win64.exe
```

The setup program installs the app with the Qt runtime, adds a Start Menu shortcut and includes an uninstaller.

## Use

- **File > Open**: open a `.f2dialogue` project.
- **File > Import Fan Made Fallout (.fmf)**: import an FMF dialogue script.
- **File > Export > Fallout 2 .msg**: write the message text as `{id}{audio}{text}` lines.
- **File > Export > Fallout 2 .ssl**: write a dialogue script with `gsay_reply`, `gsay_option`, `Node998` (combat) and `Node999` (end dialogue).

Give the `.msg` and `.ssl` files the same base name. Compile the `.ssl` file with the Fallout 2 script compiler.

### FMF import notes

The importer follows the grammar in `fmf.pas` from the Fan Made Fallout Dialogue Tool.

- `Node` names become node IDs.
- `NPCText` becomes the dialogue text.
- `NPCName` becomes the speaker.
- `notes` becomes comments.
- `linkto "done"` ends the dialogue.
- `linkto "combat"` starts combat.

INT, gender, reaction and condition checks are copied into the node comments, because the editor does not have fields for them.

## Project format

A `.f2dialogue` file is JSON. It holds the nodes, their player options and the links between nodes. Links made by hand in the graph are stored apart from the option links.
