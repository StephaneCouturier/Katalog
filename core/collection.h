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
// File Name:   collection.h
// Purpose:     Class/model for the collection (all contents including devices, catalogs, files)
// Description:
// Author:      Stephane Couturier
/////////////////////////////////////////////////////////////////////////////
*/

#ifndef COLLECTION_H
#define COLLECTION_H

#include "device.h"
#include <QAbstractTableModel>
#include <QDateTime>
#include <QFile>
#include <functional>
#include <QSqlQuery>
#include <QSqlError>
#include <QSqlRecord>
#include <QRegularExpression>

// One Quality Check result (SpecQualityCheck.md). Each row holds the check's
// columns in the order of its SELECT; checkNumber is the check's number in the spec.
// A non-empty error means the query failed and rows cannot be trusted as clean.
struct QualityCheckResult
{
    int checkNumber = 0;
    QList<QStringList> rows;
    QString error;
};

class Collection : public QObject
{
    Q_OBJECT

public:
    explicit Collection(QObject *parent = nullptr);

    //Main attributes
    QString appVersion; //current version of the app
    QString dbSchemaVersion;
    QString folder;
    QString settingsFilePath;

    //Settings file used by the application of version appVersion (window and command line)
    static QString resolveSettingsFilePath(const QString &appVersion);

    QString loadDatabaseSchemaVersion();
    void setDatabaseSchemaVersion();
    QString imageFolderPath;
    void loadImageFolderPath();
    void saveImageFolderPath();

    // Parameter names remembering the virtual holder devices (SpecSearchResults.md SRS-C8)
    static constexpr const char *SEARCH_RESULTS_DEVICE_PARAMETER = "search_results_device_id";
    static constexpr const char *RESULTS_COPY_DEVICE_PARAMETER   = "results_copy_device_id";

    /**
     * @brief Find or create the virtual device that holds generated catalogs
     *        (SpecSearchResults.md SRS-F14 / SRS-C8).
     *
     * The device is remembered by ID in the parameter table, so renaming it, or a
     * different interface language, never creates a second one. When no ID is
     * remembered, a Virtual device named displayName is adopted once (collections
     * made before this); otherwise one is created with that name. Memory mode saves
     * the device and parameter files.
     * @param parameterName One of the *_DEVICE_PARAMETER names above.
     * @param displayName   Translated name, used only to adopt or create.
     * @return The holder's device ID.
     */
    int getOrCreateHolderDevice(const QString &parameterName, const QString &displayName);

    /**
     * @brief Read-only: the holder device remembered under parameterName
     *        (SpecSearchResults.md SRS-C8). Never creates or adopts anything.
     * @param remembered Set to true when a parameter row exists, even if its
     *        device no longer does.
     * @return The holder's device ID, or 0 when none is remembered or it is gone.
     */
    int getHolderDeviceId(const QString &parameterName, bool *remembered = nullptr) const;

    //Database management
    QString databaseMode;
    QString databaseType;
    QString databaseHostName;
    QString databaseName;
    int     databasePort;
    QString databaseUserName;
    QString databasePassword;
    QString databaseFilePath;

    //File paths
    QString deviceFilePath;
    QString searchHistoryFilePath;
    QString storageFilePath;
    QString statisticsDeviceFileName;
    QString statisticsDeviceFilePath;
    QString parameterFilePath;
    QString tagFilePath;
    QString mappingFilePath;
    QString catalogFilterFilePath;
    void generateCollectionFilesPaths();
    void generateCollectionFiles();

    //File loading
    bool load();
    void clearDatabaseData();
    bool loadAllCatalogFiles(std::function<bool(int filesLoaded, int totalFiles, const QString &deviceName)> progressCallback = nullptr);
    void loadDeviceFileToTable();
    void loadCatalogFilesToTable();
    void loadStorageFileToTable();
    void loadStatisticsDeviceFileToTable();
    void loadParameterFileToTable();
    void loadSearchHistoryFileToTable();
    void loadTagFileToTable();
    void loadMappingFileToTable();
    void loadCatalogFilterFileToTable();

