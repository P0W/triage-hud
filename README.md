# Triage HUD, in [Blood](https://blood-lang.org)

Triage HUD watches Outlook and Teams for requests addressed to you. Open it from the Windows tray to see one request at a time, with evidence and a suggested response. The compact panel is translucent where Windows supports composition.

It is written in the [Blood programming language](https://github.com/anomalyco/blood), a general-purpose language that compiles to native code. Blood is early pre-alpha, so this project pins the version it builds with; see [how to build it](docs/development.md).

> **Preview:** Monitoring live Outlook and Teams works on Windows x64. A real threaded Teams reply has been sent from it. Sending real Outlook replies, and running on an ARM64 PC, have not been tried by hand yet. Get the ZIPs from this repository's **Releases**, or from the artifacts of a **Windows** workflow run.

| A Teams request | An Outlook request |
|---|---|
| ![A Teams request from Jane Doe with a drafted group reply and pull request comment](docs/images/teams.png) | ![An Outlook request about duplicate charges, answered with the code line, pull request and fix](docs/images/outlook.png) |

![The General settings page for John Doe](docs/images/settings.png)

*The people, messages, code and settings in these pictures are made up. The panel is see-through; its opacity is a setting.*

## Set up a Windows PC

1. Extract the entire `TriageHUD-windows-x64.zip` (`TriageHUD-windows-arm64.zip` on an ARM64 PC). Open **TriageHUD.exe**. You don't need Blood, Visual Studio, Git or a separate database.
2. In **General**, check your work email, which is filled in when Work IQ is already set up, and select **Save settings**. Leave **Monitor only** on to have requests researched without sending anything except a reply you start yourself.
3. Open **Connections**. If prompted, choose **Install Copilot** and follow Windows Package Manager's prompts, then **Reconnect Copilot**. Choose **Sign in to Copilot** if needed, complete the official sign-in, then reconnect. Your organization must allow GitHub Copilot CLI.
4. Select **Test connections**. Triage HUD looks for your existing Work IQ and Azure DevOps MCP configuration. If your organization supplied a different file, enter its location under **MCP config path**, save and test again.

The first check after a start also looks into Teams chats you have left unread in the last seven days, from where you stopped reading. Triage HUD never marks a chat as read.

If Copilot rejects the sign-in, goes silent or exits, Triage HUD restarts it or tries another model, then asks once more. Local Work IQ and Azure DevOps servers are restarted too when their sign-in is rejected or they stop answering. Research that still fails is tried again later, but a sign-in that needs your browser waits for you. A reply is never sent again automatically.

Open the tray menu to check now, pause monitoring, change settings or quit. With **Monitor only** off, the Engine also prepares Azure DevOps comments and replies for you to approve. Sending always requires approving the exact revision you reviewed.

### Replying

**Reply**, next to **Copy**, turns the suggested reply into a draft you can edit. It always answers the original message:

- **Outlook and one-to-one chats** open for you to send there: Outlook as a draft, Teams at the message with the reply copied, ready to paste. Turn off **Open a draft in Teams/Outlook before sending** in **General** to send from the panel instead.
- **Group chats** are reviewed in the panel and posted in the same thread, because Teams cannot open a draft inside a thread. This uses your Azure CLI sign-in, so install the [Azure CLI](https://learn.microsoft.com/cli/azure/install-azure-cli-windows) and run `az login` once. Also set **Teams chat service** under **Connections** to the address your organization's Teams uses, such as `https://teams.microsoft.com/api/chatsvc/<region>/v1`. If the chat or thread cannot be confirmed, nothing is sent.

Each reply ends with small print saying it was drafted with AI and reviewed by you. Change or clear it in **General**.

The panel's transparency is a slider under **Overlay**.

## For administrators

Use the [Windows packaging instructions](docs/development.md#windows-portable-package) on a build machine. The ZIP does not redistribute Copilot or contain user credentials. Where WinGet is disabled, provision the [standalone GitHub Copilot CLI](https://docs.github.com/en/copilot/how-tos/copilot-cli/set-up-copilot-cli/install-copilot-cli) yourself. An approved `runtime\copilot.exe` beside `TriageHUD.exe` works without changing PATH.

For a PC without developer tools, configure `workiq` and `ado` as company-managed HTTP MCP services or standalone executables. Other names work too: the servers are recognized by how they are launched, unless two match. Configurations that launch `npx` still require Node.js. The default lookup includes `%USERPROFILE%\.copilot\mcp-config.json`, `%USERPROFILE%\.copilot\mcp.json` and `%APPDATA%\GitHub Copilot\mcp.json`. Only use a trusted file: local MCP entries can start programs.

## Checks on your PC

By default research reads only Work IQ and Azure DevOps. Turn on **Check facts with scripts on this PC** in the model settings to also let it settle questions about how things stand now, such as who has access to a feed, by running commands and scripts in the background.

These run as you, with your existing `az`, `gh` and `git` sign-ins. The agent is told to only read, and common commands that change, send, delete or open something are refused. That check reads the text of a command: it prevents accidents but is not a security boundary. Messages from other people influence what the agent investigates, so leave the setting off if that risk is not acceptable.

Research has no limit on tool calls. A specialist is stopped only after a long time without progress.

## Layout

| Path | Holds |
|---|---|
| `apps/triage-hud/` | The application entry point and icons |
| `pkg/` | The libraries it is built from |
| [`docs/development.md`](docs/development.md) | How to build, test and run it |
| `docs/adr/` | Design decisions |
| `GLOSSARY.md` | Project vocabulary |
