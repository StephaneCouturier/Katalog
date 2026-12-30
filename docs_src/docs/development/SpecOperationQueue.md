# OPERATION Queue

## Context

Catalog creation and device updates are **long-running and strictly sequential** —
only one may run at a time. Today that constraint is enforced by *refusing* new
requests, and the refusal is close to invisible:

| Trigger while an operation runs | Current behaviour |
|---------------------------------|-------------------|
| Update a device (`AppManager::updateDevice`) | `if (m_deviceUpdateIsRunning) return;` — **silently dropped**. No message, no queue entry, nothing happens |
| Create a catalog (`AppManager::createCatalog`) | Refused with *"A device operation is already running."* |
| Any new request | The pending list is `clear()`ed and rebuilt, **discarding** anything already waiting |

A user who queues work by clicking is therefore either ignored or rebuffed, and
has to remember to come back and retry. Because the serialisation is never shown,
the application appears unresponsive or broken rather than busy.

The sequential machinery already exists: `m_pendingDeviceUpdates` with
`AppManager::startNextDeviceUpdate()` drains a list one device at a time — it is
how *Update all active* works. What is missing is the ability to **add** to that
list while it is draining, and any way to see it.

This spec covers making the queue additive and visible. It does **not** make
operations run in the background: they continue on the main thread, so the UI
remains sluggish while one runs. That is a separate piece of work.

---

## Scope at a glance

| | |
|---|---|
| **In scope** | Accepting new create/update requests while one runs; a visible queue; removing entries; the activity panel's visibility timing (when it appears, how long it stays); refusing a search while a create or update runs and refusing a create or update while a search runs; reporting search progress in the activity panel; the outcome of a successful K3 catalog creation (report dialog, selection of the new catalog, Devices page shown — OPQ-F16 to OPQ-F18); the catalog results in the report of a Storage update (OPQ-F21) and of a Virtual device or "All active" update (OPQ-F22); K3, plus the cancellation *timing* in `core/DeviceUpdateManager` where it makes OPQ-C4 unattainable; reporting a Memory-mode Explore catalog load in the activity panel and its mutual exclusion with creation, update and search (OPQ-F19, OPQ-F20, OPQ-C18; `SpecExplore.md` EXP-F28–EXP-F32) |
| **Out of scope** | Running operations off the main thread; parallel execution; scheduling; persisting the queue across restarts; K2 |
| **Applies to** | K3 3.0 |
| **Depends on** | The existing `m_pendingDeviceUpdates` / `startNextDeviceUpdate()` runner |

## Why not parallel

Every catalog writes to the same collection database, and **SQLite permits a
single writer**. Two operations on different drives would parallelise scanning
and metadata extraction, then serialise again at every write. Running jobs on
separate physical drives concurrently would also cause seek contention when they
share a disk. Serial execution is therefore the correct model for this phase, and
parallelism is deferred until measurement shows scanning dominates.

---

## Operational requirements — *why / for whom*

| ID | Requirement | Status |
|----|-------------|--------|
| OPQ-O1 | A user requests several catalog operations in a row and walks away; they run one after another without further attention. | [Planned] |
| OPQ-O2 | A user is never silently ignored — every accepted request is visibly recorded, and anything refused says why. | [Planned] |
| OPQ-O3 | A user can see what is running and what is waiting, so a busy application is recognisable as busy rather than broken. | [Planned] |
| OPQ-O4 | A user can change their mind: waiting work can be removed without disturbing what is already running. | [Planned] |
| OPQ-O5 | A user who runs a very short operation still sees that it ran and how it ended: the activity panel is never a flash too brief to be noticed, and the outcome stays readable before it disappears. | [Planned] |
| OPQ-O6 | A user looks in **one** place to see whether a catalog creation, a device update or a search is running and how far it has got. The progress of these three does not move around with whichever page happens to be open, and leaving a page never hides work that is still running. | [Planned] |

## Functional requirements — *what the system does*

