# Drive the installed Copilot CLI over stdio

Blood has no Copilot SDK, so the app starts the user's Copilot CLI in server mode and speaks its JSON-RPC protocol itself. This adds an installed CLI as a requirement and ties us to a protocol that is not a documented public contract. Calling a model API directly was rejected because it would lose the cached login and the CLI's agent loop.
