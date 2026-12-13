# VaultScript - Fallout 2 Dialogue & Scripting Toolkit

<img width="1344" height="756" alt="Gemini_Generated_Image_qgv6gaqgv6gaqgv6" src="https://github.com/user-attachments/assets/05782887-6e65-46a7-8a8f-a74fb1bfbe08" />

VaultScript is a Windows desktop editor for Fallout 2 dialogue trees. It exports Fallout 2
`.ssl` dialogue scripts and it loads plugins. It is written in C++20 with Qt 6.

The program was called "Fallout 2 Dialogue Editor" before this release.

## Features

- Node-based dialogue graph. Drag nodes to move them. Drag from a node's output port to another node to make a link.
- Each node has a speaker, dialogue text and comments.
- Player options on each node. An option links to another node, starts combat, or ends the dialogue.
- Options appear as edges in the graph and as choices in the preview.
- Dialogue preview with restart and debug trace.
- Validation of empty text, missing links, unreachable nodes and bad option targets.
- Save and load projects as `.f2dialogue` JSON files.
- Import from Fan Made Fallout Dialogue Tool `.fmf` files, including `define_skill_check` blocks and float nodes.
- Export to Fallout 2 `.msg` text files.
- Export to Fallout 2 `.ssl` dialogue scripts.
- Separate dialogue generator application: write a new dialogue from a short brief, with built-in templates or with an AI model, then save it as a project.
- Plugins with API version 2 in seven categories: dialogue transformer, importer, exporter, validator, workflow, generator and editor command.
- A checked dialogue document API for plugins: nodes, options, links, entry node, metadata, with a transaction and rollback for every change.
- Old version 1 plugins still load through a legacy adapter.
- Plugin creation tool that writes a ready-to-build project for each category.
- Example plugins: graph beautifier, statistics, validator, batch text transformer and JSON importer/exporter.
- Plugin API reference in HTML and CSS: `docs/plugin-api.html`, plus the legacy page `docs/plugin-api-legacy.html`.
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
vaultscript-build.bat
```

Or run CMake by hand:

```
cmake -G "MinGW Makefiles" -S . -B build -DCMAKE_PREFIX_PATH=C:/Qt/6.12.0/mingw_64
cmake --build build
```

## Run

```
vaultscript-run.bat
```

Or start `build\vaultscript.exe`.

The dialogue generator is a second program: start `build\vaultscript-generator.exe`, or use
**Tools > Dialogue Generator...** in the editor. The generator writes text with no extra
software. To write the text with an AI model, install Ollama (see below), or use another
OpenAI-compatible AI service.

## Build the installer

```
vaultscript-installer.bat
```

The setup program is written to:

```
build\VaultScript-1.1.0-win64.exe
```

The setup program installs the app and the two tools with the Qt runtime, adds Start Menu shortcuts and includes an uninstaller.

## Use

- **File > Open**: open a `.f2dialogue` project.
- **File > Import Fan Made Fallout (.fmf)**: import an FMF dialogue script. Skill checks and float nodes are read too. A player option that uses `linkflags skill_check` keeps the check name as its target, and the `.ssl` export writes the check procedure.
- **File > Export > Fallout 2 .msg**: write the message text as `{id}{audio}{text}` lines.
- **File > Export > Fallout 2 .ssl**: write a dialogue script from the `basic_dialogue.ssl` template of the FMF Dialogue Tool. Node text becomes `Reply(id)`, options become `GOption`, `NOption` or `BOption`, `Node998` is combat and `Node999` ends the dialogue. A float node becomes a procedure with `floater_rand(first,last)`. A skill check becomes a procedure with `roll_vs_skill`, and the skill number uses the names from `conditions.ini` of the FMF tool (for example 15 is `SKILL_CONVERSANT`).
- **File > Export > SSL Headers Folder**: choose the folder that holds `define.h` and `command.h`. The `.ssl` export writes it into the `#include` lines. The default is `..\headers`, which is correct when the script is compiled in the game's `scripts` folder.