| ID | Requirement | Status |
|----|-------------|--------|
| OPQ-F1 | Requesting a catalog creation or device update while an operation is running **appends** it to the queue instead of dropping or refusing it. | [Planned] |
| OPQ-F2 | Queued entries run **in the order they were added** (FIFO), one at a time, continuing automatically until the queue is empty. | [Planned] |
| OPQ-F3 | Enqueuing a device that is already queued or already running is **ignored**, and the queue is left unchanged. A device cannot appear twice. | [Planned] |
| OPQ-F4 | A new request never discards existing queued entries — the queue is only added to, drained, or explicitly edited by the user. | [Planned] |
| OPQ-F5 | The queue is visible: the entry currently running is distinguished from those waiting, and the number waiting is shown. | [Planned] |
| OPQ-F6 | A waiting entry can be removed individually, and the whole queue can be cleared, without affecting the running operation. | [Planned] |
| OPQ-F7 | Stopping the running operation ends **only that operation**; the queue is left intact and the next entry starts immediately. Emptying the queue is the separate Clear action (OPQ-F6). This deliberately changes the pre-queue behaviour of `stopDeviceUpdate()`, which cleared everything: once the queue is visible, "Stop" reads as "stop this job", and a queue that could never resume after a stop would strand its entries. | [Planned] |
| OPQ-F8 | Queued creations and queued updates share **one** queue, since they contend for the same single-operation-at-a-time constraint. | [Planned] |
| OPQ-F9 | When an operation ends — completed, stopped, or failed — the next entry starts automatically; a failure does not abandon the rest of the queue. | [Planned] |
| OPQ-F10 | The queue never waits for a report to be acknowledged. When the queue becomes empty (nothing running, nothing waiting), **one** report dialog opens with the results of every operation that finished since the queue was last empty, one after another in run order; it scrolls when long. A single update or creation with nothing queued therefore shows its report as soon as it ends. An "All active" update answered *Yes* shows all its catalog summaries together at the end; answered *No*, it keeps its single combined report. A stopped or failed entry has no report, and the results of the others are still shown. K3 only; the existing `devUpdateReportDialog` and strings are reused; no `core/` change, no schema change, no settings key. *Amended 2026-12-29 (#860), approved by the maintainer: the next entry used to wait until the report was acknowledged.* | [Implemented] |
| OPQ-F11 | The activity panel, including its running indicator, is displayed and painted **before** the requested operation begins its work, so that an operation lasting a fraction of a second is still visibly acknowledged. | [Planned] |
| OPQ-F12 | When an operation ends — completed, stopped, cancelled or failed — the activity panel stays visible for at least the linger duration (OPQ-C14) showing that operation's final status message, and only then hides if nothing is running and nothing is queued. The message is the one the progress manager already builds for that outcome; the linger is what makes it readable. Applies to every operation the panel reports. | [Planned] |
| OPQ-F13 | A search cannot start while a catalog creation or a device update is running. Every route into a search — the Search action and the Enter key in the search field — refuses, so a search never begins nested inside a running operation's call stack. The refusal is visible: the Search action is shown disabled rather than accepting a dead click. | [Implemented] |
| OPQ-F14 | A catalog creation or a device update cannot start while a search is running, for the same reason and by the same means. A device update **refuses** here rather than queuing, unlike OPQ-F1 — see the note below; that difference is deliberate and MUST NOT be "corrected" back to queuing. | [Implemented] |
| OPQ-F15 | The activity panel reports search progress: it is shown while a search runs, it displays the search's standard status message, and its Stop control stops the running search. The Search page and the Search Results page carry no progress row of their own — the two page footers that carry one today are removed. The search's own five-second message-clearing timer is removed with them: the panel's linger (OPQ-F12) under its single constant (OPQ-C14) is the only one, and two independent timers MUST NOT race on the same message. | [Implemented] |
| OPQ-F16 | When a K3 catalog creation completes successfully, its result is shown in the existing device update report dialog, at the time set by OPQ-F10, in a Catalog-creation variant: `Catalog created: ` with the catalog name, `Path: `, `Number of files: ` and `Total file size: `, **without** `(added: ` deltas for the catalog (as K2, `qt_widgets/mainwindow_tab_device_pr.cpp:3034-3046`). When the parent storage was updated, the existing `Storage updated: ` block follows: name, `Path: `, `Used Space: `, `Free Space: `, `Total Space: `, each with its `(added: ` delta (K2 `:3048-3060`). This dialog replaces the passive notification `Catalog created successfully.`; that notification is no longer shown for a successful creation. A creation kept with an unfinished metadata/checksum scan, and a failed creation, keep their existing passive notification and show no dialog of their own. Approved 2026-10-10. *Amended 2026-12-29 (#860): the report of a queued creation appears with the others when the queue is empty.* | [Planned] |
| OPQ-F17 | When a K3 catalog creation completes successfully, the new catalog becomes the selected device (Selection page), as K2 does (`qt_widgets/mainwindow_tab_device_pr.cpp:1888-1905`). Approved 2026-10-10. | [Planned] |
| OPQ-F18 | When a K3 catalog creation completes successfully, the Devices page is shown, as K2 switches to its Devices tab (`qt_widgets/mainwindow_tab_device_pr.cpp:1902`). Approved 2026-10-10. | [Planned] |
| OPQ-F19 | The activity panel reports a Memory-mode Explore catalog load (`SpecExplore.md` EXP-F28–EXP-F31): it is shown while the load runs with that load's standard status message, and its Stop control stops the load. OPQ-F11, OPQ-F12, OPQ-C12 and OPQ-C14 apply to it as to any reported operation. An Explore open that loads nothing does not show the panel (EXP-F29). Approved 2026-10-13. | [Implemented] |
| OPQ-F20 | An Explore load cannot start while a catalog creation, a device update or a search runs, and none of those can start while an Explore load runs. A creation or update **refuses** here rather than queuing, for the reason given in the note on refusing rather than queuing: nothing drains the queue when an Explore load ends. Refusals are visible by the means of OPQ-F13/OPQ-F14 and of EXP-F32. Approved 2026-10-13. | [Implemented] |
| OPQ-F21 | After an update of a Storage device started from the Selection or Devices page, the update report shows, besides the storage's `Used Space: `, `Free Space: ` and `Total Space: `, the combined result of its catalogs: `Number of files: ` and `Total file size: `, each with its `(added: ` delta, and `Catalogs updated:` with the number of catalogs updated and the number `skipped`. As in the other update reports, the catalog figures come first and the storage (name, path, space) is at the bottom. K3 only; existing strings reused, no `core/` change. | [Implemented] |
| OPQ-F22 | In the report after an update of a Virtual device, and in the combined report of an "All active" update, the `(added: ` values of `Number of files: ` and `Total file size: ` are the sum of the changes of the catalogs updated in that run (negative when files were removed). Existing strings reused. The change is in `core/DeviceUpdateManager` (approved 2026-12-29), with no core method added. | [Implemented] |

## Constructional requirements — *how it is built / limits / MUST-NOTs*

| ID | Requirement | Status |
|----|-------------|--------|
| OPQ-C1 | The queue extends the existing `m_pendingDeviceUpdates` / `startNextDeviceUpdate()` runner. A second, parallel mechanism MUST NOT be introduced. | [Planned] |
| OPQ-C2 | Entries are typed (create or update) so one queue can hold both, per OPQ-F8. | [Planned] |
| OPQ-C3 | Operations continue to run on the main thread. This phase MUST NOT change the execution model — UI responsiveness during a run is explicitly out of scope. | [Planned] |
| OPQ-C4 | Exactly one operation runs at a time. The queue MUST NOT start an entry while another is running. | [Planned] |
| OPQ-C5 | The queue lives in memory only. It is **not** persisted; closing the application discards anything waiting. | [Planned] |
| OPQ-C6 | The queue is held in `AppManager` for this phase, consistent with where the runner already lives. It is orchestration and belongs in `core/` eventually — see the note below — but MUST NOT be moved as part of this phase. | [Planned] |
| OPQ-C7 | K2 MUST NOT change; it keeps its current refuse-when-busy behaviour. | [Removed] |
| OPQ-C8 | The queue MUST behave identically in Memory, File and Hosted database modes — it schedules operations and touches no database itself. | [Planned] |
| OPQ-C11 | Where core's stop handling makes OPQ-C4 unattainable, this phase may change **only when** `DeviceUpdateManager` declares an operation cancelled — deferring it to the catalog job's own cancellation signal instead of a fixed timer that fires inside the running job. No core method may be added, removed or renamed, and the execution model MUST NOT change (OPQ-C3). | [Planned] |
| OPQ-C12 | The busy indicator turns only while work is actually running. During the linger of OPQ-F12 it MUST NOT turn: a turning indicator never sits beside a *Completed* line. It MUST NOT turn while an operation is paused either — a paused search is not work in progress — even though the operation's running flag is still set. | [Implemented] |
| OPQ-C13 | The flag that marks an operation as running MUST be set synchronously at the moment the operation is *requested*, even when the start of the work is deferred to a later event-loop turn to let the panel paint (OPQ-F11). Deferring the start MUST NOT open a window in which a second operation can be admitted (OPQ-C4), and MUST NOT move work off the main thread (OPQ-C3). | [Planned] |
| OPQ-C14 | The linger duration of OPQ-F12 is a **single named constant**, defined in one place and applied to every operation type. It MUST NOT be duplicated at each call site or varied per operation. | [Planned] |
| OPQ-C15 | The one-operation-at-a-time rule of OPQ-C4 covers searches as well as creations and updates. The guard MUST be evaluated at the moment an operation is *requested*, at the single entry point for each operation type, and MUST NOT rely on the UI being unresponsive: operations pump the event loop on the main thread (OPQ-C3), so every control stays clickable while one runs. A guard in the UI layer alone is not sufficient — it MUST also exist where the work would be done. | [Implemented] |
| OPQ-C16 | Catalog creation, device update and search MUST report progress through the activity panel and nowhere else: none of these three may own a progress indicator or a status row on a page. Checkable as: outside `OperationQueueView.qml`, nothing is bound to the running flag or the status text of a creation, an update or a search. This rule reaches those three operations only — see the note below. Transient outcome notices and blocking validation messages are not progress and are unaffected. *Amended 2026-10-13:* the Memory-mode Explore load (OPQ-F19) also reports through the activity panel only. | [Implemented] |
| OPQ-C17 | OPQ-F16 to OPQ-F18 MUST NOT change `core/` and MUST NOT add a settings key. The report reuses the existing `devUpdateReportDialog` in `qt_quick/Main.qml` — no second report dialog; the selection reuses the existing `AppManager::selectDeviceById()`. The only new user-visible string is `Catalog created: `, copied verbatim from K2; every other label is the dialog's existing string. A path-root replacement does not emit `catalogCreationCompleted` (`SpecDeviceStorageRoot.md` DSR-C7) and therefore triggers none of the three. The dialog is an outcome, not progress, so OPQ-C16 is unaffected. Approved 2026-10-10. | [Planned] |
| OPQ-C18 | An Explore load is not a queue entry: it never enters the queue, is never shown as a running or waiting entry, does not start, advance or drain the queue, and is unaffected by Clear. It is covered by OPQ-C4 and OPQ-C15: the guard is evaluated at the request, at `AppManager::exploreOpenCatalog` and at the entry point of each other operation type. Approved 2026-10-13. | [Implemented] |

### Note on placement (OPQ-C6)

`CLAUDE.md` records that `AppManager` already carries more orchestration than it
should, and that this belongs in a future core manager. Extending the queue there
adds to that debt knowingly: the alternative — moving the runner into `core/`
first — is a larger change that would block a small, high-value improvement.
When the orchestration move happens, the queue moves with it.

### Note on the linger duration (OPQ-C14)

The chosen value is **5000 ms**. It was picked to match the delay K2 uses when it
clears a completion message from the status bar — but that K2 delay is *implemented
behaviour recorded in `SpecProgressReport.md`'s message-sources inventory, not a
ratified requirement*. `SpecProgressReport.md` holds no requirement table and no
requirement IDs, so 5000 ms has no spec ancestry: it is a free design choice, made
here for familiarity, and it can be changed to any other value without contradicting
anything. That is precisely why OPQ-C14 requires it to live in one named constant —
changing the choice must stay a one-line edit.

### Note on the path-root replacement (OPQ-C2)

A **path-root replacement** — the disk-free index repair offered when a device's
path changes, specified in `SpecDeviceStorageRoot.md` — counts as an **update**
entry for OPQ-C2 and is queued, shown, guarded and drained exactly like any other
device update. It is not a third entry type: it runs through `DeviceUpdateManager`
on a device, contends for the same single-writer database, and has no property the
queue needs to distinguish.

It is short — typically a fraction of a second — which is precisely the case
OPQ-F11 and OPQ-F12 exist for: the panel is painted before it starts and lingers
afterwards, so a repair that takes no measurable time is still seen to have run.

`SpecDeviceStorageRoot.md` DSR-C6 and DSR-C7 state the K3 obligations this
implies, including that a replacement must not release or advance the queue when
it is not itself the running entry.

### Note on the reach of OPQ-C16

OPQ-C16 covers catalog creation, device updates and search, and nothing else. Two
other K3 screens report progress outside the activity panel and sit deliberately
outside this rule:

- **Backup preparation** — the pre-preview catalog update and the preview compare
  report on the Backup page's own status area. That is what `SpecBackup.md`
  BKP-F14 and BKP-F16 require.
- **The VVV import** on the Settings page, which has its own progress row.

Neither is a violation of OPQ-C16. Whether the panel should eventually be the
single place for those as well is an open question that nothing here settles.

### Note on the backup sequencer (OPQ-C1)

`SpecBackup.md` `BKP-F18`–`BKP-F21` add a K3 control that runs the currently
listed backup/archive links one after another. That is a **second, separate
sequential runner**, and it is not a violation of OPQ-C1: OPQ-C1 forbids a
parallel mechanism *for the create/update queue*, and a backup run is neither a
creation nor an update. It also runs on its own `QThread`, so OPQ-C3
(main-thread execution) and OPQ-C4 (one operation at a time) do not reach it
either — those govern creations, updates and, via OPQ-C15, searches.

Two contact points remain and are stated in `BKP-C11`: the per-link catalog
update that a backup may perform first **is** a device update and stays under
OPQ-C4; and backup progress stays on the Backup page, already carved out by the
note on the reach of OPQ-C16 above.

`BKP-F20` deliberately departs from OPQ-F7: stopping a multi-link backup run
abandons the remaining links, where stopping a queued create/update leaves its
queue intact. The difference is the visibility of the queue — the operation
queue is shown (OPQ-F5), the backup pending list is not.

### Note on refusing rather than queuing (OPQ-F13, OPQ-F14)

Both guards *refuse*. Queuing the refused work instead — so that it runs once the
operation ahead of it finishes — is a separate decision that remains open, and the
refusal is not a considered rejection of queuing.

OPQ-F14 makes a device update refuse while a search runs, even though OPQ-F1 has
that same request *queue* while another create or update runs. The difference is
not an inconsistency to tidy away: **nothing drains the queue when a search ends**,
so an entry queued behind a search would sit there until the user happened to
start another catalog operation. Refusing is visible; a stranded entry is not.
Restoring the queuing behaviour without first giving the search's completion a
path into `startNextDeviceUpdate()` would reintroduce exactly the silent-drop
problem this spec was written to remove (OPQ-O2).

### Note on the string used by OPQ-F14

The refusal from catalog creation reuses the existing string
`A device operation is already running.` rather than adding a new one. A search is
not literally a device operation, so the message is inaccurate; it was reused to
avoid spending a translation slot across all languages on a path that may yet be
replaced by queuing. The maintainer is aware and may substitute an accurate new
string later — that substitution needs its own per-string approval.

OPQ-F20 applies the same reasoning to the Memory-mode Explore load (2026-10-13).

---

## User-visible text

Reused from existing K3 QML — no new translation slots:

| String | Use |
|--------|-----|
| `Create` / `Update` | the operation type shown on each entry |
| `Clear` | empties the queue; the running entry is unaffected (OPQ-F6) |
| `Stop` | stops the running operation; the queue is left intact (OPQ-F7). Stops the running search when a search is what the panel reports (OPQ-F15) |
| `In Progress` | the state of the entry currently executing — the same string every other Katalog operation uses through `StatusBarMessageBuilder` |

Approved new strings — these two and no others:

| String | Use |
|--------|-----|
| `Queue` | section title |
| `%1 waiting` | count of pending entries. Takes no plural form: "1 waiting" and "3 waiting" both read correctly |

`Running` was approved earlier as the marker for the entry currently executing and
has been **withdrawn**. It translates poorly: in several languages the obvious
translation carries the everyday "moving on foot" sense rather than the computing
one. The running entry is described by the activity panel's status row, which
already carries `In Progress`. Should a per-entry marker ever be added, it reuses
`In Progress` — no new string.

The per-entry remove control is **icon-only** (`list-remove`), with no label. Its
tooltip falls under `ICB-F1` (`SpecIconButtons.md`): `Remove`, approved,
reused verbatim from K2 (`ICB-C1`).
*(Amended 2026-09-26: was "no tooltip"; string approved.)* Device names are data, not translatable strings.

Approved new string for OPQ-F16 (2026-10-10), copied verbatim from K2:

| String | Use |
|--------|-----|
| `Catalog created: ` | first line of the Catalog-creation variant of the report dialog |

Any further string requires its own approval before it is written.

---

## Manual test charter

**Verification status (2026-08-31):** the rows marked `[Implemented]` for the
guards and for search-in-the-panel — OPQ-F13, F14, F15, C12, C15, C16 — were
verified by reading the source, not by running the charter below. None of their
charter lines has been executed yet.

For each row: set up the stated condition, perform the action, confirm the result.

- **OPQ-F1 (update)** — Start a long update. While it runs, request an update on a second device. It is accepted and appears in the queue; nothing is silently dropped.
- **OPQ-F1 (create)** — While an update runs, create a catalog. It is accepted and queued rather than refused with *"A device operation is already running."*
- **OPQ-F2** — Queue three devices while one runs. They start in the order added, one at a time.
- **OPQ-F3** — Request an update for a device that is already waiting in the queue. The queue is unchanged and contains it once. Repeat for the device currently running.
- **OPQ-F4** — With two entries waiting, add a third. The first two are still present.
- **OPQ-F5** — With work queued, confirm the running entry is distinguishable from the waiting ones and the waiting count is correct.
- **OPQ-F6** — Remove the second of three waiting entries. The running operation is unaffected; the remaining two run in order. Clear the whole queue: the running operation still finishes.
- **OPQ-F7** — With entries waiting, stop the running operation. It stops, the queue is unchanged, and the next entry starts on its own. Repeat for a running *creation* with entries waiting behind it: the same applies.
- **OPQ-F7 (abandon everything)** — Clear the queue, then stop the running operation. Nothing remains and nothing restarts.
- **OPQ-F9** — Queue two devices and make the first fail (for example point it at a disconnected drive). The failure is reported and the second still runs.
- **OPQ-F10** — Queue two updates and a creation behind a running update, and touch nothing. All run without a dialog in between; when the last one ends, one dialog shows the four results in run order and scrolls if long. Repeat, stopping one entry, then with the last entry stopped: the results of the others are still shown. Run one update alone: its report appears as soon as it ends. Run "All active" with *Yes*: one dialog at the end holds all the summaries. With *No*: the single combined report.
- **OPQ-F11** — Create a catalog on a device holding only a handful of files. The activity panel and its turning indicator appear and are actually seen before the scan runs; the operation is never a panel that flashes without painting. Repeat with an update on the same device.
- **OPQ-F12 (completed)** — Repeat the very short creation. When it finishes, the panel stays on screen long enough to read `CREATE | Completed | Catalog 1 of 1 | <name> | Indexed: N of N (100%)`, then hides.
- **OPQ-F12 (stopped / failed)** — Stop a running operation, and separately let one fail (point a device at a disconnected drive). In each case the panel lingers with that operation's final message before hiding.
- **OPQ-F12 (update path)** — Repeat the completed and stopped cases on a device update, not a creation. The panel behaves identically.
- **OPQ-F13** — Start a long device update. While it runs, open Search, press the Search action, then press Enter in the search field. Neither starts a search and the Search action is visibly disabled. Repeat during a catalog creation.
- **OPQ-F14** — Start a long search. While it runs, request a device update and, separately, a catalog creation. Neither starts.
- **OPQ-F15** — Run a search. Progress and the completion line appear in the activity panel, once. No progress row appears on the Search page or on the Search Results page. Stop from the panel stops the search.
- **OPQ-F12 (search path)** — Let a search complete, then run one and stop it. In each case the panel lingers with that search's final `SEARCH | ...` message before hiding, exactly as for a creation.
- **OPQ-C12 (paused)** — Pause a running search. The indicator stops turning and the message stays readable. Resume: it turns again.
- **OPQ-C16** — Search the K3 QML for progress indicators and status rows bound to a creation, an update or a search: they exist only in `OperationQueueView.qml`.
- **OPQ-C12** — During the linger, watch the indicator: it is stationary. It turns only while the operation is running.
- **OPQ-C13** — Request a creation and immediately request a second operation before anything appears to have started. Only one is admitted; the other is queued or refused, and the two never run at once.
- **OPQ-C14** — Time the linger after a creation and after a device update: they are the same length.
- **OPQ-C4** — Throughout all of the above, confirm two operations never run at once.
- **OPQ-C5** — Queue several entries and close the application. On restart the queue is empty and nothing resumes.
- **OPQ-C8** — Repeat OPQ-F2 in Memory mode and in File mode; queue behaviour is identical.
- **OPQ-F16** — With nothing queued, create a catalog under a storage. On completion a dialog shows `Catalog created:` with name, path, number of files and total file size (no `(added:` on these two lines), then `Storage updated:` with Used/Free/Total Space and their `(added:` deltas. No passive notification `Catalog created successfully.` appears. Make a creation fail: the failure notification appears, no dialog.
- **OPQ-F17** — After that creation, the Selection page shows the new catalog as the selected device.
- **OPQ-F18** — After that creation, the Devices page is displayed.
- **OPQ-C17** — `git diff` shows no change under `core/` and no new settings key; the translation source gains `Catalog created: ` only. Run a path-root replacement: no creation dialog, no selection change, no page switch.
- **OPQ-F19** — In Memory mode, open a large catalog in Explore: progress shows only in the activity panel. Stop from the panel ends it. The linger matches a creation's.
- **OPQ-F20 / OPQ-C18** — During an Explore load, request a creation and an update: both are refused and the queue is unchanged. With entries queued, an Explore load neither starts nor clears them.
- **OPQ-F21** — Add files to the folders of two catalogs of one storage, then right-click that storage and update it, once from the Selection page and, after adding files again, once from the Devices page. Each report shows the space figures, the number of files and total file size of its catalogs with `(added: ` deltas matching the files added, and `Catalogs updated:` 2 (0 `skipped`). Repeat with one catalog of the storage inactive: it is counted as skipped.
- **OPQ-F22** — Add files to the folders of two catalogs under one Virtual device, then update that Virtual device: the `(added: ` values of `Number of files: ` and `Total file size: ` match the files added in both catalogs together. Remove some of these files and update again: the values are negative and match the files removed. Repeat both steps with an "All active" update that shows one combined report.
