# Specifications

Every specification page lives in `docs_src/docs/development/`. This page is the
index: **new specifications are added here, not to the sidebar.**

A specification defines what Katalog is required to do. The code is never the
source of requirements — it may contain unauthorised or buggy behaviour. Where a
specification and the code disagree, the specification is what was agreed.

Since 3.2, Katalog 2 (K2) is no longer in the repository. Mentions of K2 in these
pages are historical and require no work on K2; what a row requires of Katalog 3, or
for collections saved by older versions, still applies. The K2 source is in the tag
`v3.1`.

| Page | Subject | Test plan |
|------|---------|-----------|
| [SpecAbout](SpecAbout.md) | ABOUT — VERSION AND SYSTEM INFORMATION | — |
| [SpecApplicationIcon](SpecApplicationIcon.md) | APPLICATION ICON AND DESKTOP INTEGRATION | — |
| [SpecApplicationIconBacklogNotes](SpecApplicationIconBacklogNotes.md) | APPLICATION ICON — RESEARCH NOTES | — |
| [SpecBacklogNotes](SpecBacklogNotes.md) | Backlog Notes | — |
| [SpecBackup](SpecBackup.md) | BACKUP | — |
| [SpecBackupLuckyBackupProfile](SpecBackupLuckyBackupProfile.md) | BACKUP — GENERATE LUCKYBACKUP PROFILE | — |
| [SpecCardsAndTables](SpecCardsAndTables.md) | CARDS, TABLES AND TREES — SHARED DISPLAY CONVENTIONS | — |
| [SpecCatalogChecksum](SpecCatalogChecksum.md) | CATALOG — FILE CHECKSUM | — |
| [SpecCatalogIncludeExclude](SpecCatalogIncludeExclude.md) | Spec: Catalog Include / Exclude Rules | — |
| [SpecCatalogMetadata](SpecCatalogMetadata.md) | CATALOG — FILE METADATA | — |
| [SpecCollection](SpecCollection.md) | SpecCollection — Import / Update across Collections (#750) | — |
| [SpecCollectionExport](SpecCollectionExport.md) | COLLECTION EXPORT — CONVERT A COLLECTION TO ANOTHER MODE | — |
| [SpecCollectionIdentity](SpecCollectionIdentity.md) | COLLECTION IDENTITY — NAMING COLLECTIONS IN THE K3 DRAWER | — |
| [SpecCollectionOpen](SpecCollectionOpen.md) | COLLECTION OPEN — FIRST RUN AND NEW DATABASE | — |
| [SpecComboBoxes](SpecComboBoxes.md) | COMBO BOXES — WIDTH AND DROP-DOWN LIST | — |
| [SpecCommandLine](SpecCommandLine.md) | COMMAND LINE — RUNNING KATALOG ACTIONS FROM A TERMINAL | — |
| [SpecDBSecurity](SpecDBSecurity.md) | DATABASE SECURITY — ENCRYPTED FILE COLLECTIONS AND HOSTED PASSWORD STORAGE | — |
| [SpecDeviceActiveStatus](SpecDeviceActiveStatus.md) | DEVICE Active Status | — |
| [SpecDeviceArchive](SpecDeviceArchive.md) | DEVICE Archive | — |
| [SpecDeviceComment](SpecDeviceComment.md) | DEVICE Comment | — |
| [SpecDeviceDuplicate](SpecDeviceDuplicate.md) | DEVICE Duplicate | — |
| [SpecDeviceStorageRoot](SpecDeviceStorageRoot.md) | DEVICE Storage Root | — |
| [SpecDevicesPage](SpecDevicesPage.md) | DEVICES PAGE — CARDS AND TABLE DISPLAY | — |
| [SpecDevicesSplit](SpecDevicesSplit.md) | DEVICES: Split a Catalog | — |
| [SpecExplore](SpecExplore.md) | EXPLORE — DIRECTORY TREE | — |
| [SpecHostedSecurity](SpecHostedSecurity.md) | HOSTED SECURITY — ONLY LOCAL OR PRIVATE-NETWORK SERVERS | — |
| [SpecIconButtons](SpecIconButtons.md) | ICON BUTTONS — TOOLTIPS ON ICON-ONLY BUTTONS | — |
| [SpecImportVVV2K](SpecImportVVV2K.md) | Feature Specification: VVV2K — Full Import of a VVV Database into Katalog | — |
| [SpecKeyboardShortcuts](SpecKeyboardShortcuts.md) | KEYBOARD SHORTCUTS | — |
| [SpecK3Deployment](SpecK3Deployment.md) | K3 DEPLOYMENT — QML MODULES AND PLATFORM INTEGRATION IN PACKAGED BUILDS | — |
| [SpecK3ParityGaps](SpecK3ParityGaps.md) | K3 PARITY GAPS — K2 FEATURES NOT YET IN K3 | — |
| [SpecLanguages](SpecLanguages.md) | LANGUAGES — INTERFACE LANGUAGE SELECTION | — |
| [SpecPageLayout](SpecPageLayout.md) | PAGE LAYOUT — SCROLLBAR MARGIN AND SECTION TITLES | — |
| [SpecMimeVerification](SpecMimeVerification.md) | MIME VERIFICATION — VERIFY MIME TYPES ON A CATALOG | — |
| [SpecOperationQueue](SpecOperationQueue.md) | OPERATION Queue | — |
| [SpecProgressReport](SpecProgressReport.md) | Progress Reporting | — |
| [SpecQualityCheck](SpecQualityCheck.md) | QUALITY Check | — |
| [SpecSearchDifferences](SpecSearchDifferences.md) | SEARCH DIFFERENCES | — |
| [SpecSearchDuplicates](SpecSearchDuplicates.md) | SEARCH DUPLICATES | — |
| [SpecSearchList](SpecSearchList.md) | SEARCH List as Input | — |
| [SpecSearchResults](SpecSearchResults.md) | SEARCH RESULTS | — |
| [SpecSearchResultsFilters](SpecSearchResultsFilters.md) | SEARCH RESULTS — QUICK FILTER AND CATALOGS FILTER | — |
| [SpecSelection](SpecSelection.md) | SELECTION — SELECTED DEVICE | — |
| [SpecSettingsPage](SpecSettingsPage.md) | SETTINGS PAGE — APPLICATION AND COLLECTION TABS | — |
| [SpecStorageIdentity](SpecStorageIdentity.md) | STORAGE Identity | [TestStorageIdentity](TestStorageIdentity.md) |
| [SpecTheme](SpecTheme.md) | Theme, colour derivation and icon size | — |
| [SpecTypography](SpecTypography.md) | TYPOGRAPHY — TEXT SIZE DERIVED FROM THE SYSTEM FONT | — |
| [SpecValidationRules](SpecValidationRules.md) | Form Validation Rules | — |
| [SpecVersionCheck](SpecVersionCheck.md) | VERSION CHECK — NEW VERSION AVAILABLE | — |
| [SpecVersions](SpecVersions.md) | Version Numbers | — |
| [SpecWindowGeometry](SpecWindowGeometry.md) | WINDOW GEOMETRY — SIZE AND POSITION OF THE K3 WINDOW | — |

---

## Conventions

- Requirement IDs use a per-page prefix (`STI-`, `DSR-`, `OPQ-`…) and are
  **permanent**: never renumbered, never reused, retired as `[Removed]` rather
  than deleted.
- Requirements are grouped as **Operational** (`-O`, why and for whom),
  **Functional** (`-F`, what the system does) and **Constructional** (`-C`,
  how it is built, and the MUST-NOTs).
- Each row carries a status: `[Implemented]` / `[Planned]` / `[Backlog]` /
  `[Removed]`. `[Implemented]` means that **the code exists**: it is set in the
  same job as the code. Testing and acceptance by the maintainer are followed in
  the GitHub issue, not here. `[Planned]` means approved, not coded yet.
- Approval, implementation and version are given **for each requirement only**: no
  status, implementation or version label on the page, and none in this index.
- Specification pages are **English only**.

Page design rules are in [Dev-Documentation](Dev-Documentation.md).
