---
id: SpecDBSecurity
title: Database Security — Encrypted File Collections and Hosted Password Storage
description: K3 only. Encrypting a File-mode collection with a password, and the option to keep the Hosted password in the system password store instead of the settings file
---

# DATABASE SECURITY — ENCRYPTED FILE COLLECTIONS AND HOSTED PASSWORD STORAGE

![Status](https://img.shields.io/badge/Status-Draft-orange) ![Implementation](https://img.shields.io/badge/Implementation-not%20started-lightgrey) ![Scope](https://img.shields.io/badge/Scope-K3%20only-blue)

## Context

This page covers two features that share the same goal (protecting the
collection's access data) and the same system password store:

- **Part A — Encryption** of a File-mode collection (`ENC-*`).
- **Part B — Hosted password storage**: the option to keep the Hosted
  password in the system password store instead of the settings file (`HPW-*`).

Which servers a Hosted collection may use is a separate subject, specified in
`SpecHostedSecurity.md`.

### Part A — Encryption

A user asked for an option to protect the collection database with a password,
so it can be stored remotely (for example in a synchronised cloud folder) while
staying secured. They also asked whether the file could still be edited with
third-party tools such as *DB Browser for SQLite* (sqlitebrowser). The maintainer
supports the request (2026-12-06).

Today a File-mode collection is a plain SQLite file. Anyone who gets the file
can read every device, path and file name in it. Hosted mode is already
protected by its server login (`SpecHostedSecurity.md`), and the Memory-mode
CSV / `.idx` files are out of scope.

Decisions taken by the maintainer on 2026-12-06:

- **K3 only.** K2 gets neither feature.
- **File mode only.**
- **Default: the password is asked every time** the collection is opened.
  Using the operating system's password store (KWallet on KDE, and the
  equivalents on other platforms) to remember it is to be made easy, but is
  never the default.
- **Existing collections:** no migration. Encryption is an explicit user action
  ("Encrypt this collection…").
- **A lost password means the data is lost.** This must be stated clearly in
  the application and in the user documentation.

### Part B — Hosted password storage

The Hosted password is written in plain text in the settings file, under
`Settings/databasePassword`, and again in every Hosted entry of the
recent-collections list (`Recent/N/password`). The settings file
(`katalog_settings.ini`) is shared by K2, K3 and the command line.

Decision taken by the maintainer on 2026-12-06: users get the **option** to keep
the Hosted password in the system password store. Storing it in the settings
file stays the default and keeps working as today. Nothing is moved without the
user's choice.

Target version: 3.1. This page is a draft: no row is approved yet.

## Scope at a glance

| In scope | Not in scope |
|----------|--------------|
| **Part A** — K3, File mode: encrypting an existing collection into a new encrypted file, opening an encrypted collection (startup, Open, recent collections), the password prompt, optionally remembering the password in the OS password store, removing the encryption, showing that a collection is encrypted. The user documentation of all this, including the loss-of-password warning. **Part B** — K3, Hosted mode: the option to keep the password in the system password store, for the current connection and its recent-collections entry. | Memory mode (CSV / `.idx` files) and Hosted mode. K2 (maintenance mode: no feature, see `ENC-C7`). Creating a new collection directly encrypted (see open question Q3). Encrypting catalog exports, CSV exports, backups or any file other than the collection's `.db` file. Password recovery of any kind. Part B: any automatic move of existing passwords; K2 reading the password store; the user name, host and other Hosted settings (they stay in the settings file). |

---

## PART A — ENCRYPTION

## Operational requirements — *why / for whom*

| ID | Requirement | Status |
|----|-------------|--------|
| ENC-O1 | A user can keep a File-mode collection on storage they do not control (cloud folder, shared drive, removable disk) without its content being readable by someone who obtains the file but not the password. | [Proposed] |
| ENC-O2 | An encrypted collection stays readable and editable with a third-party SQLite tool that supports SQLCipher, in particular *DB Browser for SQLite*, given the password. | [Proposed] |
| ENC-O3 | Before encrypting, the user is clearly told that nobody, including the Katalog developers, can recover the data if the password is lost. | [Proposed] |
| ENC-O4 | Users who do not encrypt see no change: no new prompt, no new step, no change to their existing collections or settings. | [Proposed] |

## Functional requirements — *what the system does*

### Encrypting a collection

| ID | Requirement | Status |
|----|-------------|--------|
| ENC-F1 | When the open collection is in File mode and is not encrypted, Settings › Collection shows an "Encrypt this collection…" action. It is not shown in Memory or Hosted mode. It is disabled while a long operation runs (same busy-state rule as the other collection actions). | [Proposed] |
| ENC-F2 | The action first shows a modal dialog explaining that a lost password cannot be recovered and that the data would then be lost (`ENC-O3`). The user must explicitly acknowledge it (a checkbox) before the password fields are enabled. | [Proposed] |
| ENC-F3 | The user enters the password twice. An empty password, or two entries that differ, block the action with an inline validation message at the top of the form (`SpecValidationRules.md`). No minimum strength rule is imposed (open question Q2). | [Proposed] |
| ENC-F4 | The user chooses the target file in a save-file dialog. The proposed name is the current file name with an `_encrypted` suffix before the extension, in the same folder. The target cannot be the current file. Cancelling the dialog does nothing. | [Proposed] |
| ENC-F5 | Katalog writes a **new** encrypted file holding the whole collection. The original unencrypted file is **never modified, moved or deleted** by Katalog. Progress and the result are reported per `SpecProgressReport.md`. On failure, any partial target file is removed and the open collection is unchanged. | [Proposed] |
| ENC-F6 | On success, Katalog opens the new encrypted file as the current collection (with the password just entered, without asking again), and shows a message stating that the original unencrypted file is still on disk and that the user must delete it themselves for the data to be protected. | [Proposed] |
| ENC-F7 | The dialog of `ENC-F2` offers the "Remember the password" option of `ENC-F12`, unchecked by default. | [Proposed] |

### Opening an encrypted collection

| ID | Requirement | Status |
|----|-------------|--------|
| ENC-F8 | Katalog recognises an encrypted collection from the file itself, not from a setting. Every way of opening a File-mode collection applies this: startup with the saved collection, the Open action, the recent-collections list (`SpecCollectionOpen.md` OPN-F7). | [Proposed] |
| ENC-F9 | For an encrypted collection, Katalog asks for the password in a modal dialog showing the file name, before anything is read from the file — unless a remembered password exists for this file (`ENC-F12`), in which case it is used without asking. | [Proposed] |
| ENC-F10 | A wrong password keeps the dialog open with an inline message at its top. The user can retry as often as they want; there is no lock-out. A remembered password that no longer works is ignored and the dialog of `ENC-F9` is shown. | [Proposed] |
| ENC-F11 | Cancelling the password dialog does not open the collection. Katalog stays in the same state as when a File-mode collection cannot be opened (file missing), so the user can open another collection. Nothing is written to the settings file or to the recent list. | [Proposed] |

### Remembering the password (OS password store)

| ID | Requirement | Status |
|----|-------------|--------|
| ENC-F12 | The password dialog (`ENC-F9`) and the encryption dialog (`ENC-F2`) offer a "Remember the password" checkbox, unchecked by default. When checked and the password is correct, the password is stored in the operating system's password store (KWallet / Secret Service on Linux, Credential Manager on Windows, Keychain on macOS), for this file only. | [Proposed] |
| ENC-F13 | When no OS password store is available, the checkbox is not shown, and Katalog asks every time. Katalog never falls back to storing the password anywhere else. | [Proposed] |
| ENC-F14 | When the open collection is encrypted and has a remembered password, Settings › Collection offers a "Forget the saved password" action that removes it from the OS password store. | [Proposed] |

### Status and removing the encryption

| ID | Requirement | Status |
|----|-------------|--------|
| ENC-F15 | Settings › Collection shows that the open collection is encrypted. | [Proposed] |
| ENC-F16 | When the open collection is encrypted, Settings › Collection shows a "Remove encryption…" action. It asks for the password again, writes a **new** unencrypted file chosen in a save-file dialog (proposed name: current name with an `_decrypted` suffix), and opens it, as in `ENC-F4` to `ENC-F6`. The encrypted file is never modified or deleted. | [Proposed] |

---

## Constructional requirements — *how it is built / limits / MUST-NOTs*

| ID | Requirement | Status |
|----|-------------|--------|
| ENC-C1 | Encryption uses **SQLCipher**, with its default settings (SQLCipher 4 defaults: no custom cipher, KDF or page-size pragma), so that *DB Browser for SQLite* opens the file with only the password (`ENC-O2`). | [Proposed] |
| ENC-C2 | Qt's `QSQLITE` driver cannot open SQLCipher files. A SQLCipher-capable Qt SQL driver is a **new library** and needs the maintainer's approval (CLAUDE.md). Before any implementation, a build spike must show it builds and ships on all release targets: Linux AppImage, Flatpak (Flathub), Windows, macOS. If any target fails, the feature is not built. | [Proposed] |
| ENC-C3 | Access to the OS password store (`ENC-F12`) uses one cross-platform library (candidate: QtKeychain, which covers KWallet/Secret Service, Windows and macOS). This is also a new library needing approval, and can be delivered after the rest (`ENC-F12` to `ENC-F14` are separable). | [Proposed] |
| ENC-C4 | The encryption password MUST NOT be written to the settings file (in particular not to `Settings/databasePassword`, which holds the Hosted password in plain text), the recent-collections list, logs, debug output or any file. It is held in memory only while the collection is open. | [Proposed] |
| ENC-C5 | No schema change and no migration. An encrypted collection holds exactly the same schema as an unencrypted one, and the schema migrations (`SpecVersions.md`) run on it unchanged after it is opened. Unencrypted collections, and existing 3.0 / beta settings files, are read unchanged. No new settings key is needed (`ENC-F8`). | [Proposed] |
| ENC-C6 | Opening with a key, encrypting and decrypting are done in `core/` (the File-mode connection in `Database`, and new helpers). Each `core/` change needs the maintainer's approval before it is written. The command line (`SpecCommandLine.md`) and the collection importer, which also open SQLite files, are covered by open question Q4. | [Proposed] |
| ENC-C7 | K2 gets no encryption feature. Opening an encrypted collection with K2 (or with a K3 build without SQLCipher) MUST fail with the existing "cannot open" path and MUST NOT modify the file. This must be verified, since K2 may try to create tables or migrate on an unreadable file. | [Proposed] |
| ENC-C8 | The SQLite WAL mode and pragmas set at connection (`core/database.cpp`) are kept. The `-wal` and `-shm` side files are encrypted by SQLCipher too. | [Proposed] |
| ENC-C9 | Every new user-visible string is proposed with its exact text and approved one by one before it is written, in requirement form (no "Please"). Messages follow the K3 channel rule: validation and wrong password → `Kirigami.InlineMessage`; loss warning and password entry → modal dialog; success → passive notification. | [Proposed] |

## Documentation requirements

| ID | Requirement | Status |
|----|-------------|--------|
| ENC-D1 | The K3 user page for the collection settings (EN, FR, CS) gets an "Encryption" section explaining: what is protected (the `.db` file only), how to encrypt, open, remember the password and remove the encryption. | [Proposed] |
| ENC-D2 | The section opens with a prominent warning admonition: **a lost password cannot be recovered by anyone, and the collection is then lost.** It recommends keeping the password in a password manager and keeping a backup copy of the collection. | [Proposed] |
| ENC-D3 | It states that the original unencrypted file stays on disk after encryption and must be deleted by the user (and removed from any cloud sync history) for the data to be protected. | [Proposed] |
| ENC-D4 | It explains how to open the encrypted file in *DB Browser for SQLite* (SQLCipher support, default settings, password only). | [Proposed] |
| ENC-D5 | It states what is **not** encrypted: Memory-mode files, Hosted collections, exports (SQLite and CSV), the settings file, and any other file written by Katalog. It advises closing Katalog before a cloud sync tool copies the file, so the `-wal` file is merged. | [Proposed] |

---

---

## PART B — HOSTED PASSWORD STORAGE

## Operational requirements — *why / for whom*

| ID | Requirement | Status |
|----|-------------|--------|
| HPW-O1 | A K3 user connecting to a Hosted collection can choose to keep its password out of the settings file, in the operating system's password store. | [Proposed] |
| HPW-O2 | A user who does not make that choice sees no change: the password stays in the settings file, and K2, K3 and the command line keep connecting as today. | [Proposed] |

## Functional requirements — *what the system does*

| ID | Requirement | Status |
|----|-------------|--------|
| HPW-F1 | The K3 Hosted form (Settings › Collection) shows a "Store the password in the system password store" checkbox below the password field, unchecked by default. When no system password store is available, the checkbox is not shown (same rule as `ENC-F13`). | [Proposed] |
| HPW-F2 | When the checkbox is checked and the connection succeeds, the password is saved in the system password store for this connection (host, port, database name, user name), and an empty value is written to `Settings/databasePassword` and to the `Recent/N/password` value of that connection's recent-collections entry. | [Proposed] |
| HPW-F3 | When the checkbox is unchecked and the connection succeeds, the password is written to the settings file as today, and any password saved in the system password store for this connection is removed from it. | [Proposed] |
| HPW-F4 | When K3 connects to a Hosted collection (startup, *Connect*, recent-collections entry) and the settings file holds no password for it, K3 uses the password saved in the system password store for this connection, if there is one. The Hosted form shows the checkbox checked for such a connection. | [Proposed] |
| HPW-F5 | If the system password store holds no password for the connection, or is not reachable, K3 connects with the settings-file value as today (empty password included); a failed connection is reported as today. | [Proposed] |
| HPW-F6 | Nothing is ever moved automatically. A password already in the settings file stays there until the user checks the box and connects (`HPW-F2`). | [Proposed] |

## Constructional requirements — *how it is built / limits / MUST-NOTs*

| ID | Requirement | Status |
|----|-------------|--------|
| HPW-C1 | Uses the same system-password-store library as `ENC-C3` (candidate QtKeychain): one new dependency for both parts, needing the maintainer's approval. Part B can be delivered before Part A. | [Proposed] |
| HPW-C2 | No new settings key, no schema change. Existing 3.0 settings files are read unchanged. A connection whose password is in the store is recognised by the store lookup, not by a flag in the settings file. | [Proposed] |
| HPW-C3 | Reading the store at connection touches `core/` (`Database` reads `Settings/databasePassword`, and the command line reads it too). Each `core/` change needs the maintainer's approval before it is written. Proposed: core accepts the password from the K3 UI layer instead of reading the store itself; the command line falls back to the store when the settings-file value is empty (open question Q6). | [Proposed] |
| HPW-C4 | K2 is unchanged. A user who opts in and then opens the same Hosted collection with K2 finds no password in the settings file; K2 behaves as it does today with an empty password. This is documented (`HPW-D1`). | [Proposed] |
| HPW-C5 | The password MUST NOT be written to logs or debug output, whichever storage is used. | [Proposed] |
| HPW-C6 | The checkbox label and any related message are new strings: each is proposed with its exact text and approved one by one before it is written (`ENC-C9`). | [Proposed] |

## Documentation requirements

| ID | Requirement | Status |
|----|-------------|--------|
| HPW-D1 | The K3 user page for the collection settings (EN, FR, CS) explains the option, where the password is then kept on each platform, that it is not the default, and that K2 cannot read a password kept in the system password store. | [Proposed] |

---

## Open questions

| # | Question | Proposal |
|---|----------|----------|
| Q1 | Should "Change password" be part of the first delivery? (SQLCipher supports re-keying a file in place.) | Not in the first delivery; encrypt / remove covers the need. |
| Q2 | Minimum password strength rule? | None; only non-empty and confirmed (`ENC-F3`). |
| Q3 | Offer encryption when creating a new collection (`SpecCollectionOpen.md`)? | Later; for now create, then encrypt. |
| Q4 | Command line (`SpecCommandLine.md`) and import from another collection (`SpecCollection.md`) on an encrypted file: refuse with an error, use a remembered password, or prompt in the terminal? | First delivery: use a remembered password if one exists, otherwise refuse with an error. Import from an encrypted source: refuse. |
| Q5 | Export of an encrypted collection (`SpecCollectionExport.md`) produces unencrypted output: warn before exporting? | Yes, a confirmation stating the export is not encrypted. |
| Q6 | Command line with a Hosted password kept in the system password store: read the store, or fail? | Read the store when the settings-file value is empty (`HPW-C3`). |

## Manual test charter

- **ENC-F1** — File mode: the action is shown; Memory and Hosted modes: it is not.
- **ENC-F2 / ENC-F3** — Password fields stay disabled until the warning is acknowledged. Empty password, then two different entries: the inline message blocks the action.
- **ENC-F4 / ENC-F5 / ENC-F6** — Encrypt: a new file is written, the original's size and date are unchanged, the new file is open, and the message about the original is shown. Cancel during progress: no partial file remains.
- **ENC-O2 / ENC-C1** — Open the encrypted file in *DB Browser for SQLite* with default SQLCipher settings and the password: tables are readable; edit a device name, close, reopen in Katalog: the change is visible.
- **ENC-F8 to ENC-F11** — Restart Katalog with the encrypted collection saved: the password is asked. Wrong password: inline message, retry works. Cancel: no collection open, settings and recent list unchanged. Repeat from Open and from the recent list.
- **ENC-F12 to ENC-F14** — Remember the password, restart: no prompt. Forget it, restart: prompt again. On a system without a password store: the checkbox is absent.
- **ENC-F16** — Remove encryption: a new plain file is written and opened; `sqlite3` opens it without a password; the encrypted file is unchanged.
- **ENC-C4** — After all the above, search the settings file and the log output for the password: not found.
- **ENC-C7** — Open the encrypted file with K2: the open fails and the file's checksum is unchanged.
- **HPW-O2 / HPW-F6** — With an existing settings file holding a Hosted password: K3 connects as before, and the file is unchanged.
- **HPW-F1 to HPW-F4** — Check the box and connect: `databasePassword` and the matching `Recent/N/password` are empty, and the store holds the password. Restart: K3 connects without asking, and the box shows checked. Open the recent entry: it connects.
- **HPW-F3** — Uncheck and connect: the password is back in the settings file and removed from the store.
- **HPW-F5** — Remove the password from the store by hand, restart: the connection fails as with an empty password today.
- **HPW-F1 (no store)** — On a system without a password store: the checkbox is absent.
- **HPW-C4** — After opting in, open the Hosted collection with K2: it behaves as with an empty password.
- **HPW-C5** — Search the log output for the password: not found.
