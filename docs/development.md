# Developing Triage HUD

Triage HUD is written in Blood v0.0.28. Design decisions are in [`adr/`](adr).

## Windows portable package

On a **build machine** with Windows x64, install [Blood v0.0.28](https://github.com/anomalyco/blood/releases/tag/v0.0.28)
with its standard library and notices, LLVM (Clang 16+ and `lld-link`), the Visual Studio C++ desktop workload
with a Windows SDK, Git and PowerShell 7.4+. Use an LF checkout. In the repository root, specify a **new** folder:

```powershell
pwsh -File .\scripts\package-windows.ps1 -OutputDirectory .\dist\windows
```

The script builds for baseline x86-64, checks DLL imports and copies imported VC runtime files from the
Visual Studio redistributable directory. Check Microsoft's redistribution terms before distributing.
It runs the demo and a real first launch under software rendering with a fresh profile and a system-only
PATH, then writes `TriageHUD-windows-x64.zip` and its `.sha256` file. Only the ZIP goes to the user's PC.
See [user setup](../README.md#set-up-a-windows-pc) for the Copilot and MCP requirements.

For ARM64, add `-Architecture arm64`. The x64 build machine also needs the Visual Studio ARM64 C++ build
tools. It cannot start the result, so check it on an ARM64 PC with
`pwsh -File .\scripts\smoke-windows.ps1 -Executable '<folder>\TriageHUD.exe'`.

`.github/workflows/windows.yml` does all of this for each pull request and each push to `main`,
unless only documents (`*.md`, `docs/`) changed: it runs the
tests, builds both packages on x64, then starts the ARM64 one on an ARM64 runner. The ZIPs are attached to the
run. Pushing a tag such as `v0.1.0` also publishes them as a GitHub Release once both have passed.

Windows IR generation from another OS does not compile the Win32 C bridge. On Windows, start in
**Monitor only** with an approved test account and check the following before distribution:

- Build and link with the Windows SDK. Verify the ZIP checksum, extract to a clean PC without
  developer tools, then check first launch, restart, a second instance and missing-driver guidance.
- Check tray actions and Explorer restart, changing the hotkey, transparent surfaces, mixed-DPI
  placement, normal graphics and `BLOOD_UI_FORCE_WARP=1`. Confirm automatic appearances do not
  steal focus, manual opens take focus and presentation or quiet mode suppresses the HUD.
- Walk through keyboard and palette commands, close and reopen Settings, open approved evidence
  links, and copy, cut and paste multiline text, including when the clipboard is busy.
- Verify WinGet installation, interactive sign-in, cached login after restart, model discovery and a
  completion. Test Work IQ and Azure DevOps with corporate MCP configuration, including stdio
  launch and HTTP connections. Do not send real replies or comments as a startup check.

## Build, test, run

Run these from the repository root.

```sh
export PATH=/root/.blood-dl:$PATH
# Linux development only: the external `ui` package needs wgpu-native.
install -D -m 755 scripts/linux-cc.sh /root/.blood-dl/wgpu/bin/hud-cc
export BLOOD_CC=/root/.blood-dl/wgpu/bin/hud-cc

blood pkg fetch                     # fetch dependencies pinned by package.lock
blood pkg lock                      # only after changing dependencies
(cd pkg/engine && blood check .)    # one package and its dependencies; also `test .`, `lint .`
blood test pkg/* apps/triage-hud --frozen --all-errors --format=compact
blood build --frozen triage_hud.main -o app.bin
VK_ICD_FILENAMES=$(ls /usr/share/vulkan/icd.d/lvp*.json) ./app.bin --demo home --headless-render panel.png --frames 3
blood build --emit-ir --target x86_64-pc-windows-msvc triage_hud.main -o test-data/win_ir   # Windows type check
```

Data lives in `triage-hud` under the OS config and state folders. Set
`XDG_CONFIG_HOME`, `XDG_STATE_HOME` and `HOME` in an isolated environment for Linux first-run checks.
On Windows, configuration lives under `%APPDATA%` and data under `%LOCALAPPDATA%`.

### Diagnostic logs

The Engine appends one JSON object per line to `logs/triage-hud.log.YYYY-MM-DD` in the data folder.
Filenames use local dates; timestamps are UTC. `retention.logs_days` counts today (30 days by default).
Cleanup runs at startup, on a local day change and when you save a different retention period.
The audit log in Settings is separate.

Set `TRIAGE_HUD_LOG` before launch to `off`, `error`, `warn`, `info` (default) or `debug`.
Diagnostics include lifecycle events, poll counts, error codes and, at debug level, scheduled job
counts. They do not include message text, model input or output, account names or MCP configuration.
Log I/O problems appear in health without stopping monitoring.

## Packages

| Package | Holds |
|---|---|
| `domain` | Types, errors, settings and `config.toml` (no I/O) |
| `api` | `Command` in, `Update` snapshot out |
| `ports` | Services: `Store`, `WorkIq`, `Ado`, `McpTransport`, `Copilot`, `Progress`, `Shell` |
| `fakes` | Scriptable layer for each service, for tests |
| `store` | `Store.Sqlite`: the database, message queue, Card lifecycle, send attempts, audit, history search and retention (bsqlite) |
| `comms` | `McpTransport.Native` (stdio child; Streamable HTTP through the system `curl`), `WorkIq.Mcp`, `Ado.Mcp`, `TeamsThreads.ChatService` (replies inside a Teams thread, with the Azure CLI sign-in), MCP config discovery and the tool policy gate |
| `copilot` | `Copilot.Cli`: the CLI client, permissions, scope tool and model failover |
| `brain` | Filtering, triage, parallel research, synthesis, verification, same-request matching and draft refinement |
| `engine` | Single-instance startup, polling, durable queues, worker scheduling, approval and delivery via the Command/Update loop |
| `face` | The Panel, Orb and Settings windows: state (keyboard triage, two-press send, palette, editor, settings form) and drawing |
| `native` | `Shell.Os` and the C bridge: UI wake, pointer, Windows tray, hotkey, presentation detection, approved links and clipboard |
| `apps/triage-hud` | `main`: provides the real layers and runs the Engine beside the UI |

The clock is `std.sys.Clock` and files are `std.sys.Fs`; no service of our own wraps them. Unix
time goes into `Store` calls as `now`, so tests control it.

## UI

The UI draws the latest `api.Update` and sends `api.Command`s; it holds no business rules. It is
keyboard-first: `?` lists the shortcuts, Ctrl+K opens the command palette, and sending takes two
presses of Ctrl+Enter. Search for a setting by label to focus it without changing it. Copilot setup
searches lead to Connections, where the user explicitly starts installation or sign-in.
The HUD never redraws while idle, and motion is reduced under software rendering
or when the setting asks. Interactive copies use the originating window. Ctrl+X removes a selection
only after the clipboard accepts it and only if the editor and selection still match.

`./app.bin --demo <scene>` shows any screen with made-up data and no Engine (an unknown scene
prints the list; `pkg/face/demo.blood` defines them). Add `--headless-render out.png --frames 3` to
save a picture. The README's pictures in `docs/images` are the `home`, `outlook` and `general` scenes,
with the first two placed over a made-up wallpaper at the default 55% opacity.

Face tests run with `(cd pkg/face && blood test .)`. One draws every demo scene and fails on overlap,
clipping, overflow or duplicate keys.

## Models

No model name is built in. Each role's `[models]` setting is empty (Automatic) by default, and
`domain.choose_model` picks from the list Copilot offers: by category for the role, then policy,
warnings, price and list order, with the Verifier on another vendor than the Synthesizer where it
can be. A configured model that can't be used is replaced, and the response says so. A model that
fails as unknown or forbidden is skipped until the list is read again.

## Extending the Engine

- Keep `engine.handle` exhaustive. Only the Engine owns the Store. Workers take snapshots and return events.
- Test at the Engine seam (`engine/engine_tests.blood`): script the fakes through their
  `Shared<Mutex<..State>>`, send Commands, assert on the Updates and fake state.
- Startup and the polling-to-approval integration tests use real `store.Store.Sqlite` databases.
  The external services are scripted, so passing these tests does not prove live account access.
