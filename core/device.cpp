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
// File Name:   device.cpp
// Purpose:     class to manage devices
// Description:
// Author:      Stephane Couturier
/////////////////////////////////////////////////////////////////////////////
*/

#include "device.h"
#include "database.h"
#include <QSqlError>
#include <QCoreApplication>
#include <qelapsedtimer.h>
#include <QDir>
#include <QFileInfo>
#include <QMutex>

void Device::loadDevice(QString connectionName){
    QElapsedTimer totalTimer;
    totalTimer.start();

    // Cleared up front: this object is reused across devices in loops, and a
    // row that is not found must not leave the previous device's stored value
    // behind for updateActiveState() to compare against (DAS-C11).
    activeStoredValid = false;
    archived = false;
    QElapsedTimer stepTimer;
    stepTimer.start();
    bool useTimerForDebug = false;

    m_connectionName = connectionName;

    QSqlDatabase db = QSqlDatabase::database(connectionName);
    if (!db.isOpen()) {
        return;
    }
    QSqlQuery query(db);
    QString querySQL = QLatin1String(R"(
                            SELECT  device_id,
                                    device_parent_id,
                                    device_name,
                                    device_type,
                                    device_external_id,
                                    device_path,
                                    device_total_file_size,
                                    device_total_file_count,
                                    device_total_space,
                                    device_free_space,
                                    device_group_id,
                                    device_order,
                                    device_comment,
                                    device_active,
                                    device_archived
                            FROM  device
                            WHERE device_id =:device_id
                        )");

    query.prepare(querySQL);
    query.bindValue(":device_id", ID);

    if(useTimerForDebug){
    }

    if (query.exec()) {
        if (query.next()) {
            parentID    = query.value(1).toInt();
            name        = query.value(2).toString();
            type        = query.value(3).toString();
            externalID  = query.value(4).toInt();
            path        = query.value(5).toString();
            totalFileSize  = query.value(6).toLongLong();
            totalFileCount = query.value(7).toLongLong();
            totalSpace  = query.value(8).toLongLong();
            freeSpace   = query.value(9).toLongLong();
            groupID     = query.value(10).toInt();
            order       = query.value(11).toInt();
            comment     = query.value(12).toString();
            // Remember what is already stored so updateActiveState() can skip a
            // no-op UPDATE (DAS-C11).
            activeStored      = query.value(13).toBool();
            activeStoredValid = true;
            archived          = query.value(14).toBool();
        } else if (ID !=0){
            qWarning() << "WARNING: DEBUG: loadDevice query failed, no record found for device_id" << ID;
        }
    } else {
        qWarning() << "WARNING: DEBUG: loadDevice query execution failed:" << query.lastError().text();
        return;
    }


    // Get active state
    updateActiveState(connectionName);

    //Load storage values
    if(type == "Storage"){
        storage->ID = externalID;
        storage->setConnectionName(connectionName);
        storage->loadStorage(connectionName);
        storage->name = name;   // the device name is the only name (STI-C13)
        storage->path = path;
        storage->totalSpace = totalSpace;
        storage->freeSpace  = freeSpace;
    }
    if(useTimerForDebug){
        stepTimer.restart();
    }

    //Load catalog values
    if(type == "Catalog"){
        catalog->ID = externalID;
        catalog->setConnectionName(connectionName);
        catalog->loadCatalog();
        if (catalog->includeMetadata == "false") {
            catalog->includeMetadata = Catalog::METADATA_NONE;
        }
        catalog->name = name;
        catalog->sourcePath = path;
        catalog->fileCount = totalFileCount;
        catalog->totalFileSize = totalFileSize;
    }
    if(useTimerForDebug){
        stepTimer.restart();
    }

    //Load sub-device list
    loadSubDeviceList(connectionName);

    if(useTimerForDebug){
        stepTimer.restart();
    }

    //Update states
    verifyHasSubDevice(connectionName);
    if(useTimerForDebug){
        stepTimer.restart();
    }
}

void Device::loadSubDeviceList(QString connectionName)
{
    //Get catalog data based on filters
    //Generate SQL query from filters
    QSqlQuery queryLoadSubDeviceList(QSqlDatabase::database(connectionName));
    QString queryLoadSubDeviceListSQL;

    //Prepare Query
    if(type !="All"){
        queryLoadSubDeviceListSQL  = QLatin1String(R"(
                                    SELECT
                                        device_id, device_type, device_archived
                                    FROM device
                                    WHERE device_id IN (
                                    WITH RECURSIVE hierarchy AS (
                                        SELECT device_id
                                        FROM device
                                        WHERE device_id = :device_id
                                        UNION ALL
                                        SELECT t.device_id
                                        FROM device t
                                        JOIN hierarchy h ON t.device_parent_id = h.device_id
                                    )
                                    SELECT device_id
                                    FROM hierarchy )
                                    AND device_id != :device_id
                            )");
    }
    else{
        queryLoadSubDeviceListSQL  = QLatin1String(R"(
                                    SELECT
                                        device_id, device_type, device_archived
                                    FROM device
                            )");
    }

    //Execute query
    queryLoadSubDeviceList.prepare(queryLoadSubDeviceListSQL);
    queryLoadSubDeviceList.bindValue(":device_id",        ID);
    queryLoadSubDeviceList.bindValue(":device_parent_id", ID);
    queryLoadSubDeviceList.exec();

    subDevices.clear();
    deviceIDList.clear();
    deviceListTable.clear();
    while (queryLoadSubDeviceList.next()) {
        deviceIDList<<queryLoadSubDeviceList.value(0).toInt();
        // Complete on purpose: each caller decides whether to skip archived ones (DAR-C5)
        deviceListTable.append({queryLoadSubDeviceList.value(0).toInt(),
                                queryLoadSubDeviceList.value(1).toString(),
                                queryLoadSubDeviceList.value(2).toBool()});
    }
}

void Device::getCatalogStorageID(){
    //Retrieve device_parent_id for an item in the physical group
    QSqlQuery queryGetCatalogStorageID(QSqlDatabase::database(m_connectionName));
    QString queryGetCatalogStorageIDSQL = QLatin1String(R"(
                    WITH RECURSIVE find_special AS
                        (SELECT device_id, device_parent_id, device_name
                        FROM device WHERE device_id = 1

                        UNION ALL

                        SELECT vs.device_id, vs.device_parent_id, vs.device_name
                        FROM device AS vs
                        INNER JOIN find_special AS fs ON vs.device_parent_id = fs.device_id)
                    SELECT device_id
                    FROM find_special
                    WHERE device_name = :name
                )");
    queryGetCatalogStorageID.prepare(queryGetCatalogStorageIDSQL);
    queryGetCatalogStorageID.bindValue(":name", name);

    if (queryGetCatalogStorageID.exec()) {
        if (queryGetCatalogStorageID.next()) {
            ID = queryGetCatalogStorageID.value(0).toInt();
        } else {
            qWarning() << "WARNING: getCatalogStorageID failed, no record found for device_name" << name;
        }
    } else {
        qWarning() << "WARNING: DEBUG: getCatalogStorageID query execution failed:" << queryGetCatalogStorageID.lastError().text();
    }
}

