# HTTP MCP servers are reached through the system `curl`

Blood v0.0.28's TLS stack speaks only TLS 1.3, has no proxy support and describes itself as unaudited. HTTP MCP servers must be reached through corporate proxies and TLS 1.2, with bearer tokens. So the Comms HTTP transport runs the operating system's `curl` (shipped with Windows 10 and later) as a child process, which gives Schannel, the system certificate store and `HTTPS_PROXY`.

Headers, tokens and bodies go to `curl` as a config file on stdin, never on the command line. A native Blood transport can replace it once Blood's TLS covers these cases.
