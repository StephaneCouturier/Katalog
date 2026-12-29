# Version Numbers

## **Summary**

Katalog uses THREE different version numbers for different purposes:

| Version | Scope | Purpose | Updated When |
|---------|-------|---------|--------------|
| **Application Version** | Global | Running app version | Never (read-only) |
| **DB Schema Version** | Per database | Database structure | When schema changes |
| **Catalog Data Version** | Per catalog | Catalog data format | When catalog data migrated |

**Key Rule:** `catalog_app_version` should reflect the DATA FORMAT VERSION, not just which app created it.

A catalog is "v2.8" when its data includes all v2.8 fields, regardless of when it was created.

---

### 1. Application Version

**What it is:** The version of the Katalog application currently running

**Where it's stored:** 
- CMake: `KATALOG_VERSION_STRING` from `src/version.h.in`
- Runtime: `collection->appVersion` loaded at startup

**Value:** `"2.8"`, `"2.9"`, etc.

**Purpose:** 
- Displayed in "About" dialog
- Used to check for updates
- Reference for feature compatibility

**Updated:** Never (it's the current running version)

---

### 2. Database Schema Version

**What it is:** The version of the database structure (tables, columns, indexes)

**Where it's stored:** 
- Database: `parameter` table, `parameter_name = 'version'`
- Runtime: `collection->dbSchemaVersion`

**Value:** `"2.6"`, `"2.8"`, etc.

**Purpose:**
- **Triggers database migrations** in `runDatabaseMigrations()`
- Ensures database structure matches application requirements
- ONE-TIME migration per database

**Updated:** When database structure changes requiring migration

**Examples:**
- v2.6 → v2.8: Add columns to `file` table (`file_extension`, `file_type`, `mime_type`, etc.)
- Future: Add new tables, indexes, or columns

**Migration Trigger:**
```cpp
if (currentSchemaVersion < "2.8") {
    qDebug() << "Running database migration to 2.8...";
    Database::runMigration_2_8(m_connectionName);
    collection->dbSchemaVersion = "2.8";
    collection->setDatabaseSchemaVersion();
}
```

---

### 3. Catalog Data Format Version
(`catalog->appVersion` / `catalog_app_version`)

**What it is:** The version of the data format WITHIN each catalog

**Where it's stored:**
- Database: `catalog` table, `catalog_app_version` column (one per catalog)
- Memory: `.idx` file header
- Runtime: `catalog->appVersion`

**Value:** `"2.6"`, `"2.8"`, etc.

**Purpose:**
- **Definition:** Indicates to which database schema version the catalog is compliant and mandatory fields are populated in the catalog's files
- **Triggers catalog-specific migrations** when loading old `.idx` files
- **Shows catalog compatibility** in Devices/Catalog list (column 30, when "Display Full Table" is checked)

**Updated:** 
1. When a new Catalog is created (set to current app version)
2. When old Catalog is loaded and migrated

**Examples:**
- Catalog created in v2.6: `catalog_app_version = "2.6"`
  - Files have: `file_name`, `file_size`, etc. (6 columns)
  - Files DON'T have: `file_extension`, `file_type`, `mime_type`, metadata fields

- Catalog updated to v2.8: `catalog_app_version = "2.8"`
  - Database hase: All v2.6 fields PLUS new fields (28 columns)
  - Files have: `file_extension`, `file_type`, `mime_type` populated
  - Files MAY have: metadata fields (if `includeMetadata != "None"`)

**Migration Trigger:**
```cpp
// When loading .idx file
bool needsMigration = (appVersion < "2.8");
if (needsMigration) {
    // Convert 6-column format to 28-column format
    // Populate file_extension, file_type, mime_type from file names
    appVersion = "2.8";
    saveCatalogToFile();  // Save in new format
}
```

---

## **Relationship Between Versions**

```
Application v2.8
├─ Database Schema v2.8     (ONE per database)
│  └─ Ensures: file table has 28 columns
│
└─ Catalog A: v2.6          (ONE per catalog)
│  └─ Files: 6 columns, needs migration
│
└─ Catalog B: v2.8          (ONE per catalog)
   └─ Files: 28 columns, fully migrated
```

**Key Insight:** A database can have schema v2.8 but contain both:
- Old catalogs (v2.6 format) - need per-catalog migration
- New catalogs (v2.8 format) - already migrated

---

## **Use Cases**

### Use Case 1: User Upgrades from v2.6 to v2.8

**Initial State:**
- Application: v2.6
- Database Schema: v2.6
- Catalog A: v2.6 (in-memory `.idx` file, 6 columns)
- Catalog B: v2.6 (in-memory `.idx` file, 6 columns)

**User Actions:**
1. Install Katalog v2.8
2. Open collection

**What Happens:**
```
Step 1: Database Migration (ONE TIME)
├─ Detect: dbSchemaVersion (2.6) < appVersion (2.8)
├─ Run: Database::runMigration_2_8()
│  └─ Add columns to file/filetemp tables
├─ Update: collection->dbSchemaVersion = "2.8"
└─ Save to parameter table

Step 2: First Catalog Load (PER CATALOG)
├─ User searches or opens Catalog A
├─ Detect: catalog->appVersion (2.6) < current (2.8)
├─ Load .idx file (6 columns)
├─ Convert on-the-fly to 28 columns
│  └─ file_extension, file_type, mime_type = derived from filename
│  └─ All metadata fields = NULL
├─ Update: catalog->appVersion = "2.8"
└─ Save .idx file in new format

Step 3: Catalog Update (PER CATALOG)
├─ User updates Catalog A
├─ Step 8a: migrateMimeTypesForExistingFiles()
│  └─ Populate file_extension, file_type, mime_type for ALL files
├─ Step 9: Extract metadata (if enabled)
└─ [MISSING] Update: catalog->appVersion = "2.8"
```

**Final State:**
- Application: v2.8
- Database Schema: v2.8 ✓
- Catalog A: v2.8 ✓ (fully migrated)
- Catalog B: v2.6 (not yet loaded/used)

---

### Use Case 2: User Creates New Catalog in v2.8

**Actions:**
1. Click "Create New Catalog"
2. Select source path
3. Start creation

**What Happens:**
```
Step 1: Catalog Creation
├─ Scan filesystem
├─ Insert files with ALL fields populated:
│  ├─ file_extension, file_type, mime_type ✓
│  └─ metadata fields (if includeMetadata enabled) ✓
├─ Set: catalog->appVersion = collection->appVersion  // "2.8"
└─ Save catalog
```

**Result:**
- Catalog created with `catalog_app_version = "2.8"`
- All files have complete v2.8 format
- No migration needed

---

### Use Case 3: Display Catalog Version in UI

**Location:** Devices/Catalog list, column 30 (shown when "Display Full Table" is checked)

**Purpose:** User can see which catalogs are fully migrated

**Display:**
```
Name          | Type    | Files  | Size    | Updated    | App Version
--------------|---------|--------|---------|------------|-------------
Music Library | Catalog | 43,000 | 250 GB  | 2025-01-15 | 2.8         ✓
Photo Archive | Catalog | 12,000 | 180 GB  | 2024-11-20 | 2.6         ⚠️
```

**Interpretation:**
- **v2.8:** Catalog fully migrated, all features available
- **v2.6:** Catalog needs update to use new features (search by file type, metadata)

---

## **Current Implementation Status**


Helper Method in Catalog
```cpp
// In catalog.h
public:
    bool hasFilesNeedingMigration() const;
```

 Update Version After Operations Complete
```cpp
// In catalog.cpp - loadCatalogFileListToTable()
if (catalogWasMigrated) {
    qDebug() << "Catalog migrated, saving to v2.8 format...";
    appVersion = "2.8";  // Already doing this
    
    if (saveCatalogToFile("Memory", collectionFolder)) {
        qDebug() << "Catalog successfully saved in v2.8 format";
    }
    
    // NEW: After saving, check if migration is 100% complete
    if (!hasFilesNeedingMigration() && appVersion < "2.8") {
        appVersion = "2.8";
        saveCatalog();  // Update database
        qDebug() << "✓ Catalog fully migrated to v2.8";
    }
}
```

 Update After Search-Triggered Migration
```cpp
// In catalog.cpp - migrateCatalogFieldsForSearch()
// ... existing migration code ...

db.commit();
qDebug() << "Migration completed:" << processed << "/" << filesToMigrate;

// NEW: Check if this completed the migration
if (!hasFilesNeedingMigration() && appVersion < "2.8") {
    appVersion = "2.8";
    saveCatalog();
    qDebug() << "✓ Catalog fully migrated to v2.8 via search";
}
```

 Update After Update-Triggered Migration
 
 After Update-Triggered Migration
 
 SearchJobStoppable::searchFilesInCatalog
 ```cpp
                // Emit finished signal
                emit searchProgress(-3);

                qDebug() << "Migration completed";

                if (!device->catalog->hasFilesNeedingMigration() && device->catalog->appVersion < "2.8") {
                    device->catalog->appVersion = "2.8";
                    device->catalog->saveCatalog();
                    qDebug() << "✓ Catalog fully migrated to v2.8 via search";
                }
```

---

## **Compatibility with older versions**

What happens when a collection that has been opened by Katalog 3.0 is opened
again with an older application: Katalog 2.12 or earlier, or the K2 2.13 binary
published alongside the 3.0 betas. This section
states facts and risks; it does not add a requirement. The release notes link to
the user-facing list below.

### Schema number at release: 3.0

Decided by the user before this section was written, recorded here on
2026-09-27:

- **2.13 is only the beta working number** of the schema. At release, the target
  schema number is **3.0**.
- **Everyone runs the full 2.12 → 3.0 migration**, including beta testers whose
  databases are already stamped 2.13.
- **Consequence for development:** every migration step written during the
  2.13 cycle MUST be idempotent — it must run safely on a database already
  stamped 2.13, where some or all of its changes are already present (for
  example `SpecStorageIdentity.md` `STI-C16`, `STI-C17`, `STI-C19` and `STI-C20`, removing columns
  that a beta database may or may not still have). The migration is
  `Database::runMigration_3_0`. During the beta cycle it ran on every open with
  the stamp kept at 2.13.
- **Switched to 3.0 on 2026-10-14** (release preparation): the migration now
  runs only when the stored schema is older than 3.0, and stamps **3.0**. New
  collections are created at 3.0. A database already stamped 3.0 no longer
  runs it, so any step added to `runMigration_3_0` after this date does not
  reach it; later schema changes need a new versioned migration.

### Schema changes 2.12 → 3.0

The steps of `Database::runMigration_3_0` (`core/database.cpp`), checked against
the table definitions of tag `v2.12.1` on 2026-10-15. Every step is skipped when
its change is already present.

| Change | Table / column | Note |
|---|---|---|
| Added | `device.device_comment` (TEXT) | Free comment per device (`SpecDeviceComment.md`) |
| Added | `storage.storage_user_id` (NUMERIC, default 0) | Storage ID written on the physical disk, separate from the internal key `storage_id`; back-filled from `storage_id` (`SpecStorageIdentity.md` `STI-C4`, `STI-F9`) |
| Added | `device_mapping.mapping_include_empty_dirs` (INTEGER, default 1) | Backup option; default 1 keeps the previous behaviour (`SpecBackup.md` `BKP-F17`, `BKP-C9`) |
| Reset | `device.device_order` set to 0 | Never populated before; the device tree then sorts by name within each group |
| Removed | `catalog.catalog_name`, `catalog.catalog_storage`, `storage.storage_name` | Copies of the device name (`STI-C13`, `STI-C16`, `STI-C17`). SQLite: `catalog` is rebuilt, because `catalog_name` carries a UNIQUE constraint |
| Removed | `catalog.catalog_source_path`, `catalog.catalog_source_path_is_active`, `storage.storage_path` | `device.device_path` and `device_active` are the only path and flag (`STI-C19`) |
| Removed | `catalog.catalog_file_count`, `catalog.catalog_total_file_size`, `storage.storage_total_space`, `storage.storage_free_space`, `storage.storage_location` | The device holds totals and space; `storage_location` was never read (`STI-C20`) |
| Removed | `search.search_location`, `search.search_storage`, `search.search_catalog` | Never given a value / pre-2.6 scope, replaced by `selected_device_ID_list` |
| Dropped | Tables `statistics_catalog`, `statistics_storage`, `virtual_storage`, `virtual_storage_catalog`, `device_catalog` | v1.22 tables, unused since 2.0 |

- `device_mapping.mapping_source_collection` is also ensured by the migration,
  but it already exists in the 2.12 schema: not a change.
- **Memory mode:** file formats are unchanged; the storage "Name" column of
  `storage.csv` and the `<catalogStorage>` line of each `.idx` are written empty.
- Collections older than 2.6 are expected to be opened with 2.12 first.

### Schema changes 3.0 → 3.1

Decided by the user 2026-12-22: **3.1 gets a schema migration**, the first after 3.0,
for the flat choice of results links (`SpecBackup.md` `BKP-F38`, `BKP-C21`).

- **New versioned migration.** `runMigration_3_0` is frozen and runs only on schemas
  older than 3.0, so the change goes in a new migration (`runMigration_3_1`), called
  by `DatabaseManager::runMigrations` after the 3.0 step when the stored schema is
  older than 3.1. Each of its steps is skipped when its change is already present.
- **Schema number.** A collection that runs it is stamped **3.1**; new collections
  are created at **3.1** with the column in their table definition. A 2.12 or older
  collection runs 2.12 → 3.0 and then 3.0 → 3.1 in the same open.
- **Development rule for the 3.1 cycle.** The 3.1 migration has not shipped, so,
  as in the 2.13 cycle, any further 3.1 schema step goes into `runMigration_3_1`
  and MUST be harmless to repeat, until 3.1 is released; after that it is frozen in
  turn.

| Change | Table / column | Note |
|---|---|---|
| Added [Planned] | `device_mapping.mapping_target_structure`, text, default `Mirror` (`Mirror` = full hierarchy, `SameFolder` = flat) | Added by `Database::runMigration_3_1` (gated `< 3.1`, skipped when the column exists, stamps 3.1); in `getSQLCreateTableDeviceMapping`. Default = full hierarchy, so existing links are unchanged with no data rewrite; read only by `ResultsCopy` / `ResultsArchive` links (`BKP-C21`) |
| Added [Planned] | `catalog.catalog_source_type`, text, default `Folder` (`Folder` or `SearchResults`) | What a catalog is made from; stored, never shown (`SpecSearchResults.md` `SRS-C10`). Added by `Database::runMigration_3_1` (column skipped when it exists), which then sets `SearchResults` for catalogs whose device path is `EXPORT`, then empties that path (harmless to repeat); in `getSQLCreateTableCatalog` |

- **Replaces `mapping_flat`** (INTEGER 0/1), which only 3.1 development builds created
  (decided by the user 2026-12-27, issue #840). Collections already stamped 3.1 by such a
  build get no carry-over code: they need a manual step.
- **Memory mode:** `device_mapping.csv` gains field 12, the text value, after
  `include_empty_dirs`; absent (files written by 3.0 or older) or unknown → `Mirror`.
- **New collections** (`Collection` load of an empty folder) are stamped 3.1.
- **Collection import** keeps the flat choice; a source collection older than 3.1
  (no column) gives full hierarchy, through a fallback query.
- **3.0 opening a 3.1 collection.** 3.0 has no newer-schema guard (see the open
  option below): it opens a 3.1 collection silently and does not change the stamp.
  In File / Hosted mode it never names the new column, so links it creates get the
  default and flat links keep their value. In Memory mode, any 3.0 save of the
  mapping file writes it without the new field, so **flat links revert to full
  hierarchy** (same pattern as risk 4 below). Accepted by the user 2026-12-22, with a
  release note.

**Catalog source type** (`catalog_source_type`, decided by the user 2026-12-27):

- **Memory mode:** one more `.idx` header line, `<catalogSourceType>`, after `<catalogID>`.
  3.0 reads the 13 headers before it by position and ignores it; it drops the line if it
  rewrites the file. Line absent → `EXPORT` in the `<catalogSourcePath>` header means
  `SearchResults`, any other path `Folder`. When the device file is loaded, a Catalog path
  `EXPORT` becomes empty.
- **CSV export** writes this line, and the `<catalogIncludeSubDir>` line it was leaving out.
- **Collection import** keeps the value; a source collection without the column derives it
  from the path, `EXPORT` meaning `SearchResults`. An `EXPORT` path is imported as empty.
- **Empty path.** `SearchResults` catalogs have an empty device path; the placeholder
  `EXPORT` is no longer stored. Empty is normal with `SearchResults`, an error with `Folder`.
- **File path repair** (`SRS-C11`). `runMigration_3_1` sets `file_full_path` =
  `file_folder_path` + `/` + `file_name` for the files of `SearchResults` catalogs whose
  `file_full_path` equals `file_folder_path` (3.0 saved it without the file name). Harmless
  to repeat; no schema change.
- **Collections already stamped 3.1 by a development build** get no carry-over code. Memory
  collections need nothing. File and Hosted collections need one manual step, either:
  - set the stored schema version back to `3.0` in the `parameter` table, so that the 3.1
    migration runs again at the next opening; or
  - run the SQL:

    ```sql
    ALTER TABLE catalog ADD COLUMN catalog_source_type TEXT DEFAULT 'Folder';
    UPDATE catalog SET catalog_source_type = 'SearchResults'
     WHERE catalog_id IN (SELECT device_external_id FROM device
                           WHERE device_type = 'Catalog' AND device_path = 'EXPORT');
    UPDATE device SET device_path = '' WHERE device_type = 'Catalog' AND device_path = 'EXPORT';
    ```

    The last line must stay last: the one before it finds the catalogs by that path.

- **Accepted limit:** a results catalog created by 3.0 or K2 in a File or Hosted collection
  already at 3.1 is stored as `Folder` with the path `EXPORT`, so 3.1 does not recognise it as
  search results.
- **Accepted costs when 3.0 opens a 3.1 collection:** 3.0 recognises these catalogs by the path
  `EXPORT`, so it offers *Unassign* instead of *Delete* for them. In Memory mode, if 3.0 rewrites
  such a catalog's `.idx`, the type line is lost and 3.1 no longer recognises the catalog as
  search results.

### Schema changes 3.1 → 3.2

Decided by the maintainer 2026-12-29, for archiving a device (`SpecDeviceArchive.md`, #162).

- **New versioned migration.** `runMigration_3_1` is frozen. `runMigration_3_2` runs after it
  when the stored schema is older than 3.2, and stamps **3.2**. New collections are created
  at **3.2**. A 2.12 collection reaches 3.2 in one open.
- **Development rule for the 3.2 cycle.** Any further 3.2 schema step goes into
  `runMigration_3_2` and MUST be harmless to repeat, until 3.2 is released; it is then frozen.
  A collection already stamped 3.2 by a development build does not run a step added later:
  it needs a manual step.

| Change | Table / column | Note |
|---|---|---|
| Added [Implemented] | `device.device_archived`, number, default 0 (`1` = archived) | Added by `Database::runMigration_3_2` (skipped when it exists); in `getSQLCreateTableDevice`. Every existing device stays current (`DAR-C2`, `DAR-C3`) |

- **Memory mode:** the device file gains a last column, `archived`, after `comment`. Absent
  (files written by 3.1 or older) → not archived (`DAR-C4`).
- **Collection import** keeps the state of newly imported devices; a source without the
  column gives not archived. Updating a device already imported does not change its state.
- **Command line.** A command upgrades the collection as the window does (`CLI-C7`), so the
  first 3.2 command on a 3.1 collection migrates it.
- **3.1 opening a 3.2 collection.** 3.1 has no newer-schema guard: it opens it silently and does
  not change the stamp. In File / Hosted mode it never names the column, so the state is kept,
  but not applied: archived devices count as current and can be updated. In Memory mode, any
  3.1 save of the device file drops the state. To be stated in the release notes.

### Facts (verified by code reading, 2026-09-27)

- **2.12 has no newer-schema check.** The released 2.12 (tag `v2.12.1`,
  `core/databasemanager.cpp` `runMigrations`) only migrates schemas *older*
  than itself. It opens a 2.13 collection silently, and writes back only the
  columns it knows.
- **One core library, one migration.** The K2 built from the current tree
  (released together with 3.0) and K3 3.0 share the same core library and the
  same migration dispatcher. Both run the same unconditional column guards on
  open: `ensureDeviceCommentColumn`, `ensureStorageUserIdColumn`,
  `ensureMappingIncludeEmptyDirsColumn`, `ensureMappingSourceCollectionColumn`,
  and both run without `storage.storage_name` and `catalog.catalog_storage`,
  which the 2.12 → 3.0 migration drops (`SpecStorageIdentity.md` `STI-C13`,
  `STI-C16`). K2's only raw UI writes on these tables (storage update in
  `qt_widgets/mainwindow_tab_device_pr.cpp`, backup mapping insert in
  `qt_widgets/mainwindow_tab_backup.cpp`) include the 2.13 columns. So that K2
  and 3.0 can be used alternately on the same collection.
- **The K2 2.13 binary published with 3.0 beta2 is an older application.** It
  predates the column removal and names `storage_name` / `catalog_storage` in
  its SQL, exactly like 2.12 — see risk 5.
- **2.12 cannot be patched.** Anything that protects a collection from an older
  application must already be in that older application.

**Open option, not decided:** a newer-schema guard (refuse, or open read-only,
a collection whose schema is newer than the application) would protect
collections from *future* older versions only — for example a 3.x collection
opened by 3.0. It cannot protect against 2.12.

### Technical risks — a 3.0 collection used with K2 2.12 or older, or with the K2 2.13 beta2 binary

| # | What is lost or wrong | Modes | Triggered when | Severity |
|---|---|---|---|---|
| 1 | `device_order`: 2.12 inserts devices with an uninitialised `device_order`, so the device tree can show them in the wrong order | All | 2.12 creates a device | Low — known; guidance is acceptable |
| 2 | `storage_user_id`: 2.12's `storage.csv` writer has no UserID column (`v2.12.1` `core/collection.cpp` `saveStorageTableToFile`). On reopen in 2.13/3.0 the loader falls back to `storage_id` (`core/collection.cpp` ~745), so user-edited Storage IDs are lost | Memory | Any 2.12 save of the storage table (create, rename or update a storage) | High — the Storage ID is the number written on the physical disk |
| 2b | Storages created by 2.12 get `storage_user_id` = 0 (column default) | File / Hosted | 2.12 creates a storage | Medium |
| 3 | `device_comment`: 2.12's `device.csv` writer has 14 columns and no comment, so all device comments are lost | Memory | Any 2.12 save of the device table (nearly every device action) | High |
| 4 | `mapping_include_empty_dirs`: 2.12's backup mapping writer lacks it, so the setting reverts to its default 1 (replicate empty folders) | Memory | 2.12 saves backup mappings | Medium |
| 5 | `storage_name` / `catalog_storage` (`STI-C16`), `catalog_name` (`STI-C17`), `storage_path` / `catalog_source_path` / `catalog_source_path_is_active` (`STI-C19`), and `catalog_file_count` / `catalog_total_file_size` / `storage_total_space` / `storage_free_space` / `storage_location` (`STI-C20`), and `search.search_location`, `search.search_storage`, `search.search_catalog` (user decisions 2026-09-29) are removed by the 2.12 → 3.0 migration. K2 ≤ 2.12 and the K2 2.13 binary published with beta2 name these columns in their SQL, so storage details fail to load, catalogs fail to load, and creating a storage, creating a catalog or saving a catalog fails | File / Hosted | Opening the collection after the 3.0 migration | High — accepted by the user: no return from K3 3.0 to older K2, expected for a major version |
| 5b | Memory-mode file formats are unchanged, so these applications still open the collection; but the storage "Name" column of `storage.csv` and the `<catalogStorage>` line of each `.idx` are written empty by 3.0. 2.12's Collection Import resolves a catalog's storage by `catalog_storage` → `storage_name` (`v2.12.1` `core/collectionimporter.cpp` ~1260-1290), so importing from such a collection finds no storage row | Memory | An older application imports from a collection saved by 3.0 | Low-medium |

### What this means for users

This is the list the release notes link to. Plain language, one entry per risk
above.

- If you use Katalog 2.12 or older and you add a device, then the new device can
  appear in the wrong place in the device list. *(risk 1)*
- If you use Katalog 2.12 or older with a collection saved in memory mode and you
  create, rename or edit a storage device, then the Storage ID numbers you
  entered are replaced by internal numbers. *(risk 2)*
- If you use Katalog 2.12 or older with a collection saved in a database file or
  on a database server and you create a storage device, then that storage device
  has no Storage ID. *(risk 2b)*
- If you use Katalog 2.12 or older with a collection saved in memory mode and you
  change almost anything about your devices, then all device comments are
  lost. *(risk 3)*
- If you use Katalog 2.12 or older with a collection saved in memory mode and you
  save your backup settings, then every backup goes back to copying empty
  folders. *(risk 4)*
- If you use Katalog 2.12 or older, or the Katalog 2.13 published with the 3.0
  beta, with a collection saved in a database file or on a database server
  after Katalog 3.0 opened it, then storage details and catalogs do not load,
  and creating a storage device or a catalog, or saving a catalog, fails. *(risk 5)*
- If you use Katalog 2.12 or older, or the Katalog 2.13 published with the 3.0
  beta, and you import from a collection saved in memory mode by Katalog 3.0,
  then the storage device details of the imported catalogs can be
  missing. *(risk 5b)*

- If a collection was last opened with a Katalog version older than 2.6, then
  it needs to be opened once with Katalog 2.12 before Katalog 2.13 or 3.0: only
  2.12 converts the device selection saved in its search history. *(pre-2.6
  collections)*

**Why (pre-2.6 collections).** Before 2.6 a search history entry recorded its
scope as storage and catalog names (`search.search_storage`,
`search.search_catalog`); 2.6 introduced `selected_device_ID_list`, and K2's
upgrade step `migrateExistingSearchDeviceData_2_6` converted old entries. That
step and both columns are removed in 3.0 (user decision 2026-09-29), so only
2.12 can still convert such a collection.

**Recommendation:** a collection opened with Katalog 3.0 is best used only with
Katalog 3.0, or the Katalog 2 released together with it, from then on, and a
backup copy of it is needed before it is opened with an older version.

---
