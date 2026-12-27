/*LICENCE
    This file is part of Katalog

    Copyright (C) 2020, the Katalog Development team

    Author: Stephane Couturier (Symbioxy)

    Katalog is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation; either version 2 of the License, or
    (at your option) any later version.

    Katalog is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with Katalog; if not, write to the Free Software
    Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
*/
/*FILE DESCRIPTION
/////////////////////////////////////////////////////////////////////////////
// Application: Katalog
// File Name:   backupjob.h
// Purpose:     Result structures for backup operations
// Description: Defines BackupReport, the output of BackupJobStoppable,
//              mirroring the categories shown in the Backup Preview.
// Author:      Stephane Couturier
/////////////////////////////////////////////////////////////////////////////
*/
#ifndef BACKUPJOB_H
#define BACKUPJOB_H

#include "catalogdifferenceengine.h"
#include <QDateTime>
#include <QList>
#include <QStringList>

/**
 * @brief How the backup executor handles files that already exist in the target
 *        but differ from the source (conflicts).
 *
 * Stored as TEXT in device_mapping.mapping_conflict_mode (migration 2.12).
 * String values: "Skip", "RenameOldest" — same pattern as device_type.
 *
 * Only Skip and RenameOldest are implemented (v1).
 * Overwrite and RenameAlways are defined for the backlog and must not be used yet.
 */
enum class ConflictMode {
    Skip          = 0,  ///< Report the conflict, leave target untouched (safe default).
    RenameOldest  = 1,  ///< If source is newer: rename the target file with a datetime
                        ///< stamp (stem_YYYYMMDD-HHmmss.ext), then copy the source.
                        ///< If target is newer or same date: skip (protect newer target).
    // Overwrite   = 2,  ///< (backlog) Source always wins — overwrite target silently, no rename.
    // RenameAlways= 3,  ///< (backlog) Always rename target + copy source, regardless of date.
};

/// Stored value of device_mapping.mapping_target_structure (SpecBackup.md BKP-C21)
inline QString targetStructureToString(bool flat)
{
    return flat ? QStringLiteral("SameFolder") : QStringLiteral("Mirror");
}

/// True (flat) only for "SameFolder"; anything else, absent included, is Mirror
inline bool targetStructureIsFlat(const QString &s)
{
    return s == QLatin1String("SameFolder");
}

inline QString conflictModeToString(ConflictMode mode)
{
    switch (mode) {
    case ConflictMode::RenameOldest: return QStringLiteral("RenameOldest");
    case ConflictMode::Skip:
    default:                         return QStringLiteral("Skip");
    }
}

inline ConflictMode conflictModeFromString(const QString &s)
{
    if (s == QLatin1String("RenameOldest")) return ConflictMode::RenameOldest;
    return ConflictMode::Skip;
}

/**
 * @brief Report produced after a backup run.
 *
 * Categories mirror the Backup Preview:
 *   copied    — files successfully copied from source to target (new files)
 *   renamed   — target renamed as stem_YYYYMMDD-HHmmss.ext, source copied (RenameOldest mode)
 *   conflicts — files that exist in target but differ and were NOT handled; skipped
 *   errors    — files that could not be copied (I/O error, permission, rename failure, …)
 *
 * "Already in target" (skipped) is not re-listed here; the count can be
 * derived as (total source files) - copied - renamed - conflicts - errors.
 */
/**
 * @brief Why a Results Copy file could not be copied (SpecBackup.md BKP-F35).
 * The UI layer turns the reason into its translated text.
 */
enum class UnavailableReason {
    FolderNotFound,   ///< The file's source folder does not exist (device not connected, folder moved)
    FileNotFound,     ///< The folder exists but the file no longer does
};

struct UnavailableFile {
    DifferenceFileEntry entry;
    UnavailableReason   reason = UnavailableReason::FileNotFound;
};

/**
 * @brief Full-hierarchy form of an absolute source folder (SpecBackup.md BKP-F33).
 *
 * Leading slashes are removed and a Windows drive "X:" becomes the folder "X", so the
 * result can be appended under a target folder:
 *   "/media/USB/Photos"  -> "media/USB/Photos"
 *   "C:/Users/me/Photos" -> "C/Users/me/Photos"
 *   "//server/share/x"   -> "server/share/x"
 * The one rule shared by the Results Copy comparison and copy job (BKP-C19).
 */
