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
 * /////////////////////////////////////////////////////////////////////////////
// Application: Katalog
// File Name:   backupmappingmanager.h
// Purpose:     Class for managing association 2 catalogs, one as source of backup, the other as target
// Description:
// Author:      Stephane Couturier
/////////////////////////////////////////////////////////////////////////////
*/
#ifndef BACKUPMAPPINGMANAGER_H
#define BACKUPMAPPINGMANAGER_H

#include "backupjob.h"

#include <QObject>
#include <QString>
#include <QList>
#include <QSqlQuery>
#include <QSet>

/**
 * @brief Represents a backup mapping with source and target information
 */
struct MappingInfo {
    // Order optimized to minimize padding
    qint64 sourceSize;
    qint64 targetSize;
    qint64 lastBackupSize;            // bytes transferred in the last completed run (0 = never run)
    QString mappingName;
    QString mappingType;
    QString sourceName;
    QString sourcePath;
    QString sourceDateUpdated;
    QString targetName;
    QString targetPath;
    QString targetDateUpdated;
    QString lastBackupDate;          // timestamp of the last completed run (empty = never run)
    int mappingId;
    int sourceDeviceId;
    int sourceFileCount;
    int targetDeviceId;
    int targetFileCount;
    bool sourceActive;
    bool targetActive;
    bool strictCopy;                  // true (default) = keep every occurrence of a file, compared at its own place; false = dedup (skip if name+size exists anywhere in target)
    ConflictMode conflictMode;        // how to handle files that exist in target but differ
    bool sourceDrive;                 // false (default) = 'Catalog' mode (use index); true = 'Drive' mode (full filesystem walk, requires connected source)
    bool includeEmptyDirs;            // true (default) = replicate directories that hold no entry at all; false = create only directories that hold something (SpecBackup.md BKP-F17)
    bool flat;                        // Results links only: false (default) = full hierarchy (BKP-F33); true = flat (BKP-F38); stored as mapping_target_structure (BKP-C21)

    MappingInfo()
        : sourceSize(0)
        , targetSize(0)
        , lastBackupSize(0)
        , mappingId(-1)
        , sourceDeviceId(-1)
        , sourceFileCount(0)
        , targetDeviceId(-1)
        , targetFileCount(0)
        , sourceActive(false)
        , targetActive(false)
        , strictCopy(true)
        , conflictMode(ConflictMode::RenameOldest)
        , sourceDrive(false)
        , includeEmptyDirs(true)
        , flat(false)
    {}
};

/**
 * @brief Aggregated statistics for a set of mappings
 */
struct MappingTotals {
    int totalMappings;
    qint64 totalSourceSize;
    qint64 totalTargetSize;
    qint64 totalSizeDifference;
    double totalSizeDifferencePercentage;
    int totalSourceFileCount;
    int totalTargetFileCount;
    int totalFileCountDifference;
    double totalFileCountDifferencePercentage;
    double averageSizeDifferencePercentage;
    double averageFileCountDifferencePercentage;

    MappingTotals()
        : totalMappings(0)
        , totalSourceSize(0)
        , totalTargetSize(0)
        , totalSizeDifference(0)
        , totalSizeDifferencePercentage(0.0)
        , totalSourceFileCount(0)
        , totalTargetFileCount(0)
        , totalFileCountDifference(0)
        , totalFileCountDifferencePercentage(0.0)
        , averageSizeDifferencePercentage(0.0)
        , averageFileCountDifferencePercentage(0.0)
    {}
};

/**
 * @brief Filter criteria for backup mappings
 */
struct MappingFilter {
    enum FilterType {
        None,           // No filter (all mappings)
        SourceDevice,   // Filter by source device and its children
        TargetDevice    // Filter by target device and its children
    };

    FilterType type;
    int deviceId;
    QString mappingType;  // "Backup" or "Archive"
    // Leaves out the links whose source or target is archived (DAR-F11). Off unless asked.
    bool hideArchived = false;

    MappingFilter()
        : type(None)
        , deviceId(-1)
        , mappingType("Backup")
    {}

    MappingFilter(FilterType t, int devId, const QString& mType = "Backup")
        : type(t)
        , deviceId(devId)
        , mappingType(mType)
    {}
};

/**
 * @brief A single row of backup preview data for CSV export
 */
struct BackupPreviewRow {
    QString status;
    QString fileName;
    QString folderPath;
    qint64  fileSize = 0;
};

/**
 * @brief Backend manager for backup mappings
 */
class BackupMappingManager : public QObject
{
    Q_OBJECT

public:
    explicit BackupMappingManager(const QString& connectionName,
                                  QObject *parent = nullptr);

    // Query methods
    QList<int> getAllMappingIds();
    QList<int> getFilteredMappingIds(const MappingFilter& filter);
    QList<MappingInfo> getAllMappings();
    QList<MappingInfo> getFilteredMappings(const MappingFilter& filter);
    MappingInfo getMappingById(int mappingId);

    // Changes
    bool createMapping(const QString &name, const QString &type,
                       int sourceId, int targetId,
                       bool strictCopy, const QString &conflictMode,
                       bool sourceDrive, bool includeEmptyDirs,
                       bool flat = false);
    bool updateMapping(int mappingId,
                       const QString &name, const QString &type,
                       int sourceId, int targetId,
                       bool strictCopy, const QString &conflictMode,
                       bool sourceDrive, bool includeEmptyDirs,
                       bool flat = false);
    bool deleteMapping(int mappingId);
    bool invertMapping(int mappingId);
    // Record the result of a completed backup/archive run (date + bytes transferred).
    bool setLastBackup(int mappingId, const QString &dateTime, qint64 size);

    // Catalog content helpers (used by backup comparison)
    QSet<QString> getCatalogFilePaths(int catalogExternalId) const;
    int           getCatalogFileCount(int catalogExternalId) const;

    // Statistics
    int getMappingCount();
    int getFilteredMappingCount(const MappingFilter& filter);
    MappingTotals calculateTotals(const MappingFilter& filter);

    // Export
    static QString exportPreviewToCsv(const QList<BackupPreviewRow> &rows,
                                      const QString &collectionFolder);

    // Table display — builds and executes the full display query (all columns + diffs + time diff)
    // Returns an executed QSqlQuery ready for QSqlQueryModel::setQuery()
    QSqlQuery executeTableDisplayQuery(const MappingFilter& filter);

    // Query building (for UI compatibility)
    QString buildMappingQuery(const MappingFilter& filter);

signals:
    void mappingsLoaded(int count);
    void error(const QString& message);

private:
    QString buildSelectFromJoin();   // SELECT … FROM device_mapping dm JOIN device … (no WHERE)
    QString buildBaseQuery();        // buildSelectFromJoin() + WHERE dm.mapping_type = :mapping_type
    QString buildFilterClause(const MappingFilter& filter);
    void bindFilterParameters(QSqlQuery& query, const MappingFilter& filter);
    MappingInfo parseMappingFromQuery(const QSqlQuery& query);

    QString m_connectionName;
};

#endif // BACKUPMAPPINGMANAGER_H
