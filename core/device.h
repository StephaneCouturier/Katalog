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
// File Name:   device.h
// Purpose:     Class/model for the devices (virtual, storage, or catalogs)
// Description:
// Author:      Stephane Couturier
/////////////////////////////////////////////////////////////////////////////
*/
#ifndef DEVICE_H
#define DEVICE_H

#include <QVariant>
#include <QSqlQuery>

#include "storage.h"
#include "catalog.h"

// Column index constants for the device tree QStandardItemModel.
// Must stay in sync with the rowItems construction in mainwindow_tab_device_pr.cpp.
namespace DeviceTreeColumns {
    // Common fields
    constexpr int NAME          = 0;
    constexpr int TYPE          = 1;
    constexpr int IS_ACTIVE     = 2;
    constexpr int DEVICE_ID     = 3;
    constexpr int PARENT_ID     = 4;
    constexpr int EXTERNAL_ID   = 5;
    constexpr int FILE_COUNT    = 6;
    constexpr int FILE_SIZE     = 7;
    constexpr int USED_SPACE    = 8;
    constexpr int FREE_SPACE    = 9;
    constexpr int TOTAL_SPACE   = 10;
    constexpr int DATE_UPDATED  = 11;
    constexpr int PATH          = 12;
    constexpr int GROUP_ID      = 13;
    // Columns 14-23 are empty Storage-padding rows
    // Catalog-specific fields
    constexpr int CATALOG_FILE_TYPE      = 24;
    constexpr int CATALOG_HIDDEN         = 25;
    constexpr int CATALOG_METADATA       = 26;
    constexpr int CATALOG_CHECKSUM       = 27;
    constexpr int CATALOG_PARENT_STORAGE = 28;
    constexpr int CATALOG_IS_FULL        = 29;
    constexpr int CATALOG_DATE_LOADED    = 30;
    constexpr int CATALOG_APP_VERSION    = 31;
    constexpr int CATALOG_FILE_PATH      = 32;
}

class Device
{

public:
    //Attributes  
        //Saved
        int ID = 0;
        int parentID = 0;
        QString name;
        QString type;
        int externalID = 0;
        QString path;
        qint64 totalFileSize = 0;
        qint64 totalFileCount = 0;
        qint64 totalSpace = 0;
        qint64 freeSpace = 0;
        int groupID = 0;
        int order = 0;
        // Free-text note the user can attach to any device type (SpecDeviceComment.md).
        // Storage keeps its own Comment 1/2/3 in addition to this one.
        QString comment;
        QDateTime dateTimeUpdated;

        //Contents
        Storage *storage = new Storage;
        Catalog *catalog = new Catalog;

        QList<int> deviceIDList;
        struct deviceListRow { int ID; QString type; bool archived = false; };
        QVector<deviceListRow> deviceListTable;
        QList<Device> subDevices;

        //States
        bool hasSubDevice;
        bool active;
        // The device_active value as read by loadDevice(), so updateActiveState()
        // can skip the UPDATE when the probe agrees with what is already stored
        // (SpecDeviceActiveStatus.md DAS-C11). Invalid when the device was not
        // loaded from a row, in which case the write happens unconditionally.
        bool activeStored      = false;
        bool activeStoredValid = false;

        // Kept as a record outside the current collection (SpecDeviceArchive.md).
        // Read here, written only on insert: saveDevice() leaves it out (DAR-C12).
        bool archived = false;

    //Structures
        // Error codes for device operations
        enum DeleteResult {
            DeleteSuccess = 0,
            DeleteCancelled = 1,
            DeleteHasSubDevices = 2,
            DeleteError = 3
        };

        // Structure for delete operation result
        struct DeleteOperationResult {
            DeleteResult result;
            QString errorMessage;
            QString confirmationMessage; // For UI to display confirmation dialog
            bool needsConfirmation;
        };

        // Structure for update operation progress callbacks
        struct UpdateCallbacks {
            std::function<void()> onStartUpdate;
            std::function<void()> onFinishUpdate;
            std::function<bool(const QString&)> onConfirmation; // Returns true if user confirms
        };

    //Methods
        void loadDevice(QString connectionName);

