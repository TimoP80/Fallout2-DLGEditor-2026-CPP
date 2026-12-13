# Changelog

All notable changes to this project are in this file.

## [Unreleased]

## [1.1.0] - 2026-12-13

### Added

- Separate dialogue generator application `vaultscript-generator.exe`. It writes a dialogue from a short brief, shows a preview, and saves it as a `.f2dialogue` project. The editor starts it with Tools > Dialogue Generator..., and it keeps running when the editor closes.
- The generator works offline with built-in templates, or with an OpenAI-compatible chat API. Set the API URL, the model and the key in the wizard. The key is kept in memory only.
- Local Ollama support. Press Use Ollama (local) in the generator to use `http://localhost:11434/v1` with no API key. The tool reads the model list from the server and fills the first model. A local request waits up to 300 seconds.
- The JSON reply parser fixes unknown option targets (they end the dialogue), adds a way to end to nodes without options, and rejects replies without JSON.
- Headless check `test-dialogue-generator` for the prompt, the templates, the reply parser and the model insert.
- GUI check `test-gui-generator` with Qt Test. It opens the generator, presses Generate with the templates, saves a project, opens the project in the editor and saves it again. It needs a desktop session: build it with `cmake --build build --target test-gui-generator` and run `build/test-gui-generator.exe`.
- `GeneratorWizard::saveProjectFile()` writes the project without a dialog, so a check can save a file.
- The generator widgets and the editor node list have object names, so a check can find them.
- Startup image `splash_screen.jpeg` from the project root. The editor shows it while the main window opens, for at least 1.5 seconds. A large image is shrunk to fit the screen.
- Plugin system. A plugin is a DLL that changes dialogue text, comments or player option text. Menu: Tools > Plugins.
- Plugin folders are searched next to the exe and in the user app data folder. Reload and open-folder actions are in the Tools menu.
- Example plugin `tidy_text` that removes repeated spaces. It is built with the app and installed into `dialogue-plugins`.
- Plugin creation tool `vaultscript-plugin-wizard.exe`. It writes a ready-to-build plugin project with the API header, a source file, CMake files, a build script and a README.
- Tools > Create Plugin... starts the plugin creation tool from the editor.
- Plugin API version 2 in `plugin/f2_plugin_api.h`. A plugin exports `f2_plugin_api_version`, `f2_plugin_create` and `f2_plugin_destroy`, and returns an object with one or more interfaces: `IDialogueTransformer`, `IDialogueImporter`, `IDialogueExporter`, `IDialogueValidator`, `IWorkflowPlugin`, `IGeneratorPlugin`, `IEditorCommandPlugin`. All of them derive from `IPlugin` with metadata: ID, name, author, version, description, category and capabilities.
- Public `DialogueDocument` interface with checked operations: read nodes, options and links; create, delete and duplicate nodes; change text, comments, positions and the title; add, replace, remove and move options; connect and disconnect nodes. A node target must exist or be a skill check name, so a plugin cannot make a broken reference.
- `DocumentTransaction` for plugin runs. The editor saves the document before a run, rolls back on a false result or on new validation problems, and counts the changed fields. This is the undo step for plugins, because the editor has no undo stack.
- Plugin manager rewrite: API version check, interface detection with `dynamic_cast`, category filter, enable and disable with settings, incompatibility list, commands of editor command plugins, and `F2_PLUGIN_DIR` for tests and development.
- Legacy adapter for API version 1 plugins. A `f2_plugin_*` DLL still loads as a text transformer and is marked `(legacy)`. Documented limits: text only, no nodes, no links, no other category.
- Tools > Manage Plugins... dialog with category filter, plugin details, enabled switch, run for every category (file and brief dialogs where needed), reload and clear marks for incompatible plugins.
- The plugin wizard writes a version 2 project for each of the seven categories, with the API header, a working example class, CMake, `build.bat` and a README.
- Example plugins: Dialogue Graph Beautifier, Dialogue Statistics, Dialogue Validator, Batch Text Transformer and JSON Dialogue (importer and exporter). They build with the app and install into `dialogue-plugins`.
- Headless check `test-plugin-api` for discovery, metadata, categories, the document operations, transaction rollback, the rollback on a new validation problem, the exception guard, value ownership, transformer, workflow, validator, JSON import and export, the legacy adapter and enable/disable.
- Plugin API documentation: `docs/plugin-api.html` for version 2 and `docs/plugin-api-legacy.html` for version 1, with `docs/plugin-api.css`.
- Every plugin call is guarded: `plugin/plugin_guard.h` catches an exception from a plugin, the editor reports it as an error, and the run is rolled back. The guard covers create, initialize, metadata, transform, workflow, validator, importer, exporter, generator, command and the command list.
- Documentation section "Compiler, runtime and memory rules" (section 19 of `docs/plugin-api.html`) and a comment in `plugin/f2_plugin_api.h`: compiler and C++ standard, runtime library, Debug and Release, memory ownership, allocation and deallocation, and exceptions. The section notes that a C interface with opaque handles is the possible version 3 step.
- Two headless checks: `test-plugin-manager` and `test-plugin-wizard` (build them with `cmake --build build --target <name>`). The wizard check writes one project per category under its own folder, so the seven generated projects can be built. Give the check an output folder, for example `build\test-plugin-wizard.exe D:\projects\wizard`. All seven generated projects build into DLLs with MinGW GCC 13.1 and CMake.
- Player options have a reaction: Good, Neutral or Bad. It is saved in the project file.
- File > Export > SSL Headers Folder sets the folder of `define.h` and `command.h` for the `.ssl` export. The value is saved in the user settings. The default is `..\headers`.
- Headless check `test-ssl-export` for the `.ssl` template, the headers folder, the message IDs and the option functions.
- The `.fmf` import reads `define_skill_check` blocks: the check name, the skill number, the difficulty modifier, and the success and failure nodes. The node keeps the checks, and the project file saves them.
- The `.fmf` import reads `Floatnode` sections: the name, the notes and the float lines. The project file saves them.
- A player option that uses `linkflags skill_check` keeps the check name as its target. The import does not report it as a missing node, and validation accepts it.
- The `.ssl` export writes the skill check procedures: `roll_vs_skill(dude_obj, SKILL_*, modifier)` with a call to the success node and to the failure node. It writes the float node procedures with `floater_rand(first,last)`. The skill numbers use the `SKILL_*` names of `conditions.ini`.
- Regression check `test-ssl-regression`. It imports the `.fmf` files in `tests/data/pascal_ssl`, exports `.ssl` and compares the result with the `.ssl` files that the Pascal FMF Dialogue Tool wrote for the same files: the nodes, the message call of each node, the player options, their reaction function and their target. It also compares the entry node of `talk_p_proc` and checks that every option target is a procedure of the export. The data comes from `D:\CodeProjects\FMFDLGTool` and includes `Waster4`, which has skill checks and float nodes.

