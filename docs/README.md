# Documentation

For startup failure after deleting DLC content, see [DLC removal and recovery](guides/DLC-RECOVERY.md).

Choose a guide for your task. Current behavior belongs in guides and reference
pages; implementation plans and dated verification records are maintained separately.

## Getting started

- [Install the runtime and mods](guides/INSTALL.md)
- [Create a first plugin](guides/START-HERE.md)
- [Build and modify examples](guides/TUTORIALS.md)
- [Port a PC plugin](guides/PORTING.md)
- [Prepare game assets](guides/GAME-ASSETS.md)
- [Use Mod Porter workflows](guides/MOD-PORTER-WORKFLOWS.md)
- [Develop SanScript integrations](guides/NSC-MODDING.md)

## API and compatibility

Current local revision evidence: [plugin catalogue and menu integration](verification/PLUGIN-CATALOGUE1.md).

- [Plugin API](reference/API-REFERENCE.md) and [SDK reference](reference/PUBLIC-SDK.md)
- [Native caller](reference/NATIVE-CALLER.md) and [cooperative execution](reference/COOPERATIVE-RUNTIME.md)
- [Optional extensions](reference/EXTENSIONS.md) and [SDK helpers](reference/SDK-HELPERS.md)
- [Runtime limits](reference/RUNTIME-LIMITS.md) and [compatibility](reference/COMPATIBILITY.md)
- [Plugin catalogue and rescan status](reference/PLUGIN-CATALOGUE.md)
- [Recoverable binary/XML records](reference/RECOVERABLE-DATA.md)
- [JSON documents and presets](reference/JSON-SERVICES.md)
- [Mutable INI documents](reference/INI-DOCUMENTS.md)
- [C file streams](reference/READ-STREAMS.md)
- [Bounded file streaming and directories](reference/FILE-SERVICES.md)
- [Cooperative buffered file transfers](reference/FILE-TRANSFERS.md)
- [Growable XML output and streamed verification](reference/XML-BUFFERS.md)
- [Buffer formatting](reference/FORMATTED-TEXT.md)
- [Opt-in math profile](reference/MATH-PROFILE.md)
- [C-style numeric parsing](reference/NUMERIC-PARSING.md)
- [Paged directory catalogs](reference/DIRECTORY-CATALOG.md)
- [Cooperative preset catalogs](reference/PRESET-CATALOGS.md)
- [File mutation and recoverable publication](reference/FILE-PUBLICATION.md)
- [Fallible queues and captured actions](reference/TASK-QUEUES.md)
- [Heap capacity and accounting](reference/HEAP-CAPACITY.md)
- [Owned resources and managed heap lifetimes](reference/OWNED-RESOURCES.md)
- [Shared C++ session state](reference/SESSION-STATE.md)
- [Active Switch user profile](reference/USER-PROFILE.md)
- [Controller UI](reference/CONTROLLER-UI.md) and [command-line tools](TOOLS.md)

## Development

- [Project roadmap](COMPLETION-ROADMAP.md) and [runtime roadmap](PC-RUNTIME-ROADMAP.md)
- [Repository organization](development/REPOSITORY.md)
- [Build the core](development/DEVELOPING.md)
- [Contribute changes](development/CONTRIBUTING.md)
- [Maintain and verify](development/MAINTENANCE.md)
- [Verification index](verification/README.md)

Historical preview notes and workspace research instructions are retained in
`archive/`; they do not supersede current contracts or establish new acceptance.
