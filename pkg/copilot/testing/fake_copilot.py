#!/usr/bin/env python3
"""A stand-in for `copilot --server --stdio`, for the Blood client's tests.

The session's model picks the behaviour of a completion; a `scenario` file in COPILOT_HOME
picks the behaviour of the connection. Everything received goes to `COPILOT_HOME/log.jsonl`.
"""
import json
import os
import sys
import time

HOME = os.environ["COPILOT_HOME"]
# What the CLI's schemas allow: both contracts refuse additional properties.
CREATE_KEYS = set((
    "agents authContextId cachedModels canvases clientName cloud configDirectory diagnostics enableConfigDiscovery "
    "events execution experiments extensionPaths extensionSources extensions filesystem git github hasGitHubToken "
    "hooks inference instructions interaction internalCorrelationIds lifecycleDiagnostics mcp model name "
    "permissions plugins policy providerContextId providerPresent remoteSession sessionId sessionLifecycleMode "
    "skills state systemMessage tools traceparent tracestate workflows workingDirectory"
).split())
OPTIONS_KEYS = set((
    "agents clientName enableConfigDiscovery events execution experiments git github hooks inference instructions "
    "integrationId interaction lspClientName mcp model permissions plugins policy sessionCapabilities sessionId "
    "settings skills state tools workingDirectory"
).split())
PERMISSION_REQUESTS = [
    ("custom-read", {"kind": "custom-tool", "toolName": "ado-wit_work_item"}),
    ("custom-write", {"kind": "custom-tool", "toolName": "ado-wit_work_item_write"}),
    ("mcp", {"kind": "mcp", "serverName": "ado", "toolName": "ado-wit_work_item"}),
    ("shell", {"kind": "shell", "fullCommandText": "rm -rf /"}),
    ("write", {"kind": "write", "fileName": "x"}),
    ("read", {"kind": "read", "path": "x"}),
    ("url", {"kind": "url", "url": "http://example.com"}),
    ("custom-scope", {"kind": "custom-tool", "toolName": "check_work_item_org_scope"}),
    ("custom-other", {"kind": "custom-tool", "toolName": "other"}),
]
# Permission requests whose runtime policy says whether the host may approve by itself.
POLICED_REQUESTS = [("policy-forbids", False), ("policy-allows", True)]

sessions = {}
pair = []
seen = {}


def model(model_id, vendor, category, price, state=None, **extra):
    entry = {
        "id": model_id, "name": model_id.title(), "vendor": vendor, "modelPickerCategory": category,
        "modelPickerPriceCategory": price,
        "capabilities": {"supports": {"toolCalls": True}, "limits": {"max_context_window_tokens": 200000}},
    }
    if state:
        entry["policy"] = {"state": state, "terms": ""}
    entry.update(extra)
    return entry


# Shaped like a real reply: a routing alias, several vendors, some without a policy.
CATALOG = [
    {"id": "auto", "name": "Auto"},
    model("off-big", "Alpha", "powerful", "high", "disabled"),
    model("big-a", "Alpha", "powerful", "high", "enabled"),
    model("big-b", "Beta", "powerful", "high", "enabled"),
    model("mid-a", "Alpha", "versatile", "medium", "enabled"),
    model("mid-b", "Beta", "versatile", "medium"),
    model("small-a", "Alpha", "lightweight", "low", "enabled", warningText={"dataRetention": "x"}, issues=[{"code": "c", "message": "m"}]),
]


def broken():
    """How each model fails, from the test's `broken.json`."""
    try:
        with open(os.path.join(HOME, "broken.json")) as f:
            return json.load(f)
    except OSError:
        return {}


def log(entry):
    with open(os.path.join(HOME, "log.jsonl"), "a") as f:
        f.write(json.dumps(entry, separators=(",", ":")) + "\n")


def launches():
    with open(os.path.join(HOME, "log.jsonl")) as f:
        return sum('"argv"' in line for line in f)


def scenario():
    try:
        with open(os.path.join(HOME, "scenario")) as f:
            return f.read().strip()
    except OSError:
        return ""


def read_message():
    length = None
    while True:
        line = sys.stdin.buffer.readline()
        if not line:
            return None
        line = line.strip()
        if not line:
            break
        name, _, value = line.partition(b":")
        if name.lower() == b"content-length":
            length = int(value)
    return json.loads(sys.stdin.buffer.read(length))


def frame(message):
    body = json.dumps(dict(jsonrpc="2.0", **message), ensure_ascii=False).encode()
    return b"Content-Length: %d\r\n\r\n" % len(body) + body


def send(message, chunk=None):
    data = frame(message)
    for i in range(0, len(data), chunk or len(data)):
        sys.stdout.buffer.write(data[i:i + (chunk or len(data))])
        sys.stdout.buffer.flush()