### Removed

- File > New from Prompt... (Ctrl+Shift+G) and the AI generator inside the editor. AI dialogue generation is now a separate application.

### Changed

- The program is renamed to VaultScript. The exe is `vaultscript.exe` and the window title, the About box and the application name use the new name.
- The tools follow the new name: `vaultscript-generator.exe` and `vaultscript-plugin-wizard.exe`.
- The build scripts are `vaultscript-build.bat`, `vaultscript-run.bat` and `vaultscript-installer.bat`.
- The installer is `VaultScript-1.1.0-win64.exe` and it installs to `C:\Program Files\VaultScript`.
- The user settings move to a new key, because the application name changed. Set the `.ssl` headers folder again after the update.
- These names do not change: the `.f2dialogue` project format, the `f2_plugin_*` API functions, the `F2_AI_API_KEY` variable and the `dialogue-plugins` folder.

- The `.ssl` export writes `GOption`, `NOption` or `BOption` from the reaction of each player option.
- The `.fmf` import reads `Reaction=REACTION_GOOD`, `REACTION_BAD` or `REACTION_NEUTRAL` into the reaction of the player option. Before, the value went into the node comments.
- A code node without player options writes `NMessage(id)` instead of `Reply(id)`, as the Pascal tool does. A node with options keeps `Reply(id)`.
- A node ID that starts with a digit keeps its name after the `Node` prefix: ID `1` becomes the procedure `Node1`, not `NodeN1`.
- The `.ssl` export fills the FMF Dialogue Tool template `basic_dialogue.ssl` instead of writing a small file of its own. Node text uses `Reply(id)` and options use `NOption(id,target,reaction)`. The old export used `gsay_reply` and put the reaction last.

### Notes

- The AI part of the generator needs an outside AI service. For a model on your own computer, install Ollama from https://ollama.com, run `ollama serve` and pull a model, for example `ollama pull qwen2.5:7b`. Ollama needs no API key. Without Ollama or another service, the generator uses the built-in templates.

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
