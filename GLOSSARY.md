# Triage HUD

A desktop assistant that watches a person's mail and chats, decides what needs them, investigates it, and offers replies they can approve.

## Comms

**Source**:
The app a **Message** came from: Outlook or Teams.
_Avoid_: Provider, channel

**Message**:
One inbound mail or chat post from someone else or from the user.
_Avoid_: Event, comms event

**Conversation**:
A mail conversation or Teams chat that **Messages** belong to.
_Avoid_: Thread

**Batch**:
The **Messages** of one **Conversation** that are considered together.

## Deciding

**Filter**:
The fixed rules that drop **Messages** without asking a model.
_Avoid_: Stage 1

**Triage**:
The model's judgement of whether a **Batch** is addressed to the user, needs action, and how urgently.
_Avoid_: Stage 2

**Named**:
A group chat **Message** that mentions or names the user. It produces a **Card** unless its sender is muted, automated or ignored, its **Conversation** is muted, or the user has written there since.

**VIP**:
A sender whose **Messages** pass the **Filter** without further address rules. Muting and ignore rules still apply first.

**Handled quietly**:
Today's **Messages** that needed no **Card**.

## Cards

**Card**:
The one item shown to the user for a **Batch**, possibly with no **Actions**.
_Avoid_: Notification, task

**Ask**:
The one-line statement of what the sender wants.

**Action**:
One write that the user can approve and send from a **Card**.
_Avoid_: Command, operation

**Suggestion**:
A reply or task offered to copy, never sent by the app.

**Draft**:
The editable text of an **Action**.

**Target**:
The place an **Action** is sent to.

**Evidence**:
A link that supports a **Card** or opens its original **Message**.

**Snooze**:
Hide a **Card** until a chosen time.

**Dismiss**:
Close a **Card** for good.

**Mute**:
Stop considering a **Conversation** or a sender.

**Stale**:
The user has already replied after the **Message** a **Card** is about.

**Unconfirmed**:
A write that may or may not have happened. It is never repeated automatically.

**Held**:
A reply not sent because an earlier Azure DevOps **Action** on the same **Card** failed.
_Avoid_: Paused

## Investigation

**Investigation**:
The research and checking done on one **Batch** to produce a **Card**.
_Avoid_: Pipeline, run

**Specialist**:
A read-only researcher with one role inside an **Investigation**.
_Avoid_: Sub-agent, agent

**Verifier**:
The independent model that checks a **Card**'s claims before it is shown.
_Avoid_: Critic

**Trace**:
The record of one model session in an **Investigation**.
_Avoid_: Agent run

**Org scope**:
The limit on which Azure DevOps work items count, by area path and reporting line.

## Surfaces

**Orb**:
The small always-visible indicator of what the assistant is doing.

**Panel**:
The floating list of **Cards**.

**Monitor only**:
The mode in which the app researches requests but sends nothing except a reply the user starts and approves.

**Suppressed**:
The **Panel** and **Orb** are hidden because the user is presenting or wants quiet.

**Pause**:
Stop reading new **Messages** in the background.