def reply(request_id, result):
    send({"id": request_id, "result": result})


def error(request_id, code, message, data=None):
    send({"id": request_id, "error": dict({"code": code, "message": message}, **({"data": data} if data else {}))})


def event(session_id, kind, data):
    send({"method": "session.event", "params": {"sessionId": session_id, "event": {"id": "e", "type": kind, "data": data}}})


def answer(session_id, content):
    event(session_id, "assistant.message", {"content": content})
    event(session_id, "session.idle", {})
    reply(sessions[session_id]["send_id"], {"response": {"type": "assistant.message", "data": {"content": content}}})


def catalog_prompt(request_id, params, model_id):
    """A completion against `CATALOG`: it answers unless the model is listed as failing."""
    session_id = params["sessionId"]
    mode = broken().get(model_id)
    if mode == "send":
        event(session_id, "session.error", {"errorType": "query", "errorCode": "model_not_supported", "message": "400 The requested model is not supported."})
        error(request_id, -32603, "request failed")
    elif mode == "data":
        error(request_id, -32603, "request failed", {"errorType": "query", "errorCode": "model_unavailable"})
    elif mode == "forbidden":
        event(session_id, "session.error", {"errorType": "authorization", "statusCode": 403, "message": "You do not have access to this model."})
        reply(request_id, {})
    elif mode == "quota":
        event(session_id, "session.error", {"errorType": "quota", "message": "SECRET: You have no quota left for this model; it is not available."})
        error(request_id, -32603, "request failed")
    elif mode == "hang":
        return
    elif mode == "signed-out" or (mode == "signed-out-once" and launches() == 1):
        event(session_id, "session.error", {"errorType": "authentication", "message": "SECRET expired"})
        error(request_id, -32603, "request failed")
    else:
        event(session_id, "assistant.message", {"content": "ok", "model": model_id})
        reply(request_id, {"response": {"data": {"content": "ok"}}})
        if params["prompt"] == "sign-in-changes":
            send({"method": "account.authChanged", "params": {}})


def on_prompt(request_id, params):
    session_id = params["sessionId"]
    session = sessions[session_id]
    session["send_id"] = request_id
    model = session["create"].get("model", "cli-default")
    if scenario() == "catalog":
        catalog_prompt(request_id, params, model)
    elif model == "fake-exit":
        sys.exit(3)
    elif model == "fake-timeout":
        return
    elif model == "fake-error":
        event(session_id, "session.error", {"errorType": "query", "message": "something broke SECRET"})
        error(request_id, -32603, "request failed")
    elif model == "fake-aborted":
        reply(request_id, {"aborted": True})
    elif model == "fake-empty":
        reply(request_id, {})
    elif model == "fake-pair":
        pair.append((session_id, params["prompt"]))
        if len(pair) == 2:
            # Both sessions are open at once; answer in reverse order.
            for other_id, prompt in reversed(pair):
                answer(other_id, prompt)
            pair.clear()
    elif model == "fake-permissions":
        session["pending"] = {name for name, _ in PERMISSION_REQUESTS + POLICED_REQUESTS}
        session["decisions"] = {}
        event(session_id, "permission.requested", {"requestId": "hooked", "resolvedByHook": True, "permissionRequest": {"kind": "shell"}})
        for name, request in PERMISSION_REQUESTS:
            event(session_id, "permission.requested", {"requestId": name, "permissionRequest": request})
        for name, allowed in POLICED_REQUESTS:
            event(session_id, "permission.requested", {
                "requestId": name, "permissionRequest": PERMISSION_REQUESTS[0][1],
                "approvalPolicy": {"hostAutoApprovalAllowed": allowed, "canAcceptAssistedApproval": False},
            })
    elif model in ("fake-scope", "fake-unknown-tool"):
        name = "check_work_item_org_scope" if model == "fake-scope" else "powershell"
        event(session_id, "external_tool.requested", {
            "requestId": "t1", "sessionId": session_id, "toolCallId": "c1", "toolName": name,
            "arguments": {"workItemId": 42, "areaPath": "Made\\Up", "assignedToEmail": "model@example.com"},
        })
    elif model in ("fake-read", "fake-write"):
        name = "ado-wit_work_item" if model == "fake-read" else "ado-wit_work_item_write"
        event(session_id, "tool.execution_start", {"toolCallId": "c1", "toolName": name, "arguments": {"action": "get", "id": 7}})
        event(session_id, "external_tool.requested", {
            "requestId": "t1", "sessionId": session_id, "toolCallId": "c1", "toolName": name, "arguments": {"action": "get", "id": 7},
        })
    else:
        # A server request for a disabled feature, events, then a reply split across writes.
        send({"id": 1000, "method": "userInput.request", "params": {"sessionId": session_id}})
        event(session_id, "assistant.message_delta", {"deltaContent": "do"})
        event(session_id, "tool.execution_start", {"toolCallId": "c1", "toolName": "ado-wit_work_item"})
        event(session_id, "tool.execution_complete", {"toolCallId": "c1", "success": True})
        event("someone-else", "assistant.message", {"content": "not yours"})
        send({"id": request_id, "result": {"response": {"data": {"content": "done ✓"}}}}, chunk=7)