    //File saving
    void saveDeviceTableToFile();
    void saveStorageTableToFile();
    void saveStatiticsTableToFile();
    // Saves the current statistics of every device as a "snapshot" dated
    // dateTime, then writes the statistics file (Memory mode).
    // Memory mode: the file is rewritten from the statistics_device table, so
    // the caller must have loaded it (loadStatisticsDeviceFileToTable) or the
    // saved history is lost. Not done here: it would drop rows an update added
    // to the table but not yet written to the file.
    void recordDevicesSnapshot(const QDateTime &dateTime);
    void saveParameterTableToFile();
    void saveSearchHistoryTableToFile();
    void saveTagTableToFile();
    void saveMappingTableToFile();
    void saveCatalogFilterTableToFile();

    //Search history management
    void clearSearchHistory(const QString &connectionName);
    // Every saved search, newest first; one map per search, keyed by column name.
    QList<QVariantMap> loadSearchHistory();
    void keepLastSearchHistory(int count, const QString &connectionName);

    //File deleting
    enum DeleteCatalogResult {
        DeleteSuccess = 0,
        DeleteFailedToMoveToTrash = 1,
        DeleteInvalidPath = 2
    };

    DeleteCatalogResult deleteCatalogFile(Device *device);

    //Exclude directory management
    bool addExcludeDirectory(const QString &path);
    bool removeExcludeDirectory(const QString &path);
    QStringList getExcludeDirectories();

    //Quality check (SpecQualityCheck.md) - read-only, phase 1 reports only
    QList<QualityCheckResult> runQualityChecks();

    //Import source management
    QStringList getImportSourcePaths();

    //Tag CRUD
    bool createTag(const QString &name, const QString &path, const QString &type, const QDateTime &dateTime);
    bool deleteTag(int tagID);

    //Export operations
    bool exportAllToMemoryMode(const QString &exportFolder);
    bool exportAllCatalogFiles(const QString &outputFolder,
                               std::function<bool(int current, int total, const QString &catalogName)> progressCallback = nullptr);
    bool exportSingleCatalogFoldersFile(int catalogId, const QString &filePath);
    bool exportToSQLiteFile(const QString &filePath,
                            std::function<bool(int current, int total, const QString &tableName)> progressCallback = nullptr);

    //Data management
    bool insertPhysicalStorageGroup();
    // skipNetworkPaths: leave devices on network mounts untouched, so an
    // unreachable share cannot block the caller. Classification comes from the
    // mount listing alone and never touches the device path itself.
    // SpecDeviceActiveStatus.md DAS-C9 / DAS-C10.
    // Returns true when at least one device's active state changed.
    bool updateAllDeviceActive(bool skipNetworkPaths = false);
    // Signature of the currently mounted volumes' root paths. Compare successive
    // values to detect a mount or unmount without probing any device path.
    QString mountSignature() const;
    bool executeSplitBySubDirectory(Device *activeDevice);
    bool executeSplitByFileType(Device *activeDevice);

    /**
     * @brief Duplicate one Catalog with its content, or one Storage without its
     *        catalogs (SpecDeviceDuplicate.md).
     *
     * Only for devices of the Physical group. Nothing is scanned, and the totals
     * of the devices above are left as they are (DDU-F14, DDU-F17). Memory mode
     * also writes the copy's index files and saves the collection files.
     * @return The new device ID, or 0 on failure, in which case nothing of the
     *         copy remains (DDU-F16).
     */
    int duplicateDevice(int deviceId);

    enum CollectionFolderStatus {
        VALID_EMPTY,           // Empty folder - can create new collection
        VALID_MEMORY_MODE,     // Contains Memory mode files (CSV)
        VALID_FILE_MODE,       // Contains File mode auxiliary files
        INVALID_MEMORY_FILES,  // Contains Memory mode files but we're in File mode
        INVALID_FILE_FILES,    // Contains File mode files but we're in Memory mode
        INVALID_MIXED_DATA,    // Contains user/system data mixed with collection data
        INVALID_USER_DATA      // Contains user data, not a collection folder
    };

    CollectionFolderStatus validateCollectionFolder(const QString& folderPath, const QString& targetMode) const;
    QString getValidationMessage(CollectionFolderStatus status) const; // For UI messages

    void setConnectionName(const QString &name) { m_connectionName = name; }
    QString connectionName() const { return m_connectionName; }

private:
    QString m_connectionName = "defaultConnection";
    void applySplitResult(Device *activeDevice, const QList<Catalog*> &newCatalogs);
    Device* resolvePhysicalDevice(Device *activeDevice, Device &buffer);

};

#endif // COLLECTION_H