void Device::generateDeviceID()
{//Generate new ID
    if(ID==0){
        QSqlQuery queryGenerateDeviceID(QSqlDatabase::database(m_connectionName));
        QString queryGenerateDeviceIDSQL;
        queryGenerateDeviceIDSQL = QLatin1String(R"(
                            SELECT MAX(device_id)
                            FROM device
                        )");
        queryGenerateDeviceID.prepare(queryGenerateDeviceIDSQL);
        queryGenerateDeviceID.exec();
        queryGenerateDeviceID.next();
        ID = queryGenerateDeviceID.value(0).toInt() + 1;
    }
}

void Device::insertDevice()
{//Insert device in table

    QSqlQuery queryInsertDevice(QSqlDatabase::database(m_connectionName));
    QString queryInsertDeviceSQL;
    queryInsertDeviceSQL = QLatin1String(R"(
                            INSERT INTO device(
                                        device_id,
                                        device_parent_id,
                                        device_name,
                                        device_type,
                                        device_path,
                                        device_external_id,
                                        device_total_file_size,
                                        device_total_file_count,
                                        device_total_space,
                                        device_free_space,
                                        device_group_id,
                                        device_order,
                                        device_comment,
                                        device_archived)
                            VALUES(
                                        :device_id,
                                        :device_parent_id,
                                        :device_name,
                                        :device_type,
                                        :device_path,
                                        :device_external_id,
                                        :device_total_file_size,
                                        :device_total_file_count,
                                        :device_total_space,
                                        :device_free_space,
                                        :device_group_id,
                                        :device_order,
                                        :device_comment,
                                        :device_archived)
                                )");
    queryInsertDevice.prepare(queryInsertDeviceSQL);
    queryInsertDevice.bindValue(":device_id", ID);
    queryInsertDevice.bindValue(":device_parent_id", parentID);
    queryInsertDevice.bindValue(":device_name",name);
    queryInsertDevice.bindValue(":device_type", type);
    queryInsertDevice.bindValue(":device_path", path);
    queryInsertDevice.bindValue(":device_external_id", externalID);
    queryInsertDevice.bindValue(":device_total_file_size", totalFileSize);
    queryInsertDevice.bindValue(":device_total_file_count", totalFileCount);
    queryInsertDevice.bindValue(":device_total_space", totalSpace);
    queryInsertDevice.bindValue(":device_free_space", freeSpace);
    queryInsertDevice.bindValue(":device_group_id", groupID);
    queryInsertDevice.bindValue(":device_order", order);
    queryInsertDevice.bindValue(":device_comment", comment);
    queryInsertDevice.bindValue(":device_archived", archived ? 1 : 0);
    queryInsertDevice.exec();
}

bool Device::verifyDeviceNameExists()
{
    QSqlQuery query(QSqlDatabase::database(m_connectionName));
    QString querySQL = QLatin1String(R"(
                                    SELECT COUNT(*)
                                    FROM   device
                                    WHERE  device_name = :device_name
                                )");

    query.prepare(querySQL);
    query.bindValue(":device_name", name);

    if (!query.exec() and ID !=0) {
        qWarning() << "WARNING: DEBUG: Error executing verifyDeviceNameExists:" << query.lastError().text();
        return false;
    }

    query.next();
    return query.value(0).toInt() > 0;
}

bool Device::verifyParentDeviceExistsInPhysicalGroup()
{
    QSqlQuery query(QSqlDatabase::database(m_connectionName));
    QString querySQL = QLatin1String(R"(
                                    SELECT COUNT(*)
                                    FROM   device
                                    WHERE  device_id = :device_id
                                    AND device_group_id = 0
                                )");

    query.prepare(querySQL);
    query.bindValue(":device_id", parentID);

    if (!query.exec()) {
        qWarning() << "WARNING: DEBUG: Error executing verifyDeviceNameExists:" << query.lastError().text();
        return false;
    }

    query.next();
    return query.value(0).toInt() > 0;
}

void Device::verifyHasSubDevice(QString connectionName)
{
    QSqlQuery queryVerifyChildren(QSqlDatabase::database(connectionName));
    QString queryVerifyChildrenSQL = QLatin1String(R"(
                                SELECT COUNT(*)
                                FROM device
                                WHERE device_parent_id=:device_parent_id
                            )");
    queryVerifyChildren.prepare(queryVerifyChildrenSQL);
    queryVerifyChildren.bindValue(":device_parent_id", ID);
    queryVerifyChildren.exec();
    queryVerifyChildren.next();

    if(queryVerifyChildren.value(0).toInt()>0){
        hasSubDevice = true;
    }
    else
        hasSubDevice = false;
}

