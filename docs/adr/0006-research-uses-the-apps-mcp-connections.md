# Research uses the app's own MCP connections

A Copilot session can start MCP servers itself, but then every session starts its own and each may ask the user to sign in. With several Specialists at work that opened many sign-in windows and made each session wait for a server to start. So a session gets no MCP server. The app offers the reviewed read tools as its own tools and answers each call through the one connection it already has to that server.

The read-only policy is checked twice: when a session's tools are chosen, and again before each call.

Calls to one server run one at a time. If a server does not answer or finish signing in, research leaves it alone for five minutes; **Test connections** ends that pause.

The cost is that a slow call holds up other research on the same server.