Give the `.msg` and `.ssl` files the same base name. Compile the `.ssl` file with the Fallout 2 script compiler.

Each player option has a reaction: **Good**, **Neutral** or **Bad**. The `.ssl` export writes `GOption`, `NOption` or `BOption` from it.

### FMF import notes

The importer follows the grammar in `fmf.pas` from the Fan Made Fallout Dialogue Tool.

- `Node` names become node IDs.
- `NPCText` becomes the dialogue text.
- `NPCName` becomes the speaker.
- `notes` becomes comments.
- `linkto "done"` ends the dialogue.
- `linkto "combat"` starts combat.

The `Reaction` value sets the reaction of the player option: `REACTION_GOOD` is **Good**, `REACTION_BAD` is **Bad** and `REACTION_NEUTRAL` is **Neutral**. The `.ssl` export writes `GOption`, `BOption` or `NOption` from it.

INT, gender and condition checks are copied into the node comments, because the editor does not have fields for them.

## Dialogue generator application

The generator is a separate application, `vaultscript-generator.exe`. Start it from
**Tools > Dialogue Generator...** in the editor, or start it on its own. It keeps running
when you close the editor, and it writes a `.f2dialogue` file that the editor opens.

The generator needs no AI service and no network connection. With the AI check box empty
it uses built-in templates. To write the text with an AI model, install Ollama (see
**Use local Ollama**), or use another OpenAI-compatible service.

Fill in the NPC name, the topic and the tone. You can also set the place, the language,
the node count, the number of player options and one fight option.

Press **Generate**. The tool makes a small dialogue with a start node, a details node,
an accept node and a refuse node, then shows the text for review. Press **Save Project...**
to write a `.f2dialogue` file. Open that file in the editor to change the nodes, their
options and their links.

### Use an AI service

This part is optional. The tool uses its built-in templates when the AI check box is empty.
For longer and more varied text, use a local model with Ollama (below), or another
OpenAI-compatible service: tick **Use an AI service** and fill in:

- **API URL**: the root of an OpenAI-compatible API, for example `https://api.openai.com/v1`.
  The wizard adds `/chat/completions`.
- **Model**: the model name of your provider.
- **API key**: your key.

The key is kept in memory only and is not saved to disk. Set the `F2_AI_API_KEY`
environment variable to fill the key field at start. The URL and the model name are saved
in the user settings.

To use BytePlus ModelArk, set the API URL to the ModelArk base URL and use the model
endpoint ID as the model name. Other OpenAI-compatible services work the same way.

### Use local Ollama

Ollama runs a model on your own computer, so there is no key and no cost.

You must install Ollama first. Get it from https://ollama.com and start it. Without
Ollama, or another AI service, the generator writes the dialogue with its built-in
templates.

1. Install Ollama and run `ollama serve` in a terminal.
2. Pull a model, for example `ollama pull qwen2.5:7b`.
3. In the tool, press **Use Ollama (local)**. The URL becomes
   `http://localhost:11434/v1` and the API key stays empty.
4. The tool asks the server for its models and fills the model name. Change it
   when the server has more than one model.

A local model can be slow on a CPU, so the tool waits up to 300 seconds for an answer.

If the reply is not valid JSON, the wizard says so and writes nothing. You can press
Generate again, or clear the AI check box and use the templates.

## Plugins

A plugin is a Windows DLL. Version 2 plugins work in seven categories: dialogue transformer,
importer, exporter, validator, workflow, generator and editor command. A transformer changes
the dialogue, an importer reads a file, a validator reports problems, and an editor command adds
a command to the plugin dialog.

The editor loads every plugin in these folders:

- `dialogue-plugins` next to the exe (installed in `C:\Program Files\VaultScript\dialogue-plugins`)
- `dialogue-plugins` one level above the exe
- `dialogue-plugins` in your user app data folder

Use **Tools > Manage Plugins...** to see the plugins, filter by category, read the version,
the author and the description, enable or disable a plugin, reload the folder and run a plugin.
The **Tools > Plugins** menu lists the enabled transformers and workflows.