bool Device::storageUserIDExists(int userID, int excludeStorageId,
                                 const QString &connectionName)
{
    // 0 means "no number written on this disk yet" and never counts as a clash.
    if (userID == 0)
        return false;

    QSqlQuery query(QSqlDatabase::database(connectionName));
    query.prepare(QLatin1String(R"(
        SELECT COUNT(storage_id)
        FROM   storage
        WHERE  storage_user_id = :user_id
          AND  storage_id     != :exclude_id
    )"));
    query.bindValue(":user_id",    userID);
    query.bindValue(":exclude_id", excludeStorageId);
    if (!query.exec() || !query.next())
        return false;
    return query.value(0).toInt() > 0;
}
//----------------------------------------------------------------------
bool Device::verifyStorageExternalIDExists()
{
    QSqlQuery queryExternalID(QSqlDatabase::database(m_connectionName));
    QString queryExternalIDSQL = QLatin1String(R"(
                                SELECT COUNT(device_external_id)
                                FROM device
                                WHERE device_external_id=:device_external_id
                                AND device_type ='Storage'
                            )");
    queryExternalID.prepare(queryExternalIDSQL);
    queryExternalID.bindValue(":device_external_id", externalID);
    queryExternalID.exec();
    queryExternalID.next();
    return queryExternalID.value(0).toInt() > 0;
}

bool Device::verifyDeviceHasSourceMapping()
{
    QSqlQuery query(QSqlDatabase::database(m_connectionName));
    query.prepare("SELECT COUNT(*) FROM device_mapping WHERE mapping_device_source_id = :deviceId");
    query.bindValue(":deviceId", ID);

    if (!query.exec()) {
        return false;
    }

    if (query.next()) {
        int count = query.value(0).toInt();
        return count > 0;
    }

    return false;
}

bool Device::verifyDeviceHasTargetMapping()
{
    QSqlQuery query(QSqlDatabase::database(m_connectionName));
    query.prepare("SELECT COUNT(*) FROM device_mapping WHERE mapping_device_target_id = :deviceId");
    query.bindValue(":deviceId", ID);

    if (!query.exec()) {
        return false;
    }

    if (query.next()) {
        int count = query.value(0).toInt();
        return count > 0;
    }

    return false;
}

void Device::getIDFromDeviceName()
{
    QSqlQuery queryIDFromDeviceName(QSqlDatabase::database(m_connectionName));
    QString queryIDFromDeviceNameSQL = QLatin1String(R"(
                                SELECT device_id
                                FROM device
                                WHERE device_name=:device_name
                            )");
    queryIDFromDeviceName.prepare(queryIDFromDeviceNameSQL);
    queryIDFromDeviceName.bindValue(":device_name", name);
    queryIDFromDeviceName.exec();
    queryIDFromDeviceName.next();

    ID = queryIDFromDeviceName.value(0).toInt();
}

void Device::saveDevice()
{//Update database with device values
    QSqlQuery query(QSqlDatabase::database(m_connectionName));
    QString querySQL = QLatin1String(R"(
                            UPDATE  device
                            SET     device_name =:device_name,
                                    device_parent_id =:device_parent_id,
                                    device_external_id =:device_external_id,
                                    device_path =:device_path,
                                    device_group_id =:device_group_id,
                                    device_total_file_size =:device_total_file_size,
                                    device_total_file_count =:device_total_file_count,
                                    device_total_space =:device_total_space,
                                    device_free_space =:device_free_space,
                                    device_group_id =:device_group_id,
                                    device_date_updated =:device_date_updated,
                                    device_order=:device_order,
                                    device_comment=:device_comment
                            WHERE   device_id=:device_id
                        )");
    query.prepare(querySQL);
    query.bindValue(":device_id", ID);
    query.bindValue(":device_name", name);
    query.bindValue(":device_parent_id", parentID);
    query.bindValue(":device_external_id", externalID);
    query.bindValue(":device_path", path);
    query.bindValue(":device_group_id", groupID);
    query.bindValue(":device_total_file_size", totalFileSize);
    query.bindValue(":device_total_file_count", totalFileCount);
    query.bindValue(":device_total_space", totalSpace);
    query.bindValue(":device_free_space", freeSpace);
    query.bindValue(":device_group_id", groupID);
    query.bindValue(":device_date_updated", dateTimeUpdated.toString("yyyy-MM-dd hh:mm:ss"));
    query.bindValue(":device_order", order);
    // Full-row UPDATE: a caller that saves a Device it did not fully load would
    // blank the comment. Every caller must loadDevice() first (SpecDeviceComment.md).
    // device_archived is left out on purpose: a Device loaded before the state
    // changed would write the old one back (SpecDeviceArchive.md DAR-C12).
    query.bindValue(":device_comment", comment);
    query.exec();
}

void Device::writeNameCopies(const QString &databaseMode)
{
    if (type != "Catalog")
        return;

    catalog->setConnectionName(m_connectionName);
    catalog->renameCatalog(name);   // file_catalog (STI-F14)

    // The .idx file is named after the catalog, and its name is what Memory mode
    // loads the catalog name from.
    if (databaseMode == "Memory"
        && QFileInfo(catalog->filePath).completeBaseName() != name) {
        catalog->renameCatalogFile(name);
        QSqlQuery pathQuery(QSqlDatabase::database(m_connectionName));
        pathQuery.prepare("UPDATE catalog SET catalog_file_path = :path WHERE catalog_id = :id");
        pathQuery.bindValue(":path", catalog->filePath);
        pathQuery.bindValue(":id",   catalog->ID);
        pathQuery.exec();
    }
}

void Device::updateNumbersFromChildren()
{// Archived children are not counted (DAR-F9)
    QSqlQuery query(QSqlDatabase::database(m_connectionName));
    QString querySQL;

    //Update file values
    if(type=="Storage"  or type=="Virtual"){
        //device_total_file_count
        querySQL = QLatin1String(R"(
                            UPDATE device
                            SET device_total_file_count =
                                (SELECT COALESCE(SUM(device_total_file_count), 0)
                                FROM device
                                WHERE device_parent_id = :device_id
                                AND device_archived = 0)
                            WHERE device_id = :device_id
                        )");
        query.prepare(querySQL);
        query.bindValue(":device_id", ID);
        query.exec();

        //device_total_file_size
        querySQL = QLatin1String(R"(
                            UPDATE device
                            SET device_total_file_size =
                                (SELECT COALESCE(SUM(device_total_file_size), 0)
                                FROM device
                                WHERE device_parent_id = :device_id
                                AND device_archived = 0)
                            WHERE device_id = :device_id
                        )");
        query.prepare(querySQL);
        query.bindValue(":device_id", ID);
        query.exec();
    }

    //Update space values
    if(type=="Virtual"){
        //device_total_space
        querySQL = QLatin1String(R"(
                            UPDATE device
                            SET device_total_space =
                                (SELECT COALESCE(SUM(device_total_space), 0)
                                FROM device
                                WHERE device_parent_id = :device_id
                                AND device_archived = 0)
                            WHERE device_id = :device_id
                        )");
        query.prepare(querySQL);
        query.bindValue(":device_id", ID);
        query.exec();

        //device_free_space
        querySQL = QLatin1String(R"(
                            UPDATE device
                            SET device_free_space =
                                (SELECT COALESCE(SUM(device_free_space), 0)
                                FROM device
                                WHERE device_parent_id = :device_id
                                AND device_archived = 0)
                            WHERE device_id = :device_id
                        )");
        query.prepare(querySQL);
        query.bindValue(":device_id", ID);
        query.exec();
    }
}

bool Device::setArchived(bool value)
{// Only the user changes this state (DAR-F2)
    if (type != "Catalog" && type != "Storage" && type != "Virtual")
        return false;

    // Every place of the device in the tree: Physical group and Virtual devices (DAR-F3).
    // Virtual devices all share the external ID 0: only their own row counts.
    const bool isVirtual = (type == "Virtual");
    const QString sameDevice = isVirtual
        ? QStringLiteral("device_id = :id")
        : QStringLiteral("device_type = :type AND device_external_id = :id");

    if (value) {
        // Only when it holds no current device (DAR-F16, DAR-F17)
        loadSubDeviceList(m_connectionName);
        for (const auto &row : std::as_const(deviceListTable))
            if (!row.archived)
                return false;
    } else {
        // Not inside an archived device, wherever it is placed (DAR-F32, DAR-F35)
        QSqlQuery parentQuery(QSqlDatabase::database(m_connectionName));
        parentQuery.prepare("SELECT COUNT(*) FROM device WHERE device_archived = 1 AND device_id IN "
                            "(SELECT device_parent_id FROM device WHERE " + sameDevice + ")");
        if (!isVirtual)
            parentQuery.bindValue(":type", type);
        parentQuery.bindValue(":id", isVirtual ? ID : externalID);
        if (!parentQuery.exec() || !parentQuery.next() || parentQuery.value(0).toInt() > 0)
            return false;
    }

    QSqlQuery rows(QSqlDatabase::database(m_connectionName));
    rows.prepare("SELECT device_id FROM device WHERE " + sameDevice);
    if (!isVirtual)
        rows.bindValue(":type", type);
    rows.bindValue(":id", isVirtual ? ID : externalID);
    if (!rows.exec()) {
        qWarning() << "WARNING: Device::setArchived: failed to list rows:" << rows.lastError().text();
        return false;
    }
    QList<int> ids;
    while (rows.next())
        ids << rows.value(0).toInt();

    QSqlQuery update(QSqlDatabase::database(m_connectionName));
    update.prepare("UPDATE device SET device_archived = :archived WHERE " + sameDevice);
    update.bindValue(":archived", value ? 1 : 0);
    if (!isVirtual)
        update.bindValue(":type", type);
    update.bindValue(":id", isVirtual ? ID : externalID);
    if (!update.exec()) {
        qWarning() << "WARNING: Device::setArchived: failed:" << update.lastError().text();
        return false;
    }
    archived = value;

    for (int id : std::as_const(ids)) {
        Device row;
        row.ID = id;
        row.loadDevice(m_connectionName);
        row.updateParentsNumbers();
    }
    return true;
}

void Device::updateParentsNumbers()
{//recursively update parent numbers, from bottom to top
    QSqlQuery query(QSqlDatabase::database(m_connectionName));
    QString querySQL;

    //Get List of parent items
    querySQL = QLatin1String(R"(
                        WITH RECURSIVE device_tree AS (
                          SELECT
                            device_id,
                            device_parent_id
                          FROM device
                          WHERE device_id = :device_id

                          UNION ALL

                          SELECT
                            parent.device_id,
                            parent.device_parent_id
                          FROM device_tree child
                          JOIN device parent
                            ON parent.device_id = child.device_parent_id
                        )
                        SELECT device_id
                        FROM device_tree
                    )");
    query.prepare(querySQL);
    query.bindValue(":device_id", ID);
    query.exec();

    //Update parents
    while (query.next()) {
        int tempID = query.value(0).toInt();

        Device tempCurrentDevice;
        tempCurrentDevice.ID = tempID;
        tempCurrentDevice.loadDevice(m_connectionName);
        tempCurrentDevice.updateNumbersFromChildren();
    }
}

bool Device::updateActiveState(QString connectionName)
{//Update the Active value: verify that the path is active = the related drive is mounted
    if(path !=""){
        QDir dir(path);
        active = dir.exists();
    }
    else {
        active = false;
    }

    // Write only when the probe disagrees with what is stored (DAS-C11). The
    // activation refresh probes local devices on every window activation, so an
    // unconditional UPDATE here would be one write per device per focus change
    // — a network round-trip each in Hosted mode, on the UI thread.
    if (activeStoredValid && active == activeStored)
        return false;

    QSqlQuery queryUpdateActive(QSqlDatabase::database(connectionName));
    QString queryUpdateActiveSQL = QLatin1String(R"(
                        UPDATE device
                        SET    device_active =:device_active
                        WHERE  device_id =:device_id
                    )");
    queryUpdateActive.prepare(queryUpdateActiveSQL);
    queryUpdateActive.bindValue(":device_active", active);
    queryUpdateActive.bindValue(":device_id", ID);
    queryUpdateActive.exec();

    // What is stored now matches what was just probed, so a second call on the
    // same object does not write again.
    activeStored      = active;
    activeStoredValid = true;
    return true;
}

void Device::saveStatistics(QDateTime dateTime, QString requestSource)
{
    QSqlQuery querySaveStatistics(QSqlDatabase::database(m_connectionName));
    QString querySaveStatisticsSQL = QLatin1String(R"(
                                        INSERT INTO statistics_device(
                                                date_time,
                                                device_id,
                                                device_name,
                                                device_type,
                                                device_file_count,
                                                device_total_file_size,
                                                device_free_space,
                                                device_total_space,
                                                record_type)
                                        VALUES(
                                                :date_time,
                                                :device_id,
                                                :device_name,
                                                :device_type,
                                                :device_file_count,
                                                :device_total_file_size,
                                                :device_free_space,
                                                :device_total_space,
                                                :record_type)
                                    )");
    querySaveStatistics.prepare(querySaveStatisticsSQL);
    querySaveStatistics.bindValue(":date_time", dateTime.toString("yyyy-MM-dd hh:mm:ss"));
    querySaveStatistics.bindValue(":device_id", ID);
    querySaveStatistics.bindValue(":device_name", name);
    querySaveStatistics.bindValue(":device_type", type);
    querySaveStatistics.bindValue(":device_file_count", totalFileCount);
    querySaveStatistics.bindValue(":device_total_file_size", totalFileSize);
    querySaveStatistics.bindValue(":device_free_space", freeSpace);
    querySaveStatistics.bindValue(":device_total_space", totalSpace);
    querySaveStatistics.bindValue(":record_type", requestSource);

    querySaveStatistics.exec();
}

Device::DeleteOperationResult Device::deleteDevice(bool askConfirmation, const UpdateCallbacks* callbacks)
{
    DeleteOperationResult result;
    result.needsConfirmation = askConfirmation;
    result.result = DeleteSuccess;

    verifyHasSubDevice(m_connectionName);

    if (hasSubDevice) {
        result.result = DeleteHasSubDevices;
        result.errorMessage = "The selected device cannot be deleted as long as it has sub-devices.";
        result.needsConfirmation = false;
        return result;
    }

    if (askConfirmation) {
        // result.confirmationMessage = QString(
        //                                    "Do you want to <span style='color: red';>delete</span> this %1 device?"
        //                                     "<table><tr><td>ID:   </td><td><b> %2 </td></tr><tr><td>Name: </td><td><b> %3 </td></tr>"
        //                                     "<tr><td></td></tr></table>"
        //                                     )
        //                                  .arg(type, QString::number(ID), name);


        result.confirmationMessage = QString(
                                         QCoreApplication::translate("MainWindow", "Do you want to <span style='color: red';>delete</span> this %1 device?").arg(type)
                                         +"<table><tr><td>" +QCoreApplication::translate("MainWindow", "ID")+":   </td><td><b>" +QString::number(ID)+" </td></tr><tr><td>"
                                         +QCoreApplication::translate("MainWindow", "Name") +": </td><td><b>"+ name +"</td></tr><tr><td></td></tr></table>"
                                         );




        if (callbacks && callbacks->onConfirmation) {
            if (!callbacks->onConfirmation(result.confirmationMessage)) {
                result.result = DeleteCancelled;
                return result;
            }
        } else if (askConfirmation) {
            result.needsConfirmation = true;
            result.result = DeleteCancelled; // or create a new enum value like DeleteNeedsConfirmation
            return result;
        }
    }

    // Delete the links that use this device, or for a catalog any of its virtual
    // assignment rows removed below: a reused device ID would otherwise bring them
    // back on another device (SpecBackup.md BKP-F44). Callers save the mapping file.
    QSqlQuery queryLinks(QSqlDatabase::database(m_connectionName));
    queryLinks.prepare(QLatin1String(R"(
        DELETE FROM device_mapping
        WHERE mapping_device_source_id IN (SELECT device_id FROM device WHERE device_id = :id1
                OR (:isCatalog = 1 AND device_type = 'Catalog' AND device_external_id = :ext1))
           OR mapping_device_target_id IN (SELECT device_id FROM device WHERE device_id = :id2
                OR (:isCatalog2 = 1 AND device_type = 'Catalog' AND device_external_id = :ext2))
    )"));
    const int isCatalog = (type == "Catalog") ? 1 : 0;
    queryLinks.bindValue(":id1", ID);
    queryLinks.bindValue(":id2", ID);
    queryLinks.bindValue(":isCatalog", isCatalog);
    queryLinks.bindValue(":isCatalog2", isCatalog);
    queryLinks.bindValue(":ext1", externalID);
    queryLinks.bindValue(":ext2", externalID);
    if (!queryLinks.exec())
        qWarning() << "WARNING: Device::deleteDevice - links:" << queryLinks.lastError().text();

    // Perform the actual deletion
    QSqlQuery query(QSqlDatabase::database(m_connectionName));
    QString querySQL = QLatin1String(R"(
                        DELETE FROM device
                        WHERE device_id=:device_id
                    )");
    query.prepare(querySQL);
    query.bindValue(":device_id", ID);

    if (!query.exec()) {
        qWarning() << "WARNING: Device::deleteDevice - Database error:" << query.lastError().text();
        result.result = DeleteError;
        result.errorMessage = "Database error: " + query.lastError().text();
        return result;
    }

    // Delete related data
    if (type == "Storage") {
        storage->ID = externalID;
        storage->deleteStorage();
    }

    if (type == "Catalog") {
        catalog->deleteCatalog();

        // Remove any virtual device assignment rows for the same catalog
        // (rows with the same externalID created via "Assign selected catalog")
        QSqlQuery queryCleanup(QSqlDatabase::database(m_connectionName));
        queryCleanup.prepare(QLatin1String(R"(
            DELETE FROM device
            WHERE device_external_id = :externalID
              AND device_id          != :device_id
              AND device_type        = 'Catalog'
        )"));
        queryCleanup.bindValue(":externalID", externalID);
        queryCleanup.bindValue(":device_id",  ID);
        queryCleanup.exec();
    }

    result.result = DeleteSuccess;
    return result;
}

void Device::setActiveFromString(const QString& activeStr) {
    active = (activeStr.toLower() == "true" ||
              activeStr == "1" ||
              activeStr.toLower() == "yes");
}

QList<qint64> Device::updateStorageOnly(const QString& statisticsRequestSource)
{
    // Simple storage-only update
    // Used for early initialization in Collection::insertPhysicalStorageGroup()


    QList<qint64> deviceUpdatesList;

    // Only valid for Storage devices
    if (type != "Storage") {
        qWarning() << "WARNING: updateStorageOnly called on non-Storage device:" << type;
        // Return empty results to indicate error
        return QList<qint64>();
    }

    // Update device state (same as original logic)
    updateActiveState(m_connectionName);
    dateTimeUpdated = QDateTime::currentDateTime();

    // === STORAGE UPDATE ONLY (extracted from Device::updateDevice) ===

    // Update storage path from device for updateStorageInfo()
    storage->path = path;

    // Add zeros for catalog results (no catalog processing)
    deviceUpdatesList << 0;  // Catalog updated flag
    deviceUpdatesList << 0;  // Total file count
    deviceUpdatesList << 0;  // Delta file count
    deviceUpdatesList << 0;  // Total size
    deviceUpdatesList << 0;  // Delta size
    deviceUpdatesList << 0;  // Updated catalogs count
    deviceUpdatesList << 0;  // Skipped catalogs count

    // Update storage itself (same as original logic)
    Storage::UpdateResult storageResult = storage->updateStorageInfo();

    // Convert to old format for compatibility with existing code
    QList<qint64> storageUpdates;
    if (storageResult.wasUpdated) {
        storageUpdates << 1 << storageResult.newUsedSpace << storageResult.deltaUsedSpace
                       << storageResult.newFreeSpace << storageResult.deltaFreeSpace
                       << storageResult.newTotalSpace << storageResult.deltaTotalSpace;

        // Update device properties (same as original logic)
        freeSpace = storageResult.newFreeSpace;
        totalSpace = storageResult.newTotalSpace;

        // Save device and statistics (same as original logic)
        saveDevice();
        saveStatistics(dateTimeUpdated, statisticsRequestSource);

    } else {
        storageUpdates << 0 << 0 << 0 << 0 << 0 << 0 << 0;
    }

    // Append storage results to device results list (same format as original)
    deviceUpdatesList += storageUpdates[0];  // Storage updated flag
    deviceUpdatesList += storageUpdates[1];  // Used space
    deviceUpdatesList += storageUpdates[2];  // Delta used space
    deviceUpdatesList += storageUpdates[3];  // Free space
    deviceUpdatesList += storageUpdates[4];  // Delta free space
    deviceUpdatesList += storageUpdates[5];  // Total space
    deviceUpdatesList += storageUpdates[6];  // Delta total space


    return deviceUpdatesList;
}

//----------------------------------------------------------------------
// Static assign/unassign operations
//----------------------------------------------------------------------

bool Device::isCatalogAssigned(int catalogExternalId, int parentDeviceId, const QString &connectionName)
{
    QSqlQuery query(QSqlDatabase::database(connectionName));
    QString querySQL = QLatin1String(R"(
        SELECT COUNT(*)
        FROM device
        WHERE device_parent_id =:device_parent_id
        AND device_external_id =:device_external_id
    )");
    query.prepare(querySQL);
    query.bindValue(":device_parent_id", parentDeviceId);
    query.bindValue(":device_external_id", catalogExternalId);
    query.exec();
    query.next();
    return query.value(0).toInt() > 0;
}

int Device::generateNextDeviceID(const QString &connectionName)
{
    QSqlQuery query(QSqlDatabase::database(connectionName));
    QString querySQL = QLatin1String(R"(
        SELECT MAX(device_id)
        FROM device
    )");
    query.prepare(querySQL);
    query.exec();
    query.next();
    return query.value(0).toInt() + 1;
}

bool Device::assignCatalogToDevice(Device *catalogDevice, Device *parentDevice, const QString &connectionName)
{
    if (parentDevice->ID == 0 || catalogDevice->ID == 0)
        return false;

    // Check if already assigned
    if (isCatalogAssigned(catalogDevice->externalID, parentDevice->ID, connectionName))
        return false;

    int newID = generateNextDeviceID(connectionName);

    QSqlQuery query(QSqlDatabase::database(connectionName));
    QString querySQL = QLatin1String(R"(
        INSERT INTO device(
            device_id,
            device_parent_id,
            device_name,
            device_type,
            device_external_id,
            device_path,
            device_total_file_size,
            device_total_file_count,
            device_total_space,
            device_free_space,
            device_active,
            device_group_id,
            device_date_updated,
            device_archived)
        VALUES(
            :device_id,
            :device_parent_id,
            :device_name,
            :device_type,
            :device_external_id,
            :device_path,
            :device_total_file_size,
            :device_total_file_count,
            :device_total_space,
            :device_free_space,
            :device_active,
            :device_group_id,
            :device_date_updated,
            :device_archived)
    )");
    query.prepare(querySQL);
    query.bindValue(":device_id", newID);
    query.bindValue(":device_parent_id", parentDevice->ID);
    query.bindValue(":device_name", catalogDevice->name);
    query.bindValue(":device_type", "Catalog");
    query.bindValue(":device_external_id", catalogDevice->catalog->ID);
    query.bindValue(":device_path", catalogDevice->catalog->sourcePath);
    query.bindValue(":device_total_file_size", catalogDevice->catalog->totalFileSize);
    query.bindValue(":device_total_file_count", catalogDevice->catalog->fileCount);
    query.bindValue(":device_total_space", 0);
    query.bindValue(":device_free_space", 0);
    query.bindValue(":device_active", catalogDevice->active);
    query.bindValue(":device_group_id", parentDevice->groupID);
    query.bindValue(":device_date_updated", catalogDevice->dateTimeUpdated);
    query.bindValue(":device_archived", catalogDevice->archived ? 1 : 0);   // same state on every row (DAR-C2)

    if (!query.exec()) {
        qWarning() << "WARNING: Failed to assign catalog to device:" << query.lastError().text();
        return false;
    }

    return true;
}

bool Device::assignStorageToDevice(Storage *storage, int parentDeviceId, const QString &connectionName)
{
    if (parentDeviceId == 0 || storage->ID == 0)
        return false;

    int newID = generateNextDeviceID(connectionName);

    QSqlQuery query(QSqlDatabase::database(connectionName));
    QString querySQL = QLatin1String(R"(
        INSERT INTO device(
            device_id,
            device_parent_id,
            device_name,
            device_type,
            device_external_id,
            device_path,
            device_total_file_size,
            device_total_file_count,
            device_total_space,
            device_free_space)
        VALUES(
            :device_id,
            :device_parent_id,
            :device_name,
            :device_type,
            :device_external_id,
            :device_path,
            :device_total_file_size,
            :device_total_file_count,
            :device_total_space,
            :device_free_space)
    )");
    query.prepare(querySQL);
    query.bindValue(":device_id", newID);
    query.bindValue(":device_parent_id", parentDeviceId);
    query.bindValue(":device_name", storage->name);
    query.bindValue(":device_type", "Storage");
    query.bindValue(":device_external_id", storage->ID);
    query.bindValue(":device_path", storage->path);
    query.bindValue(":device_total_file_size", 0);
    query.bindValue(":device_total_file_count", 0);
    query.bindValue(":device_total_space", storage->totalSpace);
    query.bindValue(":device_free_space", storage->freeSpace);

    if (!query.exec()) {
        qWarning() << "WARNING: Failed to assign storage to device:" << query.lastError().text();
        return false;
    }

    return true;
}

bool Device::unassignFromDevice(int deviceID, int deviceParentID, const QString &connectionName)
{
    if (deviceID == 0 || deviceParentID == 0)
        return false;

    QSqlQuery query(QSqlDatabase::database(connectionName));
    QString querySQL = QLatin1String(R"(
        DELETE FROM device
        WHERE device_id=:device_id
        AND   device_parent_id=:device_parent_id
    )");
    query.prepare(querySQL);
    query.bindValue(":device_id", deviceID);
    query.bindValue(":device_parent_id", deviceParentID);

    if (!query.exec()) {
        qWarning() << "WARNING: Failed to unassign from device:" << query.lastError().text();
        return false;
    }

    return true;
}
//----------------------------------------------------------------------
int Device::getMaxHierarchyDepth(const QString &connectionName)
{
    QSqlQuery query(QSqlDatabase::database(connectionName));
    query.prepare(QLatin1String(R"(
        WITH RECURSIVE device_tree AS (
          SELECT device_id, device_parent_id, 0 AS level
          FROM device
          WHERE device_parent_id = 0
          UNION ALL
          SELECT child.device_id, child.device_parent_id, parent.level + 1 AS level
          FROM device_tree parent
          JOIN device child ON child.device_parent_id = parent.device_id
        )
        SELECT MAX(level) AS total_levels FROM device_tree
    )"));

    if (query.exec() && query.next()) {
        int depth = query.value(0).toInt();
        return (depth == 0) ? 4 : depth; // fallback if tree is flat
    }
    return 4; // safe default
}
//----------------------------------------------------------------------
QList<Device*> Device::getActiveCatalogList(const QString &connectionName, int scopeDeviceId)
{
    QList<Device*> result;

    // Use loadDeviceTree so the returned order matches the Catalogs list display order
    // (hierarchical sort_path: device_order then name, depth-first).
    const QList<DeviceTreeNode> nodes = loadDeviceTree(connectionName, scopeDeviceId);

    for (const DeviceTreeNode &n : nodes) {
        if (n.type != QLatin1String("Catalog") || !n.isActive)
            continue;
        Device *dev = new Device();
        dev->ID = n.id;
        dev->loadDevice(connectionName);
        if (dev->active)
            result.append(dev);
        else
            delete dev;
    }

    return result;
}
//----------------------------------------------------------------------
QList<Device::DeviceTreeNode> Device::loadDeviceTree(const QString &connectionName,
                                                     int scopeDeviceId)
{
    QList<DeviceTreeNode> result;

    QSqlDatabase db = QSqlDatabase::database(connectionName);
    if (!db.isOpen())
        return result;

    // Recursive CTE: depth-first order via sort_path.
    // Root groups are ordered by device_group_id first (0 = Physical group before
    // 1 = Virtual groups) so the Physical group is always on top regardless of its
    // name — no reliance on a leading-space name hack. Within a group the key is
    // zero-padded device_order then lower(name). A subtree inherits its root's
    // group prefix (a device shares its parent's group), so only the anchor needs it.
    // scopeDeviceId == 0 → start from all root devices (device_parent_id = 0).
    // scopeDeviceId  > 0 → start from that single device and recurse into its subtree.
    QString startCond = (scopeDeviceId > 0)
        ? QLatin1String("device_id = :scope")
        : QLatin1String("device_parent_id = 0");

    // MySQL uses CONCAT() for string concatenation; SQLite and PostgreSQL use ||.
    const bool isMySQL = (Database::getDatabaseType(connectionName) == Database::DatabaseType::MySQL);

    QString anchorSortPath, recursiveSortPath;
    if (isMySQL) {
        anchorSortPath    = "CONCAT(CAST(COALESCE(device_group_id,0) AS CHAR), '#', RIGHT(CONCAT('0000000000', CAST(COALESCE(device_order,0) AS CHAR)), 10), '|', LOWER(device_name))";
        recursiveSortPath = "CONCAT(p.sort_path, '/', RIGHT(CONCAT('0000000000', CAST(COALESCE(c.device_order,0) AS CHAR)), 10), '|', LOWER(c.device_name))";
    } else {
        anchorSortPath    = "CAST(COALESCE(device_group_id,0) AS CHAR) || '#' || SUBSTR('0000000000' || CAST(COALESCE(device_order,0) AS CHAR), -10) || '|' || LOWER(device_name)";
        recursiveSortPath = "p.sort_path || '/' || SUBSTR('0000000000' || CAST(COALESCE(c.device_order,0) AS CHAR), -10) || '|' || LOWER(c.device_name)";
    }

    // An import source is not migrated: before 3.1 it lacks the column and the
    // path tells (SRS-C10)
    const QString sourceTypeColumn = db.record("catalog").contains("catalog_source_type")
        ? QStringLiteral("catalog_source_type")
        : QStringLiteral("CASE WHEN device_type = 'Catalog' AND device_path = 'EXPORT' "
                         "THEN 'SearchResults' ELSE 'Folder' END");

    // Nor does it have the archived state before 3.2 (DAR-C3)
    const bool hasArchived = db.record("device").contains("device_archived");
    const QString anchorArchived    = hasArchived ? QStringLiteral("device_archived")
                                                  : QStringLiteral("0 AS device_archived");
    const QString recursiveArchived = hasArchived ? QStringLiteral("c.device_archived")
                                                  : QStringLiteral("0");

    QString sql = QLatin1String(R"(
        WITH RECURSIVE device_tree AS (
            SELECT  device_id,
                    device_parent_id,
                    device_name,
                    device_type,
                    device_path,
                    device_total_file_size,
                    device_total_file_count,
                    device_total_space,
                    device_free_space,
                    device_active,
                    device_date_updated,
                    device_group_id,
                    device_external_id,
                    device_comment,
                    )") + anchorArchived + QLatin1String(R"(,
                    0 AS level,
                    )") + anchorSortPath + QLatin1String(R"( AS sort_path
            FROM device
            WHERE )") + startCond + QLatin1String(R"(
            UNION ALL
            SELECT  c.device_id,
                    c.device_parent_id,
                    c.device_name,
                    c.device_type,
                    c.device_path,
                    c.device_total_file_size,
                    c.device_total_file_count,
                    c.device_total_space,
                    c.device_free_space,
                    c.device_active,
                    c.device_date_updated,
                    c.device_group_id,
                    c.device_external_id,
                    c.device_comment,
                    )") + recursiveArchived + QLatin1String(R"(,
                    p.level + 1,
                    )") + recursiveSortPath + QLatin1String(R"(
            FROM device c
            JOIN device_tree p ON c.device_parent_id = p.device_id
        )
        SELECT  device_id,
                device_parent_id,
                device_name,
                device_type,
                device_path,
                device_total_file_size,
                device_total_file_count,
                device_total_space,
                device_free_space,
                device_active,
                device_date_updated,
                device_group_id,
                level,
                device_external_id,
                device_comment,
                )") + sourceTypeColumn + QLatin1String(R"(,
                device_archived
        FROM device_tree
        LEFT JOIN catalog ON device_type = 'Catalog' AND catalog_id = device_external_id
        ORDER BY sort_path
    )");

    QSqlQuery query(db);
    query.prepare(sql);
    if (scopeDeviceId > 0)
        query.bindValue(":scope", scopeDeviceId);

    if (!query.exec()) {
        qWarning() << "Device::loadDeviceTree query failed:" << query.lastError().text();
        return result;
    }

    while (query.next()) {
        DeviceTreeNode node;
        node.id             = query.value(0).toInt();
        node.parentId       = query.value(1).toInt();
        node.name           = query.value(2).toString();
        node.type           = query.value(3).toString();
        node.path           = query.value(4).toString();
        node.totalFileSize  = query.value(5).toLongLong();
        node.totalFileCount = query.value(6).toLongLong();
        node.totalSpace     = query.value(7).toLongLong();
        node.freeSpace      = query.value(8).toLongLong();
        node.isActive       = query.value(9).toBool();
        node.dateUpdated    = query.value(10).toString();
        node.groupId        = query.value(11).toInt();
        node.level          = query.value(12).toInt();
        node.externalId     = query.value(13).toInt();
        node.comment        = query.value(14).toString();
        node.catalogSourceType = query.value(15).toString();
        node.isArchived     = query.value(16).toBool();
        result.append(node);
    }

    return result;
}
//----------------------------------------------------------------------
QString Device::getDevicePath(int deviceId, const QString &connectionName)
{
    // Walk up via device_parent_id, building the ancestor chain iteratively.
    QSqlDatabase db = QSqlDatabase::database(connectionName);
    QStringList parts;
    int id = deviceId;
    while (id > 0) {
        QSqlQuery q(db);
        q.prepare("SELECT device_name, device_parent_id FROM device WHERE device_id = :id");
        q.bindValue(":id", id);
        if (!q.exec() || !q.next())
            break;
        parts.prepend(q.value(0).toString());
        id = q.value(1).toInt();
    }
    return parts.join(" / ");
}
//----------------------------------------------------------------------
int Device::getFirstStorageDescendantId(int virtualDeviceId, const QString &connectionName)
{
    QSqlQuery query(QSqlDatabase::database(connectionName));
    query.prepare(QLatin1String(R"(
        WITH RECURSIVE subtree AS (
            SELECT device_id, device_name, device_type, device_archived
            FROM   device
            WHERE  device_parent_id = :virtualId
            UNION ALL
            SELECT d.device_id, d.device_name, d.device_type, d.device_archived
            FROM   device d
            JOIN   subtree s ON d.device_parent_id = s.device_id
        )
        SELECT device_id FROM subtree
        WHERE  device_type = 'Storage' AND device_archived = 0
        ORDER  BY device_name
        LIMIT  1
    )"));
    query.bindValue(":virtualId", virtualDeviceId);
    if (query.exec() && query.next())
        return query.value(0).toInt();
    return 0;
}
//----------------------------------------------------------------------
// Memory mode: load a catalog's files and ALL its folders into the tables
// before a path-root replacement. The folder rows are cleared and read back from
// .folders.idx first: the file-list load only recreates folders that hold files,
// and once it has run, loadFoldersToTable() skips the file (root folders would be
// left out of the replacement and of the save).
static void loadCatalogForRootReplace(Catalog *catalog, const QString &connectionName)
{
    QSqlQuery clearFolders(QSqlDatabase::database(connectionName));
    clearFolders.prepare("DELETE FROM folder WHERE folder_catalog_id = :id");
    clearFolders.bindValue(":id", catalog->ID);
    clearFolders.exec();
    catalog->loadFoldersToTable();

    QMutex mutex;
    bool stop = false;
    catalog->loadCatalogFileListToTable(mutex, stop);
}

Device::StorageRootReplaceResult Device::replaceStorageRootInIndexes(
    const QString& oldRoot,
    const QString& newRoot,
    const QString& connectionName,
    const QString& databaseMode,
    const QString& collectionFolder)
{
    StorageRootReplaceResult result;

    QSqlDatabase db = QSqlDatabase::database(connectionName);
    if (!db.isOpen())
        return result;
    if (archived)   // read-only (DAR-C9)
        return result;

    // Normalize: forward slashes, no trailing slash (except lone "/")
    auto normalize = [](const QString& p) -> QString {
        QString n = QDir::fromNativeSeparators(p);
        if (n.length() > 1 && n.endsWith('/'))
            n.chop(1);
        return n;
    };
    const QString oldN = normalize(oldRoot);
    const QString newN = normalize(newRoot);
    const QString pattern = oldN + '%';
    const int     oldLen  = oldN.length();

    // --- Catalog device: update its own file/folder tables directly ---
    // device.device_path (the only copy of the path) already saved by saveDeviceForm/saveCatalogChanges.
    if (type == "Catalog") {
        const int catId   = catalog->ID;
        const int startPos = oldLen + 1;

        if (databaseMode == "Memory")
            loadCatalogForRootReplace(catalog, connectionName);

        QSqlQuery fileQ(db);
        fileQ.prepare(QLatin1String(R"(
            UPDATE file
            SET    file_full_path   = :newRootF  || SUBSTR(file_full_path,   :startPosF),
                   file_folder_path = :newRootFP || SUBSTR(file_folder_path, :startPosFP)
            WHERE  file_catalog_id  = :catIdF
              AND  file_full_path   LIKE :patternF
        )"));
        fileQ.bindValue(":newRootF",   newN);
        fileQ.bindValue(":startPosF",  startPos);
        fileQ.bindValue(":newRootFP",  newN);
        fileQ.bindValue(":startPosFP", startPos);
        fileQ.bindValue(":catIdF",     catId);
        fileQ.bindValue(":patternF",   pattern);
        if (fileQ.exec())
            result.filesUpdated += fileQ.numRowsAffected();
        else
            qWarning() << "WARNING: replaceStorageRootInIndexes(Catalog): file UPDATE failed:" << fileQ.lastError().text();

        QSqlQuery folderQ(db);
        folderQ.prepare(QLatin1String(R"(
            UPDATE folder
            SET    folder_path       = :newRootD || SUBSTR(folder_path, :startPosD)
            WHERE  folder_catalog_id = :catIdD
              AND  folder_path       LIKE :patternD
        )"));
        folderQ.bindValue(":newRootD",  newN);
        folderQ.bindValue(":startPosD", startPos);
        folderQ.bindValue(":catIdD",    catId);
        folderQ.bindValue(":patternD",  pattern);
        if (folderQ.exec())
            result.foldersUpdated += folderQ.numRowsAffected();
        else
            qWarning() << "WARNING: replaceStorageRootInIndexes(Catalog): folder UPDATE failed:" << folderQ.lastError().text();

        if (databaseMode == "Memory") {
            catalog->saveCatalogToFile(databaseMode, collectionFolder);
            catalog->saveFoldersToFile(databaseMode, collectionFolder);
        }

        result.catalogsUpdated = 1;
        return result;
    }

    // Find all Catalog-type descendants of this Storage device (mirrors loadSubDeviceList CTE).
    // Archived ones keep their old path (DAR-F22).
    QSqlQuery findQ(db);
    findQ.prepare(QLatin1String(R"(
        SELECT device_id
        FROM   device
        WHERE  device_id IN (
            WITH RECURSIVE hierarchy AS (
                SELECT device_id FROM device WHERE device_id = :pid
                UNION ALL
                SELECT t.device_id FROM device t
                JOIN hierarchy h ON t.device_parent_id = h.device_id
            )
            SELECT device_id FROM hierarchy
        )
          AND  device_id   != :pid
          AND  device_type  = 'Catalog'
          AND  device_archived = 0
    )"));
    findQ.bindValue(":pid", ID);
    if (!findQ.exec()) {
        qWarning() << "WARNING: replaceStorageRootInIndexes: failed to list child catalogs:" << findQ.lastError().text();
        return result;
    }

    QList<int> childIds;
    while (findQ.next())
        childIds << findQ.value(0).toInt();

    for (int devId : childIds) {

        Device catalogDev;
        catalogDev.ID = devId;
        catalogDev.catalog->setConnectionName(connectionName);
        catalogDev.loadDevice(connectionName);

        if (catalogDev.type != "Catalog" || !catalogDev.catalog)
            continue;

        // Skip if this catalog's source is not under oldRoot
        const QString src = QDir::fromNativeSeparators(catalogDev.catalog->sourcePath);
        if (!src.startsWith(oldN))
            continue;

        const int catId = catalogDev.catalog->ID;

        // Memory mode: ensure file/folder data is loaded into the in-memory tables
        if (databaseMode == "Memory")
            loadCatalogForRootReplace(catalogDev.catalog, connectionName);

        // Precompute start position (1-based) for SUBSTR — avoids in-SQL arithmetic
        // and prevents Qt/QSQLITE silent failure when the same named param appears
        // multiple times in one SET clause.
        const int startPos = oldLen + 1;

        // UPDATE file paths
        QSqlQuery fileQ(db);
        fileQ.prepare(QLatin1String(R"(
            UPDATE file
            SET    file_full_path   = :newRootF || SUBSTR(file_full_path,   :startPosF),
                   file_folder_path = :newRootFP || SUBSTR(file_folder_path, :startPosFP)
            WHERE  file_catalog_id  = :catIdF
              AND  file_full_path   LIKE :patternF
        )"));
        fileQ.bindValue(":newRootF",    newN);
        fileQ.bindValue(":startPosF",   startPos);
        fileQ.bindValue(":newRootFP",   newN);
        fileQ.bindValue(":startPosFP",  startPos);
        fileQ.bindValue(":catIdF",      catId);
        fileQ.bindValue(":patternF",    pattern);
        if (fileQ.exec())
            result.filesUpdated += fileQ.numRowsAffected();
        else
            qWarning() << "WARNING: replaceStorageRootInIndexes: file UPDATE failed:" << fileQ.lastError().text();

        // UPDATE folder paths
        QSqlQuery folderQ(db);
        folderQ.prepare(QLatin1String(R"(
            UPDATE folder
            SET    folder_path       = :newRootD || SUBSTR(folder_path, :startPosD)
            WHERE  folder_catalog_id = :catIdD
              AND  folder_path       LIKE :patternD
        )"));
        folderQ.bindValue(":newRootD",   newN);
        folderQ.bindValue(":startPosD",  startPos);
        folderQ.bindValue(":catIdD",     catId);
        folderQ.bindValue(":patternD",   pattern);
        if (folderQ.exec())
            result.foldersUpdated += folderQ.numRowsAffected();
        else
            qWarning() << "WARNING: replaceStorageRootInIndexes: folder UPDATE failed:" << folderQ.lastError().text();

        // The catalog's path is its device's path (STI-C19): update the device
        // row, and the C++ object for the .idx header below.
        const QString newSrc = newN + src.mid(oldLen);
        catalogDev.catalog->sourcePath = newSrc;

        QSqlQuery devPathQ(db);
        devPathQ.prepare("UPDATE device SET device_path = :newPath WHERE device_id = :devId");
        devPathQ.bindValue(":newPath", newSrc);
        devPathQ.bindValue(":devId",   devId);
        if (!devPathQ.exec())
            qWarning() << "WARNING: replaceStorageRootInIndexes: device_path UPDATE failed:" << devPathQ.lastError().text();

        // Memory mode: persist corrected data back to .idx / .folders.idx files
        if (databaseMode == "Memory") {
            catalogDev.catalog->saveCatalogToFile(databaseMode, collectionFolder);
            catalogDev.catalog->saveFoldersToFile(databaseMode, collectionFolder);
        }

        result.catalogsUpdated++;
    }

    // The storage has no path of its own: device.device_path is the only copy
    // (DSR-C8, STI-C19).

    return result;
}