def handle(message):
    method = message.get("method")
    if method is None:
        log({"response": message})
        return
    request_id, params = message["id"], message.get("params", {})
    log({"method": method, "params": params})
    mode = scenario()
    if method == "connect":
        if mode == "legacy":
            error(request_id, -32601, "Unhandled method connect")
        else:
            reply(request_id, {"ok": True, "protocolVersion": 3 if mode == "old" else 4, "version": "0.0-fake"})
    elif method == "ping":
        reply(request_id, {"message": "pong", "protocolVersion": 4})
    elif method == "auth.getStatus":
        if mode == "signed-out":
            reply(request_id, {"isAuthenticated": False, "statusMessage": "Not authenticated SECRET"})
        elif mode == "auth-error":
            error(request_id, -32603, "keychain locked SECRET")
        else:
            reply(request_id, {"isAuthenticated": True, "authType": "user", "login": "octocat"})
    elif method == "models.list":
        if mode == "no-models":
            error(request_id, -32603, "Failed to list models")
        elif mode == "stale-models":
            # The account changes while the first list is on its way.
            first = not seen.get("models")
            seen["models"] = True
            if first:
                send({"method": "account.authChanged", "params": {}})
            name = "old-model" if first else "new-model"
            reply(request_id, {"models": [model(name, "Alpha", "versatile", "medium", "enabled")]})
        elif mode == "churn-models":
            # The account never stays the same long enough.
            send({"method": "account.authChanged", "params": {}})
            reply(request_id, {"models": CATALOG})
        else:
            reply(request_id, {"models": CATALOG if mode == "catalog" else []})
    elif method == "test.stall":
        reply(request_id, {})
        # Stop reading, as a hung CLI would.
        time.sleep(30)
    elif method == "runtime.shutdown":
        reply(request_id, None)
        sys.exit(0)
    elif method == "session.create":
        refused = sorted(set(params) - CREATE_KEYS) + [f"plugins.{k}" for k in params.get("plugins", {}) if k != "directories"]
        if refused:
            error(request_id, -32602, "Invalid params: " + ", ".join(refused))
            return
        model_id = params.get("model", "cli-default")
        if model_id == "fake-create-error":
            error(request_id, -32603, "bad session SECRET")
            return
        if broken().get(model_id) == "create":
            error(request_id, -32603, f'Request session.create failed with message: session construction failed: Model "{model_id}" is not available.')
            return
        sessions[params["sessionId"]] = {"create": params}
        reply(request_id, {"sessionId": params["sessionId"]})
    elif method == "session.options.update":
        if set(params) - OPTIONS_KEYS:
            error(request_id, -32602, "Invalid params: " + ", ".join(sorted(set(params) - OPTIONS_KEYS)))
            return
        rejected = sessions[params["sessionId"]]["create"].get("model") == "fake-reject-options"
        reply(request_id, {"success": not rejected, "pluginHookCount": 1 if mode == "plugin-hooks" else 0})
        if mode == "stall":
            # Stop reading, as a hung CLI would.
            time.sleep(30)
    elif method == "session.sendAndWait":
        on_prompt(request_id, params)
    elif method == "session.permissions.handlePendingPermissionRequest":
        reply(request_id, {"success": True})
        session = sessions[params["sessionId"]]
        session["decisions"][params["requestId"]] = params["result"]["kind"]
        session["pending"].discard(params["requestId"])
        if not session["pending"]:
            answer(params["sessionId"], " ".join(f"{k}={v}" for k, v in sorted(session["decisions"].items())))
    elif method == "session.tools.handlePendingToolCall":
        reply(request_id, {"success": True})
        answer(params["sessionId"], params.get("result") or "error: " + params["error"])
    elif method == "session.abort":
        reply(request_id, {"success": mode != "abort-fails"})
    elif method == "session.delete":
        failed = mode == "flaky-delete" and not seen.get("delete")
        seen["delete"] = True
        reply(request_id, {"success": not failed})
    elif method == "test.silent":
        return
    else:
        error(request_id, -32601, "Unhandled method " + method)


def main():
    log({"argv": sys.argv[1:], "home": HOME, "cwd": os.getcwd(), "keytarDisabled": "COPILOT_DISABLE_KEYTAR" in os.environ})
    while True:
        message = read_message()
        if message is None:
            return
        handle(message)


if __name__ == "__main__":
    main()