Every plugin gets a checked document: a node target must exist, both ends of a link must exist,
and every index is in range. A plugin run has a transaction. A failed run, or a run that adds a
validation problem, is rolled back, so the project stays as it was.

Old version 1 plugins keep loading through a legacy adapter. They can change text only.

The example plugins are `beautifier` (graph layout), `statistics` (report), `dialogue_validator`
(checks), `batch_text` (text), `json_io` (JSON import and export) and the old `tidy_text`.
They are built with the app.

### Create a plugin

Run **Tools > Create Plugin...**, or start `vaultscript-plugin-wizard.exe`. Pick a category,
then the tool asks for the name, ID, author and description and writes a project with:

- `f2_plugin_api.h` - the version 2 API header
- `plugin.cpp` - a class for the category, with example work
- `CMakeLists.txt` and `build.bat` - the build
- `README.md`

Run `build.bat`, then copy the DLL into the `dialogue-plugins` folder and press
**Tools > Manage Plugins... > Reload**. Qt is not needed to build a plugin.

### Plugin API

The API reference is [docs/plugin-api.html](docs/plugin-api.html). Open it in a browser. It
documents the seven categories, the interfaces, the dialogue document API, the transactions,
the plugin manager, the build steps and the error messages. The old version 1 API is in
[docs/plugin-api-legacy.html](docs/plugin-api-legacy.html).

`plugin/f2_plugin_api.h` holds the version 2 API. A plugin exports three C functions:
`f2_plugin_api_version`, `f2_plugin_create` and `f2_plugin_destroy`. The created object
implements one or more interfaces, such as `IDialogueTransformer` or `IDialogueValidator`.
The editor finds the interfaces with `dynamic_cast` and gives the plugin a
`DialogueDocument`.

Version 1 plugins use `plugin/f2_plugin.h` with the five `f2_plugin_*` functions. The editor
still loads them through the legacy adapter.

## Project format

A `.f2dialogue` file is JSON. It holds the nodes, their player options and the links between nodes. Links made by hand in the graph are stored apart from the option links.

## Roadmap

This is the TODO list for the next releases. The order is a plan, not a promise. Work that
is already done is in [CHANGELOG.md](CHANGELOG.md).

### Editor

- [ ] **Undo and redo.** The editor has no undo stack. A plugin run has its own transaction
  and rollback, but a hand edit cannot be undone.
- [ ] **Fields for the FMF condition checks.** INT, gender and condition checks are copied
  into the node comments now. Add fields for them, and write them in the `.ssl` export.
- [ ] **A skill check and float node window.** The `.fmf` import reads `define_skill_check`
  and `Floatnode`, and the `.ssl` export writes them, but no window shows or changes them.
- [ ] **Script integration in the window.** `scripts/script_integrator.cpp` can compile a
  script and list missing references, but no menu calls it yet.
- [ ] **Find and replace** in dialogue text, speaker names and option text.

### File formats

- [ ] **Fallout 2 `.msg` binary files.** The `.msg` export writes plain text lines now. Add
  the binary read and write; `fallout2/fallout2_compat.cpp` marks this part as TODO.
- [ ] **`.fmf` export.** The `.fmf` import works. There is no export to FMF.

### Plugins

- [ ] **Custom graph node types.** Let a plugin add a node kind with its own fields and its
  own `.ssl` output. A plugin could then extend the dialogue logic, not only the text.
- [ ] **Plugin API version 3 with a C interface and opaque handles.** This would let a
  plugin from another compiler load. Section 19 of
  [docs/plugin-api.html](docs/plugin-api.html) gives the reason. Do not start this before
  version 2 is stable.
- [ ] **A GUI check for the plugin dialog** with Qt Test: enable, disable, reload, run, and
  the rollback message.

### Build and release

- [ ] **Continuous integration.** Build the app and run the headless checks on every push.
- [ ] **Code signing** for the app and the installer.

### Idea, not planned

- [ ] Import from other Fallout 2 dialogue tools.
- [ ] A `dialogue-plugins` folder browser in the app, which copies a DLL from a zip file.