QString fullHierarchyFolder(const QString &absoluteFolder);

/**
 * @brief Date of a catalogued file, from its stored date text (SpecBackup.md BKP-F38).
 *
 * Accepts the catalog format "yyyy/MM/dd hh:mm:ss" and ISO dates (drive walks).
 * Returns an invalid QDateTime when the text cannot be read.
 */
QDateTime catalogFileDate(const QString &dateText);

/**
 * @brief Name given to an incoming file of a flat Results link when its name is taken
 *        (SpecBackup.md BKP-F38, BKP-C22).
 *
 * attempt 1: "name_YYYYMMDD-HHmmss.ext" from the source file's modification date;
 * attempt 2, 3, ...: "name_YYYYMMDD-HHmmss_2.ext", "..._3.ext".
 * The one rule shared by the flat comparison (resume) and the copy job.
 */
QString flatRenamedFileName(const QString &fileName, const QDateTime &sourceDate, int attempt = 1);

struct RenamedCopy {
    DifferenceFileEntry entry;     ///< the source file
    QString             newName;   ///< its name in the target (SpecBackup.md BKP-F38)
};

struct BackupReport {
    QList<DifferenceFileEntry> copied;      // Backup mode: copy succeeded
    QList<DifferenceFileEntry> moved;       // Archive mode: copy + source delete succeeded
    QList<DifferenceFileEntry> renamed;     // archived old target + replaced with source
    QList<DifferenceFileEntry> conflicts;   // exist in target but differ — skipped
    QStringList                errors;      // "<path>: <reason>"
    QList<UnavailableFile>     unavailable; // Results Copy: source missing, not copied (BKP-F35)
    QList<RenamedCopy>         renamedCopies; // flat Results link: copied or moved under a new name (BKP-F38)
    qint64                     totalBytesCopied = 0;
    bool                       wasCancelled     = false;

    int copiedCount()    const { return copied.size();    }
    int movedCount()     const { return moved.size();     }
    int renamedCount()   const { return renamed.size();   }
    int conflictCount()  const { return conflicts.size(); }
    int errorCount()     const { return errors.size();    }
    int unavailableCount() const { return unavailable.size(); }
    int renamedCopyCount() const { return renamedCopies.size(); }
};

/**
 * @brief Result of a pre-execution disk space evaluation for a backup/archive operation.
 *
 * Produced by evaluateBackupSpace(). The UI layer uses this to decide whether to
 * block execution (Insufficient), ask for confirmation (Low), or proceed silently (OK).
 */
enum class BackupSpaceStatus {
    OK,           ///< Enough space with comfortable headroom.
    Low,          ///< Enough space but headroom is below the safety threshold.
    Insufficient, ///< Not enough space — operation would likely fail mid-way.
    Unknown,      ///< Could not determine available space (remote FS, invalid path, …).
};

struct BackupSpaceCheck {
    BackupSpaceStatus status    = BackupSpaceStatus::Unknown;
    qint64            available = -1;  ///< Bytes available on the target filesystem.
    qint64            required  =  0;  ///< Bytes the operation needs on the target.
};

/**
 * @brief Evaluate whether the target has sufficient space for a backup/archive run.
 *
 * Takes the available bytes already obtained from Storage::availableSpace() and the
 * planned file lists, computes the required bytes (including RenameOldest overhead),
 * then classifies the result.
 *
 * @param availableBytes  Bytes available on target — pass Storage::availableSpace(targetPath).
 * @param filesToCopy     Files that will be written to the target (new files).
 * @param fileConflicts   Conflict files (only relevant when conflictMode == RenameOldest).
 * @param conflictMode    Determines whether conflict files also consume space.
 * @param lowThreshold    Headroom below which status is Low (default 512 MB).
 */
BackupSpaceCheck evaluateBackupSpace(
    qint64 availableBytes,
    const QList<DifferenceFileEntry> &filesToCopy,
    const QList<DifferenceFileEntry> &fileConflicts,
    ConflictMode conflictMode,
    qint64 lowThreshold = 512LL * 1024 * 1024);

#endif // BACKUPJOB_H