        void verifyHasSubDevice(QString connectionName);
        bool verifyDeviceNameExists();
        bool verifyParentDeviceExistsInPhysicalGroup();
        bool verifyStorageExternalIDExists();
        /**
         * True when another storage already carries this user number.
         * @param excludeStorageId the storage being saved, so it never matches itself.
         * Advisory only: a duplicate warns, it does not block (STI-F5).
         */
        static bool storageUserIDExists(int userID, int excludeStorageId,
                                        const QString &connectionName);
        bool verifyDeviceHasSourceMapping();
        bool verifyDeviceHasTargetMapping();
        void getIDFromDeviceName();
        // Returns true when the stored device_active was changed, so callers
        // can tell an activation that found something from one that did not
        // (SpecDeviceActiveStatus.md DAS-O4).
        bool updateActiveState(QString connectionName);

        void updateNumbersFromChildren();
        void updateParentsNumbers();
        // Archive (true) or restore a Catalog or Storage, on all its rows (SpecDeviceArchive.md
        // DAR-F3). False when not allowed: DAR-F16, DAR-F32.
        bool setArchived(bool value);
        void getCatalogStorageID();
        void generateDeviceID();
        void insertDevice();
        void saveDevice();
        // Keeps a catalog's synced copies of its name (file_catalog, Memory .idx
        // file name) equal to the device name after a rename; call it after saveDevice() (SpecStorageIdentity.md STI-F14).
        void writeNameCopies(const QString &databaseMode);
        void saveStatistics(QDateTime dateTime, QString requestSource);
        void setActiveFromString(const QString& activeStr);

        DeleteOperationResult deleteDevice(bool askConfirmation = true,
                                           const UpdateCallbacks* callbacks = nullptr);

        // Static assign/unassign operations
        static bool isCatalogAssigned(int catalogExternalId, int parentDeviceId, const QString &connectionName);
        static int generateNextDeviceID(const QString &connectionName);
        static bool assignCatalogToDevice(Device *catalogDevice, Device *parentDevice, const QString &connectionName);
        static bool assignStorageToDevice(Storage *storage, int parentDeviceId, const QString &connectionName);
        static bool unassignFromDevice(int deviceID, int deviceParentID, const QString &connectionName);
        static int     getMaxHierarchyDepth(const QString &connectionName);
        static QString getDevicePath(int deviceId, const QString &connectionName);
        // Returns the ID of the first Storage-type descendant of a Virtual device
        static int getFirstStorageDescendantId(int virtualDeviceId, const QString &connectionName);
        // Returns heap-allocated active Catalog devices in scope (caller owns pointers).
        // scopeDeviceId == 0 → all catalogs; otherwise → catalog descendants of that device.
        static QList<Device*> getActiveCatalogList(const QString &connectionName, int scopeDeviceId = 0);

        // Flat DFS-ordered device tree — single canonical query used by all UI consumers.
        // scopeDeviceId == 0 → full tree from root; otherwise → subtree rooted at that device.
        struct DeviceTreeNode {
            int     id             = 0;
            int     parentId       = 0;
            int     level          = 0;
            int     groupId        = 0;
            int     externalId     = 0;
            QString name;
            QString type;
            QString path;
            qint64  totalFileSize  = 0;
            qint64  totalFileCount = 0;
            qint64  totalSpace     = 0;
            qint64  freeSpace      = 0;
            bool    isActive       = false;
            bool    isArchived     = false;
            QString dateUpdated;
            QString comment;
            QString catalogSourceType;     // Catalog::SOURCE_*; empty for other types (SRS-C10)
        };
        static QList<DeviceTreeNode> loadDeviceTree(const QString &connectionName,
                                                    int scopeDeviceId = 0);

        /**
         * @brief Update storage information only (no catalog processing)
         * Simple storage update for initialization and basic operations
         * @param statisticsRequestSource Source identifier for statistics
         * @return QList<qint64> Results in same format as updateDevice for compatibility
         */
        QList<qint64> updateStorageOnly(const QString& statisticsRequestSource);

        struct StorageRootReplaceResult {
            int catalogsUpdated = 0;
            int filesUpdated    = 0;
            int foldersUpdated  = 0;
        };

        StorageRootReplaceResult replaceStorageRootInIndexes(
            const QString& oldRoot,
            const QString& newRoot,
            const QString& connectionName,
            const QString& databaseMode,
            const QString& collectionFolder);

        void setConnectionName(const QString &name) { m_connectionName = name; }
        QString connectionName() const { return m_connectionName; }

private:
        QString m_connectionName = "defaultConnection";
        void loadSubDeviceList(QString connectionName);

};

#endif // DEVICE_H
