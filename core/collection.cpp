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
// File Name:   collection.cpp
// Purpose:     Class/model for the collection (all contents including devices, catalogs, files)
// Description:
// Author:      Stephane Couturier
/////////////////////////////////////////////////////////////////////////////
*/

#include "collection.h"
#include "database.h"
#include "device.h"
#include "catalog.h"
#include "backupjob.h"
#include <QMutex>
#include <QStorageInfo>
#include <QSet>
#include <QCoreApplication>
#include <QStandardPaths>

namespace {

// Memory-mode history files are tab-separated and newline-terminated with no
// quoting, so a field containing either delimiter would split one record across
// several physical lines and corrupt every record that follows. A multi-term
// search phrase holds its terms joined with '\n', which makes that the normal
// case rather than an edge case.
// Escape the backslash first so the delimiter escapes it produces are not
// themselves re-escaped.
QString escapeHistoryField(const QString &value)
{
    QString escaped = value;
    escaped.replace(QLatin1String("\\"), QLatin1String("\\\\"));
    escaped.replace(QLatin1String("\t"), QLatin1String("\\t"));
    escaped.replace(QLatin1String("\r"), QLatin1String("\\r"));
    escaped.replace(QLatin1String("\n"), QLatin1String("\\n"));
    return escaped;
}

// Single left-to-right pass — sequential replace() calls would be wrong, since
// unescaping "\\" to "\" first would let the resulting backslash combine with a
// following literal 'n' and produce a spurious newline.
QString unescapeHistoryField(const QString &value)
{
    QString result;
    result.reserve(value.size());
    for (int i = 0; i < value.size(); ++i) {
        if (value.at(i) == QLatin1Char('\\') && i + 1 < value.size()) {
            const QChar next = value.at(++i);
            if      (next == QLatin1Char('n'))  result += QLatin1Char('\n');
            else if (next == QLatin1Char('t'))  result += QLatin1Char('\t');
            else if (next == QLatin1Char('r'))  result += QLatin1Char('\r');
            else if (next == QLatin1Char('\\')) result += QLatin1Char('\\');
            else { result += QLatin1Char('\\'); result += next; }
        } else {
            result += value.at(i);
        }
    }
    return result;
}

} // namespace

Collection::Collection(QObject *parent) : QObject(parent)
{

}

//Settings file ------------------------------------------------------------------
// Single rule for the settings file, shared by the K3 window (AppManager) and the
// command line, so both open the same collection (SpecCommandLine.md CLI-C2/F9).
// A pre-release build (alpha/beta in the version) keeps its own settings file:
// testers start as a new user and cannot land on a real collection at startup.
// Keyed off the version string so it lapses on its own at release.
// For portable mode, a settings file located with the executable is used first,
// otherwise the one in ~/.config.
QString Collection::resolveSettingsFilePath(const QString &appVersion)
{
    const bool preRelease = appVersion.contains(QLatin1String("beta"), Qt::CaseInsensitive)
                            || appVersion.contains(QLatin1String("alpha"), Qt::CaseInsensitive);
    const QString settingsFileName = preRelease ? QStringLiteral("katalog3_prerelease_settings.ini")
                                                : QStringLiteral("katalog_settings.ini");

    const QString portablePath = QCoreApplication::applicationDirPath() + "/" + settingsFileName;
    if (QFile::exists(portablePath))
        return portablePath;

    const QString homePath = QStandardPaths::standardLocations(QStandardPaths::HomeLocation).value(0);
    return homePath + "/.config/" + settingsFileName;
}

//Database Schema Version--------------------------------------------------------
QString Collection::loadDatabaseSchemaVersion()
{
    QSqlQuery queryVersion(QSqlDatabase::database(m_connectionName));
    QString queryVersionSQL = QLatin1String(R"(
        SELECT parameter_value1
        FROM parameter
        WHERE parameter_type = 'collection'
        AND parameter_name = 'version'
    )");
    queryVersion.prepare(queryVersionSQL);
    queryVersion.exec();

    if (queryVersion.next()) {
        return queryVersion.value(0).toString();
    }
    return "0"; // Your logic for missing versions
}
//----------------------------------------------------------------------
void Collection::setDatabaseSchemaVersion()
{
    // First try to update existing record
    QSqlQuery queryUpdateVersion(QSqlDatabase::database(m_connectionName));
    QString queryUpdateVersionSQL = QLatin1String(R"(
                                    UPDATE parameter
                                    SET parameter_value1 =:parameter_value1
                                    WHERE parameter_type =:parameter_type
                                    AND parameter_name =:parameter_name
                                )");
    queryUpdateVersion.prepare(queryUpdateVersionSQL);
    queryUpdateVersion.bindValue(":parameter_name", "version");
    queryUpdateVersion.bindValue(":parameter_type", "collection");
    queryUpdateVersion.bindValue(":parameter_value1", dbSchemaVersion);
    queryUpdateVersion.exec();

    // If no rows affected, insert new record
    if (queryUpdateVersion.numRowsAffected() == 0) {
        QSqlQuery insertQuery(QSqlDatabase::database(m_connectionName));
        QString insertSQL = QLatin1String(R"(
            INSERT INTO parameter (
                parameter_name,
                parameter_type,
                parameter_value1
            ) VALUES (
                :parameter_name,
                :parameter_type,
                :parameter_value1
            )
        )");
        insertQuery.prepare(insertSQL);
        insertQuery.bindValue(":parameter_name", "version");
        insertQuery.bindValue(":parameter_type", "collection");
        insertQuery.bindValue(":parameter_value1", dbSchemaVersion);
        insertQuery.exec();
    }

    // Save to file if memory mode
    if (databaseMode == "Memory") {
        saveParameterTableToFile();
    }
}
//----------------------------------------------------------------------

//----------------------------------------------------------------------
void Collection::loadImageFolderPath()
{
    QSqlQuery query(QSqlDatabase::database(m_connectionName));
    query.prepare(QLatin1String(R"(
        SELECT parameter_value1
        FROM parameter
        WHERE parameter_type = 'collection'
        AND parameter_name = 'imageFolderPath'
    )"));
    query.exec();
    if (query.next())
        imageFolderPath = query.value(0).toString();
    else
        imageFolderPath = folder + "/images";
}
//----------------------------------------------------------------------
void Collection::saveImageFolderPath()
{
    QSqlQuery updateQuery(QSqlDatabase::database(m_connectionName));
    updateQuery.prepare(QLatin1String(R"(
        UPDATE parameter
        SET parameter_value1 = :value
        WHERE parameter_type = 'collection'
        AND parameter_name = 'imageFolderPath'
    )"));
    updateQuery.bindValue(":value", imageFolderPath);
    updateQuery.exec();
    if (updateQuery.numRowsAffected() == 0) {
        QSqlQuery insertQuery(QSqlDatabase::database(m_connectionName));
        insertQuery.prepare(QLatin1String(R"(
            INSERT INTO parameter (parameter_name, parameter_type, parameter_value1)
            VALUES ('imageFolderPath', 'collection', :value)
        )"));
        insertQuery.bindValue(":value", imageFolderPath);
        insertQuery.exec();
    }
    if (databaseMode == "Memory")
        saveParameterTableToFile();
}
//----------------------------------------------------------------------
int Collection::getHolderDeviceId(const QString &parameterName, bool *remembered) const
{
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);

    QSqlQuery paramQuery(db);
    paramQuery.prepare(QLatin1String(R"(
        SELECT parameter_value1
        FROM parameter
        WHERE parameter_type = 'collection'
        AND parameter_name = :name
    )"));
    paramQuery.bindValue(":name", parameterName);
    const bool found = paramQuery.exec() && paramQuery.next();
    if (remembered)
        *remembered = found;
    if (!found)
        return 0;

    const int rememberedId = paramQuery.value(0).toInt();
    if (rememberedId <= 0)
        return 0;
    QSqlQuery existsQuery(db);
    existsQuery.prepare(QLatin1String("SELECT COUNT(*) FROM device WHERE device_id = :id"));
    existsQuery.bindValue(":id", rememberedId);
    if (existsQuery.exec() && existsQuery.next() && existsQuery.value(0).toInt() > 0)
        return rememberedId;
    return 0;
}
//----------------------------------------------------------------------
int Collection::getOrCreateHolderDevice(const QString &parameterName, const QString &displayName)
{
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);

    // 1. The remembered device, whatever its current name
    bool remembered = false;
    const int rememberedId = getHolderDeviceId(parameterName, &remembered);
    if (rememberedId > 0)
        return rememberedId;

    // 2. Adopted once: a Virtual device of that name, made before IDs were remembered
    int holderId = 0;
    if (!remembered) {
        QSqlQuery adoptQuery(db);
        adoptQuery.prepare(QLatin1String(R"(
            SELECT device_id
            FROM device
            WHERE device_name = :name
            AND device_type = 'Virtual'
            ORDER BY device_id
        )"));
        adoptQuery.bindValue(":name", displayName);
        if (adoptQuery.exec() && adoptQuery.next())
            holderId = adoptQuery.value(0).toInt();
    }

    // 3. Created
    if (holderId <= 0) {
        Device holder;
        holder.setConnectionName(m_connectionName);
        holder.catalog->setConnectionName(m_connectionName);
        holder.name     = displayName;
        holder.generateDeviceID();
        holder.type     = "Virtual";
        holder.groupID  = 1;
        holder.parentID = 0;
        holder.insertDevice();
        holderId = holder.ID;
        saveDeviceTableToFile();   // Memory mode only
    }

    // Remember it. UPDATE or INSERT is chosen from the read above, not from
    // numRowsAffected(): MySQL reports 0 rows when the value is unchanged.
    if (remembered) {
        QSqlQuery updateQuery(db);
        updateQuery.prepare(QLatin1String(R"(
            UPDATE parameter
            SET parameter_value1 = :value
            WHERE parameter_type = 'collection'
            AND parameter_name = :name
        )"));
        updateQuery.bindValue(":value", QString::number(holderId));
        updateQuery.bindValue(":name", parameterName);
        updateQuery.exec();
    } else {
        QSqlQuery insertQuery(db);
        insertQuery.prepare(QLatin1String(R"(
            INSERT INTO parameter (parameter_name, parameter_type, parameter_value1)
            VALUES (:name, 'collection', :value)
        )"));
        insertQuery.bindValue(":name", parameterName);
        insertQuery.bindValue(":value", QString::number(holderId));
        insertQuery.exec();
    }
    if (databaseMode == "Memory")
        saveParameterTableToFile();

    return holderId;
}
//----------------------------------------------------------------------

//File paths and creation -----------------------------------------------
void Collection::generateCollectionFilesPaths()
{
    searchHistoryFilePath       = folder + "/" + "search_history.csv";
    storageFilePath             = folder + "/" + "storage.csv";
    deviceFilePath              = folder + "/" + "device.csv";
    statisticsDeviceFileName    = "statistics.csv";
    statisticsDeviceFilePath    = folder + "/" + statisticsDeviceFileName;
    parameterFilePath           = folder + "/" + "parameters.csv";
    tagFilePath                 = folder + "/" + "tags.csv";
    mappingFilePath             = folder + "/" + "device_mapping.csv";
    catalogFilterFilePath       = folder + "/" + "catalog_filter.csv";
}

void Collection::generateCollectionFiles()
{
    if(databaseMode=="Memory"){
        //Device.csv
        QFile deviceFile(deviceFilePath);
        if (!deviceFile.exists()) {
            //Create an empty CSV file
            if (deviceFile.open(QIODevice::WriteOnly | QIODevice::Text)) {
                //File opened successfully, no need to write anything
                deviceFile.close(); // Close the file after creating it
            } else {
                qWarning() << "WARNING: DEBUG: Failed to create Device file:" << deviceFile.errorString();
            }
        }

        //Parameters.csv
        QFile parametersFile(parameterFilePath);
        if (!parametersFile.exists()) {
            //Create an empty CSV file
            if (parametersFile.open(QIODevice::WriteOnly | QIODevice::Text)) {
                //File opened successfully, no need to write anything
                parametersFile.close(); // Close the file after creating it
            } else {
                qWarning() << "WARNING: DEBUG: Failed to create Parameters file:" << parametersFile.errorString();
            }

            //Save
            saveParameterTableToFile();
        }

        //Storage.csv
        QFile newStorageFile(storageFilePath);
        if(!newStorageFile.open(QIODevice::ReadOnly)) {

            if (newStorageFile.open(QFile::WriteOnly | QFile::Text)) {

                QTextStream stream(&newStorageFile);

                stream << "ID"            << "\t"
                       << "Name"          << "\t"
                       << "Type"          << "\t"
                       << "Location"      << "\t"
                       << "Path"          << "\t"
                       << "Label"         << "\t"
                       << "FileSystem"    << "\t"
                       << "Total"         << "\t"
                       << "Free"          << "\t"
                       << "Brand"    << "\t"
                       << "Model"    << "\t"
                       << "SerialNumber"  << "\t"
                       << "BuildDate"     << "\t"
                       << "ContentType"   << "\t"
                       << "Container"     << "\t"
                       << "Comment"       << "\t"
                       << '\n';

                newStorageFile.close();

                return;
            }
        }

        //Device mapping
        QFile newMappingFile(mappingFilePath);
        if(!newMappingFile.open(QIODevice::ReadOnly)) {

            if (newMappingFile.open(QFile::WriteOnly | QFile::Text)) {

                QTextStream stream(&newMappingFile);

                stream  << "ID"               << "\t"
                        << "Name"             << "\t"
                        << "Type"             << "\t"
                        << "Device source ID" << "\t"
                        << "Device target ID" << "\t"
                        << "BackUp Last Date" << "\t"
                        << "Backup Last Size" << "\t"
                        << '\n';

                newMappingFile.close();

                return;
            }
        }
    }
}

//File loading-----------------------------------------------------------
bool Collection::load()
{//Load collection
    //Reset key values and clear database in "Memory" mode
    dbSchemaVersion ="";
    clearDatabaseData();

    //Check if new collection (the folder would be empty)
    QDir dir(folder);
    dir.setFilter(QDir::AllEntries | QDir::NoDotAndDotDot);
    if(dir.entryList().isEmpty()){
        dbSchemaVersion = "3.2";
        setDatabaseSchemaVersion();
    }

    //Generate collection files paths and statistics parameters
    generateCollectionFilesPaths();
    generateCollectionFiles();

    //Load Files to database
    loadParameterFileToTable();
    loadDeviceFileToTable();
    loadStorageFileToTable();
    loadCatalogFilesToTable();
    loadSearchHistoryFileToTable();
    loadMappingFileToTable();
    loadCatalogFilterFileToTable();

    //Add a default storage device, to force any new catalog to have one
    bool defaultsCreated = insertPhysicalStorageGroup();

    return defaultsCreated;

}
//----------------------------------------------------------------------
void Collection::clearDatabaseData()
{   //Clear database date in the context of Memory mode, prior to reloading files to tables
    if(databaseMode=="Memory"){

        // MEMORY SAFETY: Ensure database connection is valid before executing queries
        QSqlDatabase db = QSqlDatabase::database(m_connectionName);
        if (!db.isValid() || !db.isOpen()) {
            qWarning() << "WARNING: Database connection invalid - skipping clearDatabaseData";
            return;
        }

        // Disable foreign key constraints temporarily to avoid constraint violations (SQLite-specific)
        QSqlQuery pragmaQuery(db);
        if (Database::getDatabaseType(m_connectionName) == Database::DatabaseType::SQLite) {
            pragmaQuery.exec("PRAGMA foreign_keys = OFF");
        }

        // Execute DELETE queries in dependency order to avoid foreign key issues
        QSqlQuery queryDelete(db);

        //QSqlQuery queryDelete(QSqlDatabase::database(m_connectionName));
        queryDelete.exec("DELETE FROM statistics_device");
        queryDelete.exec("DELETE FROM device_mapping");
        queryDelete.exec("DELETE FROM catalog_filter");
        queryDelete.exec("DELETE FROM tag");
        queryDelete.exec("DELETE FROM search");
        queryDelete.exec("DELETE FROM folder");
        queryDelete.exec("DELETE FROM filetemp");
        queryDelete.exec("DELETE FROM file");
        queryDelete.exec("DELETE FROM parameter");
        queryDelete.exec("DELETE FROM catalog");
        queryDelete.exec("DELETE FROM storage");
        queryDelete.exec("DELETE FROM device");

        // Re-enable foreign key constraints (SQLite-specific)
        if (Database::getDatabaseType(m_connectionName) == Database::DatabaseType::SQLite) {
            pragmaQuery.exec("PRAGMA foreign_keys = ON");
        }

    }
}
//----------------------------------------------------------------------
bool Collection::loadAllCatalogFiles(std::function<bool(int, int, const QString &)> progressCallback)
{//Load all catalog files to memory
    if(databaseMode=="Memory"){
        // Get total file count for progress reporting when a callback is provided
        int totalFileCount = 0;
        if (progressCallback) {
            QSqlQuery countQuery(QSqlDatabase::database(m_connectionName));
            countQuery.prepare(QLatin1String(R"(
                SELECT SUM(device_total_file_count)
                FROM device
                WHERE device_type = 'Catalog'
                AND device_group_id = 0
            )"));
            countQuery.exec();
            if (countQuery.next())
                totalFileCount = countQuery.value(0).toInt();
        }

        QSqlQuery query(QSqlDatabase::database(m_connectionName));
        query.prepare(QLatin1String(R"(
            SELECT device_id, device_name, device_total_file_count
            FROM device
            WHERE device_type = 'Catalog'
        )"));
        query.exec();

        int filesLoaded = 0;
        while (query.next()) {
            Device tempDevice;
            tempDevice.ID = query.value(0).toInt();
            QString deviceName = query.value(1).toString();
            int deviceFileCount = query.value(2).toInt();

            tempDevice.loadDevice(m_connectionName);
            QMutex tempMutex;
            bool tempStopRequested = false;
            tempDevice.catalog->loadCatalogFileListToTable(tempMutex, tempStopRequested);

            filesLoaded += deviceFileCount;

            if (progressCallback && !progressCallback(filesLoaded, totalFileCount, deviceName))
                return false; // cancelled
        }
    }
    return true;
}
//----------------------------------------------------------------------
void Collection::loadDeviceFileToTable()
{
    if(databaseMode=="Memory"){
        // Clear table
        QSqlQuery query(QSqlDatabase::database(m_connectionName));
        QString querySQL = QLatin1String(R"(DELETE FROM device)");
        query.prepare(querySQL);
        query.exec();

        // Define storage file and prepare stream
        QFile deviceFile(deviceFilePath);
        QTextStream textStream(&deviceFile);

        // Open file or create it
        if(!deviceFile.open(QIODevice::ReadOnly)) {
            // Create it, if it does not exist
            QFile newDeviceFile(deviceFilePath);
            if (newDeviceFile.open(QFile::WriteOnly | QFile::Text)) {
                QTextStream stream(&newDeviceFile);
                stream << "ID\tParent ID\tName\tType\tExternalID\tPath\t"
                       << "total_file_size\ttotal_file_count\ttotal_space\t"
                       << "free_space\tactive\tgroupID\tdate updated\torder\tcomment\tarchived\n";
                newDeviceFile.close();
            } else {
                qWarning() << "WARNING: DEBUG: Failed to create device file:" << newDeviceFile.errorString();
                // Optionally: return early or handle the error appropriately
            }
        }

        // Load Device lines to table.
        // The header tells us which format this file is in: one written before
        // the comment column existed had its free-text fields written raw, and
        // unescaping it would turn a device literally named "Backup\test" into
        // one with a tab in its name. Only a file that declares the comment
        // column is unescaped (SpecDeviceComment.md).
        bool escapedFormat = false;
        while (true)
        {
            QString line = textStream.readLine();
            if (line.isNull())
                break;
            else
                if (line.left(2)=="ID"){ // Header line
                    escapedFormat = line.split('\t').contains(QLatin1String("comment"));
                }
                else {

                    // Split the string with tabulation into a list
                    QStringList fieldList = line.split('\t');
                    // Check if the line has enough fields
                    if (fieldList.size() < 14) {
                        qWarning() << "WARNING: DEBUG: Collection::loadDeviceFileToTable() / Invalid line format:" << line;
                        continue; // Skip this line if it doesn't have enough fields
                    }
                    QSqlQuery insertQuery(QSqlDatabase::database(m_connectionName));
                    querySQL = QLatin1String(R"(
                        INSERT INTO device (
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
                                        device_order,
                                        device_comment,
                                        device_archived )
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
                                        :device_order,
                                        :device_comment,
                                        :device_archived )
                    )");
                    insertQuery.prepare(querySQL);
                    insertQuery.bindValue(":device_id", fieldList[0].toInt());
                    insertQuery.bindValue(":device_parent_id", fieldList[1].toInt());
                    const auto readField = [escapedFormat](const QString &raw) {
                        return escapedFormat ? unescapeHistoryField(raw) : raw;
                    };
                    insertQuery.bindValue(":device_name", readField(fieldList[2]));
                    if(fieldList.size() > 3){ // Prevent issues with old files
                        insertQuery.bindValue(":device_type", fieldList[3]);
                        insertQuery.bindValue(":device_external_id", fieldList[4].toInt());
                        // Before 3.1 a search-results catalog had the placeholder EXPORT;
                        // its type is read from its .idx file (SRS-C10)
                        const QString devicePath = readField(fieldList[5]);
                        const bool isPlaceholder = fieldList[3] == QLatin1String("Catalog")
                                                   && devicePath == QLatin1String("EXPORT");
                        insertQuery.bindValue(":device_path", isPlaceholder ? QStringLiteral("") : devicePath);
                        insertQuery.bindValue(":device_total_file_size", fieldList[6].toLongLong());
                        insertQuery.bindValue(":device_total_file_count", fieldList[7].toLongLong());
                        insertQuery.bindValue(":device_total_space", fieldList[8].toLongLong());
                        insertQuery.bindValue(":device_free_space", fieldList[9].toLongLong());
                        if(fieldList.size() > 10) {
                            // Convert string to boolean properly
                            bool activeValue = (fieldList[10].toLower() == "true" ||
                                                fieldList[10] == "1");
                            insertQuery.bindValue(":device_active", activeValue);
                        } else {
                            insertQuery.bindValue(":device_active", false); // Default
                        }
                        insertQuery.bindValue(":device_group_id", fieldList[11].toInt());
                        insertQuery.bindValue(":device_date_updated", fieldList[12]);
                        insertQuery.bindValue(":device_order", fieldList[13].toInt());
                    }
                    // Absent from every legacy file, so bound separately and
                    // defaulted to empty rather than assumed present.
                    insertQuery.bindValue(":device_comment",
                                          fieldList.size() > 14 ? readField(fieldList[14])
                                                                : QString());
                    // Absent before 3.2: not archived (DAR-C4)
                    insertQuery.bindValue(":device_archived",
                                          fieldList.size() > 15 ? fieldList[15].toInt() : 0);
                    insertQuery.exec();
                }
        }
        deviceFile.close();
    }
}
//----------------------------------------------------------------------
void Collection::loadCatalogFilesToTable()
{
    if(databaseMode=="Memory"){
        //Clear catalog table
        QSqlQuery queryDelete(QSqlDatabase::database(m_connectionName));
        queryDelete.prepare( "DELETE FROM catalog" );
        queryDelete.exec();

        //Iterate in the directory to create a list of files and sort it
        QStringList catalogFileExtensions;
        catalogFileExtensions << "*.idx";

        QDirIterator iterator(folder, catalogFileExtensions, QDir::Files, QDirIterator::Subdirectories);
        while (iterator.hasNext()){

            // Iterate to the next file
            QString path = iterator.next();
            QFile catalogFile(path);

            // Get file info
            QFileInfo catalogFileInfo(catalogFile);

            // Verify that the file can be opened
            if(!catalogFile.open(QIODevice::ReadOnly)) {
                qWarning() << "WARNING: DEBUG: loadCatalogFilesToTable() / Could not open catalog file:" << catalogFile.errorString();
                return;
            }

            //Prepare a textsteam for the file
            QTextStream textStreamCatalogs(&catalogFile);

            //Read the header lines and put values in a stringlist, by position
            //except the source type, found by its tag (absent before 3.1, SRS-C10)
            QStringList catalogValues;
            QString sourceType;
            QString line;
            QString value;
            for (int i=0; i<14; i++) {
                line = textStreamCatalogs.readLine();
                if (line.startsWith(QLatin1String("<catalogSourceType>"))) {
                    sourceType = line.mid(line.indexOf('>') + 1);
                    continue;
                }
                if (line !="" and QVariant(line.at(0)).toString()=="<"){
                    value = line.right(line.size() - line.indexOf(">") - 1);
                    if (value =="") catalogValues << "";
                    else catalogValues << value;
                }
            }
            if (catalogValues.count()== 7) catalogValues << "false"; //for older catalog without isFullDevice
            if (catalogValues.count()== 8) catalogValues << "false"; //for older catalog without includeMetadata (v2.7)
            if (catalogValues.count()== 9) catalogValues << "";      //for older catalog without appVersion (v2.7)
            if (catalogValues.count()==10) catalogValues << 0;       //for older catalog without ID (v2.8)
            if (catalogValues.count()==11) catalogValues.insert(9, "None");  //for older catalog without includeChecksum (v2.9)
            if (catalogValues.count()==12) catalogValues.insert(7, "true");  //for older catalog without includeSubDir (v2.12)

            if(catalogValues.length()>0){
                //Insert a line in the table with available data

                Catalog newCatalog;
                newCatalog.setConnectionName(m_connectionName); // use this collection's connection
                newCatalog.ID               = catalogValues[12].toInt(); //catalog_id
                newCatalog.filePath         = path; //catalog_file_path
                newCatalog.dateUpdated      = catalogFileInfo.lastModified();//.toString("yyyy-MM-dd hh:mm:ss"); //catalog_date_updated
                newCatalog.sourcePath       = catalogValues[0]; // in memory only: the device holds the path
                newCatalog.fileCount        = catalogValues[1].toLongLong(); // in memory only: the device holds the totals
                newCatalog.totalFileSize    = catalogValues[2].toLongLong(); // in memory only: the device holds the totals
                newCatalog.includeHidden    = catalogValues[3].compare("true", Qt::CaseInsensitive) == 0; //catalog_include_hidden
                newCatalog.fileType         = catalogValues[4]; //catalog_file_type
                // catalogValues[5] is the <catalogStorage> slot, never read (STI-C13)
                newCatalog.includeSymblinks = catalogValues[6].compare("true", Qt::CaseInsensitive) == 0; //catalog_include_symblinks
                newCatalog.includeSubDir    = catalogValues[7].compare("true", Qt::CaseInsensitive) == 0; //catalog_include_sub_dir
                newCatalog.isFullDevice     = catalogValues[8].compare("true", Qt::CaseInsensitive) == 0; //catalog_is_full_device
                newCatalog.includeMetadata  = catalogValues[9];
                if (newCatalog.includeMetadata == "false") {
                    newCatalog.includeMetadata = Catalog::METADATA_NONE;
                }
                newCatalog.includeChecksum  = catalogValues[10]; //catalog_include_checksum
                if (newCatalog.includeChecksum == "false" || newCatalog.includeChecksum.isEmpty()) {
                    newCatalog.includeChecksum = Catalog::CHECKSUM_NONE;
                }
                newCatalog.appVersion       = catalogValues[11]; //catalog_app_version
                // Written by 3.0 or older, or rewritten by it: the path tells
                if (sourceType.isEmpty())
                    sourceType = (newCatalog.sourcePath == QLatin1String("EXPORT"))
                                     ? Catalog::SOURCE_SEARCH_RESULTS : Catalog::SOURCE_FOLDER;
                newCatalog.sourceType       = sourceType; //catalog_source_type
                newCatalog.insertCatalog();
            }
            catalogFile.close();
        }
    }
}
//----------------------------------------------------------------------
void Collection::loadStorageFileToTable()
{//load Storage file data to its table
    if (databaseMode=="Memory"){

        //Define storage file and prepare stream
        QFile storageFile(storageFilePath);
        QTextStream textStream(&storageFile);

        QSqlQuery queryDelete(QSqlDatabase::database(m_connectionName));
        queryDelete.prepare( "DELETE FROM storage" );

        //Open file or return information
        if(!storageFile.open(QIODevice::ReadOnly)) {
            queryDelete.exec();
            return;
        }

        //Test file validity (application breaks between v0.13 and v0.14)
        QString line = textStream.readLine();
        if (line.left(2)!="ID"){
            qWarning() << "WARNING: DEBUG: loadStorageFileToTable() / Storage file is not valid, cannot load it to table: " << storageFilePath;
            return;
        }

        //Clear all entries of the current table
        queryDelete.exec();

        //Load storage device lines to table
        while (true)
        {

            QString line = textStream.readLine();
            if (line.isNull())
                break;
            else
                if (line.left(2)!="ID"){//skip the first line with headers

                    //Split the string with tabulation into a list
                    QStringList fieldList = line.split('\t');

                    QString querySQL = QLatin1String(R"(
                        INSERT INTO storage(
                                        storage_id,
                                        storage_type,
                                        storage_label,
                                        storage_file_system,
                                        storage_brand,
                                        storage_model,
                                        storage_serial_number,
                                        storage_build_date,
                                        storage_comment1,
                                        storage_comment2,
                                        storage_comment3,
                                        storage_picture_path,
                                        storage_user_id)
                                  values(
                                        :storage_id,
                                        :storage_type,
                                        :storage_label,
                                        :storage_file_system,
                                        :storage_brand,
                                        :storage_model,
                                        :storage_serial_number,
                                        :storage_build_date,
                                        :storage_comment1,
                                        :storage_comment2,
                                        :storage_comment3,
                                        :storage_picture_path,
                                        :storage_user_id)
                                )");

                    QSqlQuery insertQuery(QSqlDatabase::database(m_connectionName));
                    insertQuery.prepare(querySQL);
                    insertQuery.bindValue(":storage_id",            fieldList[0].toInt());
                    // fieldList[1] is the Name column, kept in the file format
                    // but never read: the device name is the only name (STI-C13).
                    insertQuery.bindValue(":storage_type",          fieldList[2]);
                    // fieldList[4] is the Path column, kept in the file format
                    // but never read: the path lives on the device (STI-C19).
                    insertQuery.bindValue(":storage_label",         fieldList[5]);
                    insertQuery.bindValue(":storage_file_system",   fieldList[6]);
                    // fieldList[3] (Location), [7] (TotalSpace) and [8] (FreeSpace) are
                    // kept in the file format but never read: STI-C20.
                    insertQuery.bindValue(":storage_brand",         fieldList[9]);
                    insertQuery.bindValue(":storage_model",         fieldList[10]);
                    insertQuery.bindValue(":storage_serial_number", fieldList[11]);
                    insertQuery.bindValue(":storage_build_date",    fieldList[12]);
                    insertQuery.bindValue(":storage_comment1",      fieldList[13]);
                    insertQuery.bindValue(":storage_comment2",      fieldList[14]);
                    insertQuery.bindValue(":storage_comment3",      fieldList[15]);
                    insertQuery.bindValue(":storage_picture_path",  fieldList.size() > 16 ? fieldList[16] : "");
                    // 18th field (STI-C5). Files written before this change have 17,
                    // so fall back to the internal id — the same value the upgrade
                    // back-fill uses, so a Memory collection reads back consistently.
                    insertQuery.bindValue(":storage_user_id",       fieldList.size() > 17
                                                                        ? fieldList[17].toInt()
                                                                        : fieldList[0].toInt());

                    if(line!="")
                        insertQuery.exec();
                }
        }
        storageFile.close();
    }
}
//----------------------------------------------------------------------
void Collection::loadStatisticsDeviceFileToTable()
{// Load the contents of the storage statistics file into the database
    if(databaseMode=="Memory"){
        //Clear database table
        QSqlQuery deleteQuery(QSqlDatabase::database(m_connectionName));
        deleteQuery.exec("DELETE FROM statistics_device");

        //Get infos stored in the file
        QFile statisticsDeviceFile(statisticsDeviceFilePath);
        if(!statisticsDeviceFile.open(QIODevice::ReadOnly)) {
            return;
        }

        QTextStream textStream(&statisticsDeviceFile);

        //Prepare query to load file info
        QSqlQuery insertQuery(QSqlDatabase::database(m_connectionName));
        QString insertSQL = QLatin1String(R"(
                                    INSERT INTO statistics_device (
                                                date_time               ,
                                                device_id               ,
                                                device_name             ,
                                                device_type             ,
                                                device_file_count       ,
                                                device_total_file_size  ,
                                                device_free_space       ,
                                                device_total_space      ,
                                                record_type             )
                                    VALUES(
                                                :date_time              ,
                                                :device_id              ,
                                                :device_name            ,
                                                :device_type            ,
                                                :device_file_count      ,
                                                :device_total_file_size ,
                                                :device_free_space      ,
                                                :device_total_space     ,
                                                :record_type            )
                                                )");
        insertQuery.prepare(insertSQL);

        //Set temporary values
        QString     line;
        QStringList fieldList;
        QString     dateTime;
        int         deviceID = 0;
        QString     deviceName;
        QString     deviceType;
        qint64      deviceFileCount = 0;
        qint64      deviceTotalFileSize = 0;
        qint64      deviceFreeSpace = 0;
        qint64      deviceTotalSpace = 0;
        QString     recordType;

        //Skip first header line
        line = textStream.readLine();

        //Load file to database
        while (!textStream.atEnd())
        {
            line = textStream.readLine();
            if (line.isNull()) //stop when line is null
                break;
            else //parse the line and load to db
            {
                //Split the string with \t (tabulation) into a list
                fieldList.clear();
                fieldList = line.split('\t');

                if(fieldList.count()==9){
                    dateTime            = fieldList[0];
                    deviceID            = fieldList[1].toInt();
                    deviceName          = fieldList[2];
                    deviceType          = fieldList[3];
                    deviceFileCount     = fieldList[4].toLongLong();
                    deviceTotalFileSize = fieldList[5].toLongLong();
                    deviceFreeSpace     = fieldList[6].toLongLong();
                    deviceTotalSpace    = fieldList[7].toLongLong();
                    recordType          = fieldList[8];
                }

                //Append data to the database
                insertQuery.bindValue(":date_time", dateTime);
                insertQuery.bindValue(":device_id", deviceID);
                insertQuery.bindValue(":device_name", deviceName);
                insertQuery.bindValue(":device_type", deviceType);
                insertQuery.bindValue(":device_file_count", QString::number(deviceFileCount));
                insertQuery.bindValue(":device_total_file_size", QString::number(deviceTotalFileSize));
                insertQuery.bindValue(":device_free_space", QString::number(deviceFreeSpace));
                insertQuery.bindValue(":device_total_space", QString::number(deviceTotalSpace));
                insertQuery.bindValue(":record_type", recordType);
                insertQuery.exec();
            }
        }
    }
}
//----------------------------------------------------------------------
void Collection::loadParameterFileToTable()
{// Load the contents of the storage statistics file into the database
    if(databaseMode=="Memory"){
        //Clear database table
        QSqlQuery deleteQuery(QSqlDatabase::database(m_connectionName));
        deleteQuery.exec("DELETE FROM parameters");

        //Get data stored in the file
        QFile parametersFile(parameterFilePath);
        if(parametersFile.open(QIODevice::ReadOnly)) {
            QTextStream textStream(&parametersFile);

            //Prepare query to load file info
            QSqlQuery insertQuery(QSqlDatabase::database(m_connectionName));
            QString insertSQL = QLatin1String(R"(
                                        INSERT INTO parameter (
                                                    parameter_name,
                                                    parameter_type,
                                                    parameter_value1,
                                                    parameter_value2)
                                        VALUES(
                                                    :parameter_name,
                                                    :parameter_type,
                                                    :parameter_value1,
                                                    :parameter_value2)
                                )");
            insertQuery.prepare(insertSQL);

            //Set temporary values
            QString     line;

            //Skip headers line
            textStream.readLine();

            //Load file to database
            while (!textStream.atEnd())
            {
                line = textStream.readLine();

                //Split the string with tabulation into a list
                QStringList fieldList = line.split('\t');
                if (line.isNull())
                    break;
                else
                {
                    //Append data to the database
                    insertQuery.bindValue(":parameter_name", fieldList[0]);
                    insertQuery.bindValue(":parameter_type", fieldList[1]);
                    insertQuery.bindValue(":parameter_value1", fieldList[2]);
                    insertQuery.bindValue(":parameter_value2", fieldList.size() > 3 ? fieldList[3] : "");
                    insertQuery.exec();
                }
            }
        }
        else{
            qWarning() << "WARNING: DEBUG: Could not open parameters.csv:" << parametersFile.errorString();
        }
    }

    //Get collection version
    QSqlQuery queryVersion(QSqlDatabase::database(m_connectionName));
    QString queryVersionSQL = QLatin1String(R"(
                                    SELECT parameter_value1
                                    FROM parameter
                                    WHERE parameter_type =:parameter_type
                                    AND parameter_name =:parameter_name
                                )");
    queryVersion.prepare(queryVersionSQL);
    queryVersion.bindValue(":parameter_type", "collection");
    queryVersion.bindValue(":parameter_name", "version");
    queryVersion.exec();

    while(queryVersion.next()){
        dbSchemaVersion = queryVersion.value(0).toString();
    }
}
//----------------------------------------------------------------------
void Collection::loadSearchHistoryFileToTable()
{
    if(databaseMode=="Memory"){

        //Define storage file and prepare stream
        QFile searchFile(searchHistoryFilePath);
        QTextStream textStream(&searchFile);

        QSqlQuery queryDelete(QSqlDatabase::database(m_connectionName));
        queryDelete.prepare( "DELETE FROM search" );

        //Open file or return information
        if(!searchFile.open(QIODevice::ReadOnly)) {
            return;
        }
        //Clear all entries of the current table
        queryDelete.exec();
        //Skip headers
        QString line = textStream.readLine();
        if(line.left(4)=="date"){
            while (true)
            {
                QString line = textStream.readLine();
                if (line.isNull())
                    break;
                else
                    if (line.left(2)!="ID"){//test the validity of the file

                        //Split the string with tabulation into a list
                        QStringList fieldList = line.split('\t');

                        //Restore any delimiter that was escaped on write
                        for (QString &field : fieldList)
                            field = unescapeHistoryField(field);

                        //add empty values to support the addition of new fields to files from older versions
                        int  targetFieldsCount = 56;
                        int currentFiledsCount = fieldList.count();
                        int    diffFieldsCount = targetFieldsCount - currentFiledsCount;
                        if(diffFieldsCount !=0){
                            for(int i=0; i<diffFieldsCount; i++){
                                fieldList.append("");
                            }
                        }

                        QSqlQuery insertQuery(QSqlDatabase::database(m_connectionName));
                        QString insertQuerySQL = QLatin1String(R"(
                                                INSERT INTO search(
                                                    date_time,
                                                    text_checked,
                                                    text_phrase,
                                                    text_criteria,
                                                    text_search_in,
                                                    file_type,
                                                    file_size_checked,
                                                    file_size_min,
                                                    file_size_min_unit,
                                                    file_size_max,
                                                    file_size_max_unit,
                                                    date_modified_checked,
                                                    date_modified_min,
                                                    date_modified_max,
                                                    duplicates_checked,
                                                    duplicates_name,
                                                    duplicates_size,
                                                    duplicates_date_modified,
                                                    differences_checked,
                                                    differences_name,
                                                    differences_size,
                                                    differences_date_modified,
                                                    differences_catalogs,
                                                    show_folders,
                                                    tag_checked,
                                                    tag,
                                                    search_catalog_checked,
                                                    search_directory_checked,
                                                    selected_directory,
                                                    text_exclude,
                                                    case_sensitive,
                                                    file_type_checked,
                                                    file_criteria_checked,
                                                    folder_criteria_checked,
                                                    selected_device_ID_list,
                                                    duplicates_checksum,
                                                    duplicates_checksum_equal,
                                                    duplicates_compare_checked,
                                                    duplicates_device1_ID,
                                                    duplicates_device2_ID,
                                                    differences_checksum,
                                                    differences_checksum_equal,
                                                    metadata_checked,
                                                    metadata_text_checked,
                                                    metadata_text_search,
                                                    metadata_size_checked,
                                                    metadata_size_min_height,
                                                    metadata_size_max_height,
                                                    metadata_size_min_width,
                                                    metadata_size_max_width,
                                                    metadata_duration_checked,
                                                    metadata_duration_min,
                                                    metadata_duration_max
                                                    )
                                                VALUES(
                                                    :date_time,
                                                    :text_checked,
                                                    :text_phrase,
                                                    :text_criteria,
                                                    :text_search_in,
                                                    :file_type,
                                                    :file_size_checked,
                                                    :file_size_min,
                                                    :file_size_min_unit,
                                                    :file_size_max,
                                                    :file_size_max_unit,
                                                    :date_modified_checked,
                                                    :date_modified_min,
                                                    :date_modified_max,
                                                    :duplicates_checked,
                                                    :duplicates_name,
                                                    :duplicates_size,
                                                    :duplicates_date_modified,
                                                    :differences_checked,
                                                    :differences_name,
                                                    :differences_size,
                                                    :differences_date_modified,
                                                    :differences_catalogs,
                                                    :show_folders,
                                                    :tag_checked,
                                                    :tag,
                                                    :search_catalog_checked,
                                                    :search_directory_checked,
                                                    :selected_directory,
                                                    :text_exclude,
                                                    :case_sensitive,
                                                    :file_type_checked,
                                                    :file_criteria_checked,
                                                    :folder_criteria_checked,
                                                    :selected_device_ID_list,
                                                    :duplicates_checksum,
                                                    :duplicates_checksum_equal,
                                                    :duplicates_compare_checked,
                                                    :duplicates_device1_ID,
                                                    :duplicates_device2_ID,
                                                    :differences_checksum,
                                                    :differences_checksum_equal,
                                                    :metadata_checked,
                                                    :metadata_text_checked,
                                                    :metadata_text_search,
                                                    :metadata_size_checked,
                                                    :metadata_size_min_height,
                                                    :metadata_size_max_height,
                                                    :metadata_size_min_width,
                                                    :metadata_size_max_width,
                                                    :metadata_duration_checked,
                                                    :metadata_duration_min,
                                                    :metadata_duration_max
                                                    )
                                                )");

                        insertQuery.prepare(insertQuerySQL);
                        insertQuery.bindValue(":date_time",                 fieldList[0]);
                        insertQuery.bindValue(":text_checked",              fieldList[1]);
                        insertQuery.bindValue(":text_phrase",               fieldList[2]);
                        insertQuery.bindValue(":text_criteria",             fieldList[3]);
                        insertQuery.bindValue(":text_search_in",            fieldList[4]);
                        insertQuery.bindValue(":file_type",                 fieldList[5]);
                        insertQuery.bindValue(":file_size_checked",         fieldList[6]);
                        insertQuery.bindValue(":file_size_min",             fieldList[7]);
                        insertQuery.bindValue(":file_size_min_unit",        fieldList[8]);
                        insertQuery.bindValue(":file_size_max",             fieldList[9]);
                        insertQuery.bindValue(":file_size_max_unit",        fieldList[10]);
                        insertQuery.bindValue(":date_modified_checked",     fieldList[11]);
                        insertQuery.bindValue(":date_modified_min",         fieldList[12]);
                        insertQuery.bindValue(":date_modified_max",         fieldList[13]);
                        insertQuery.bindValue(":duplicates_checked",        fieldList[14]);
                        insertQuery.bindValue(":duplicates_name",           fieldList[15]);
                        insertQuery.bindValue(":duplicates_size",           fieldList[16]);
                        insertQuery.bindValue(":duplicates_date_modified",  fieldList[17]);
                        insertQuery.bindValue(":show_folders",              fieldList[18]);
                        insertQuery.bindValue(":tag_checked",               fieldList[19]);
                        insertQuery.bindValue(":tag",                       fieldList[20]);
                        // fieldList[21] (search_location) kept in the file format, never read
                        // fieldList[22], [23] (search_storage, search_catalog) kept in the file format, never read
                        insertQuery.bindValue(":search_catalog_checked",    fieldList[24]);
                        insertQuery.bindValue(":search_directory_checked",  fieldList[25]);
                        insertQuery.bindValue(":selected_directory",        fieldList[26]);
                        insertQuery.bindValue(":text_exclude",              fieldList[27]);
                        insertQuery.bindValue(":case_sensitive",            fieldList[28]);
                        insertQuery.bindValue(":differences_checked",       fieldList[29]);
                        insertQuery.bindValue(":differences_name",          fieldList[30]);
                        insertQuery.bindValue(":differences_size",          fieldList[31]);
                        insertQuery.bindValue(":differences_date_modified", fieldList[32]);
                        insertQuery.bindValue(":differences_catalogs",      fieldList[33]);
                        insertQuery.bindValue(":file_type_checked",         fieldList[34]);
                        insertQuery.bindValue(":file_criteria_checked",     fieldList[35]);
                        insertQuery.bindValue(":folder_criteria_checked",   fieldList[36]);
                        insertQuery.bindValue(":selected_device_ID_list",   fieldList[37]);
                        insertQuery.bindValue(":duplicates_checksum",       fieldList[38]);
                        insertQuery.bindValue(":duplicates_checksum_equal", fieldList[39]);
                        insertQuery.bindValue(":duplicates_compare_checked",fieldList[40]);
                        insertQuery.bindValue(":duplicates_device1_ID",     fieldList[41]);
                        insertQuery.bindValue(":duplicates_device2_ID",     fieldList[42]);
                        insertQuery.bindValue(":differences_checksum",       fieldList[43]);
                        insertQuery.bindValue(":differences_checksum_equal",  fieldList[44]);
                        insertQuery.bindValue(":metadata_checked",           fieldList[45]);
                        insertQuery.bindValue(":metadata_text_checked",      fieldList[46]);
                        insertQuery.bindValue(":metadata_text_search",       fieldList[47]);
                        insertQuery.bindValue(":metadata_size_checked",      fieldList[48]);
                        insertQuery.bindValue(":metadata_size_min_height",   fieldList[49]);
                        insertQuery.bindValue(":metadata_size_max_height",   fieldList[50]);
                        insertQuery.bindValue(":metadata_size_min_width",    fieldList[51]);
                        insertQuery.bindValue(":metadata_size_max_width",    fieldList[52]);
                        insertQuery.bindValue(":metadata_duration_checked",  fieldList[53]);
                        insertQuery.bindValue(":metadata_duration_min",      fieldList[54]);
                        insertQuery.bindValue(":metadata_duration_max",      fieldList[55]);
                        insertQuery.exec();
                    }
            }
            searchFile.close();
        }
    }
}
//----------------------------------------------------------------------
void Collection::loadTagFileToTable()
{
    if(databaseMode=="Memory"){

        //Define storage file and prepare stream
        QFile tagFile(tagFilePath);
        QTextStream textStream(&tagFile);

        QSqlQuery queryDelete(QSqlDatabase::database(m_connectionName));
        queryDelete.prepare( "DELETE FROM tag" );

        //Open file or return information
        if(!tagFile.open(QIODevice::ReadOnly)) {
            return;
        }
        //Clear all entries of the current table
        queryDelete.exec();

        //Skip headers
        QString line = textStream.readLine();
        if(line.left(2)=="ID"){
            while (true)
            {
                line = textStream.readLine();
                if (line.isNull())
                    break;
                else
                {    //Split the string with tabulation into a list
                    QStringList fieldList = line.split('\t');
                    QSqlQuery insertQuery(QSqlDatabase::database(m_connectionName));
                    QString insertQuerySQL = QLatin1String(R"(
                                            INSERT INTO tag(
                                                ID,
                                                name,
                                                path,
                                                type,
                                                date_time)
                                            VALUES(
                                                :ID,
                                                :name,
                                                :path,
                                                :type,
                                                :date_time)
                                            )");
                    insertQuery.prepare(insertQuerySQL);
                    insertQuery.bindValue(":ID",        fieldList[0].toInt());
                    insertQuery.bindValue(":name",      fieldList[1]);
                    insertQuery.bindValue(":path",      fieldList[2]);
                    insertQuery.bindValue(":type",      fieldList[3]);
                    insertQuery.bindValue(":date_time", fieldList[4]);
                    insertQuery.exec();
                }
            }
            tagFile.close();
        }
    }
}
//----------------------------------------------------------------------
void Collection::loadMappingFileToTable()
{
    if(databaseMode=="Memory"){

        //Define storage file and prepare stream
        QFile mappingFile(mappingFilePath);
        QTextStream textStream(&mappingFile);

        QSqlQuery queryDelete(QSqlDatabase::database(m_connectionName));
        queryDelete.prepare( "DELETE FROM device_mapping" );

        //Open file or return information
        if(!mappingFile.open(QIODevice::ReadOnly)) {
            return;
        }
        //Clear all entries of the current table
        queryDelete.exec();

        //Skip headers
        QString line = textStream.readLine();

        while (true)
        {
            line = textStream.readLine();
            if (line.isNull())
                break;
            else
            {    //Split the string with tabulation into a list
                QStringList fieldList = line.split('\t');
                QSqlQuery insertQuery(QSqlDatabase::database(m_connectionName));
                QString insertQuerySQL = QLatin1String(R"(
                                        INSERT INTO device_mapping(
                                            mapping_id,
                                            mapping_name,
                                            mapping_type,
                                            mapping_device_source_id,
                                            mapping_device_target_id,
                                            mapping_backup_last_date,
                                            mapping_backup_last_size,
                                            mapping_strict_copy,
                                            mapping_conflict_mode,
                                            mapping_source_mode,
                                            mapping_source_collection,
                                            mapping_include_empty_dirs,
                                            mapping_target_structure
                                        )
                                        VALUES(
                                            :mapping_id,
                                            :mapping_name,
                                            :mapping_type,
                                            :mapping_device_source_id,
                                            :mapping_device_target_id,
                                            :mapping_backup_last_date,
                                            :mapping_backup_last_size,
                                            :mapping_strict_copy,
                                            :mapping_conflict_mode,
                                            :mapping_source_mode,
                                            :mapping_source_collection,
                                            :mapping_include_empty_dirs,
                                            :mapping_target_structure
                                        )
                                        )");
                insertQuery.prepare(insertQuerySQL);
                insertQuery.bindValue(":mapping_id",               fieldList[0].toInt());
                insertQuery.bindValue(":mapping_name",             fieldList[1]);
                insertQuery.bindValue(":mapping_type",             fieldList[2]);
                insertQuery.bindValue(":mapping_device_source_id", fieldList[3]);
                insertQuery.bindValue(":mapping_device_target_id", fieldList[4]);
                insertQuery.bindValue(":mapping_backup_last_date", fieldList[5]);
                insertQuery.bindValue(":mapping_backup_last_size", fieldList[6]);
                // field[7] = strict_copy (may be absent in old CSV files — default to 1)
                insertQuery.bindValue(":mapping_strict_copy",      fieldList.size() > 7 ? fieldList[7].toInt() : 1);
                // field[8] = conflict_mode as TEXT (e.g. "Skip", "RenameOldest") — defaults to RenameOldest if absent
                insertQuery.bindValue(":mapping_conflict_mode",
                    fieldList.size() > 8 ? fieldList[8] : QStringLiteral("RenameOldest"));
                // field[9] = source_mode ('Catalog'/'Drive') — defaults to 'Catalog' if absent
                insertQuery.bindValue(":mapping_source_mode",
                    fieldList.size() > 9 ? fieldList[9] : QStringLiteral("Catalog"));
                // field[10] = source_collection path — empty for BackUp mappings, populated for CollectionImport
                insertQuery.bindValue(":mapping_source_collection",
                    fieldList.size() > 10 ? fieldList[10] : QString());
                // field[11] = include_empty_dirs — absent in files written before the
                // option existed, and those mappings replicated empty directories, so
                // they default to 1 (SpecBackup.md BKP-F17).
                insertQuery.bindValue(":mapping_include_empty_dirs",
                    fieldList.size() > 11 ? fieldList[11].toInt() : 1);
                // field[12] = target_structure (Results links, SpecBackup.md BKP-C21) — absent
                // in files written before 3.1, or unknown: Mirror
                insertQuery.bindValue(":mapping_target_structure",
                    targetStructureToString(targetStructureIsFlat(fieldList.value(12))));
                insertQuery.exec();
            }
        }
        mappingFile.close();
    }
}
//----------------------------------------------------------------------
void Collection::loadCatalogFilterFileToTable()
{
    if (databaseMode == "Memory") {
        QFile filterFile(catalogFilterFilePath);
        QTextStream textStream(&filterFile);

        QSqlQuery queryDelete(QSqlDatabase::database(m_connectionName));
        queryDelete.prepare("DELETE FROM catalog_filter");

        if (!filterFile.open(QIODevice::ReadOnly)) {
            return; // File does not exist yet — nothing to load
        }
        queryDelete.exec();

        // Skip header line
        textStream.readLine();

        while (true) {
            QString line = textStream.readLine();
            if (line.isNull())
                break;
            QStringList fields = line.split('\t');
            if (fields.size() < 3)
                continue;
            QSqlQuery insertQuery(QSqlDatabase::database(m_connectionName));
            insertQuery.prepare(QLatin1String(R"(
                INSERT OR IGNORE INTO catalog_filter (filter_catalog_id, filter_type, filter_value)
                VALUES (:catalog_id, :type, :value)
            )"));
            insertQuery.bindValue(":catalog_id", fields[0].toInt());
            insertQuery.bindValue(":type",       fields[1]);
            insertQuery.bindValue(":value",      fields[2]);
            insertQuery.exec();
        }
        filterFile.close();
    }
}
//----------------------------------------------------------------------
//File saving ----------------------------------------------------------
void Collection::saveDeviceTableToFile()
{
    if (databaseMode == "Memory"){
        QFile deviceFile(deviceFilePath);

        //Get data
        QSqlQuery query(QSqlDatabase::database(m_connectionName));
        QString querySQL = QLatin1String(R"(
                                    SELECT
                                            device_id                  ,
                                            device_parent_id           ,
                                            device_name                ,
                                            device_type                ,
                                            device_external_id         ,
                                            device_path                ,
                                            device_total_file_size     ,
                                            device_total_file_count    ,
                                            device_total_space         ,
                                            device_free_space          ,
                                            device_active              ,
                                            device_group_id            ,
                                            device_date_updated        ,
                                            device_order               ,
                                            device_comment             ,
                                            device_archived
                                    FROM device
                            )");
        query.prepare(querySQL);
        if (!query.exec()) {
            // Opening the file below truncates it. Bailing out here keeps the
            // previous contents: a failed SELECT — a column missing after an
            // incomplete migration, for instance — would otherwise replace every
            // device with a header-only file.
            qWarning() << "WARNING: Collection::saveDeviceTableToFile() / device query failed, "
                          "keeping the existing file:" << query.lastError().text();
            return;
        }

        //Write data
        if (deviceFile.open(QFile::WriteOnly | QFile::Text)) {

            QTextStream textStreamToFile(&deviceFile);

            //Prepare header line
            textStreamToFile << "ID"         << "\t"
                             << "Parent ID"  << "\t"
                             << "Name"       << "\t"
                             << "Type"       << "\t"
                             << "ExternalID" << "\t"
                             << "Path"       << "\t"
                             << "total_file_size" << "\t"
                             << "total_file_count"<< "\t"
                             << "total_space"<< "\t"
                             << "free_space" << "\t"
                             << "active"     << "\t"
                             << "groupID"    << "\t"
                             << "date updated"    << "\t"
                             << "order"      << "\t"
                             // The presence of this column is the file-format
                             // marker: a header without it is a legacy file whose
                             // free-text fields were written raw and MUST be read
                             // back raw (SpecDeviceComment.md).
                             << "comment"    << "\t"
                             << "archived"
                             << '\n';

            //Iterate the records and generate lines
            // Free-text columns are escaped: the file is tab-separated and
            // newline-terminated with no quoting, so a tab or newline in a name,
            // a path or a comment would split the record and corrupt every
            // record after it.
            const QSet<int> freeTextColumns = { 2 /*name*/, 5 /*path*/, 14 /*comment*/ };
            while (query.next()) {
                const QSqlRecord record = query.record();
                for (int i=0, recCount = record.count() ; i<recCount ; ++i){
                    if (i>0)
                        textStreamToFile << '\t';
                    const QString value = record.value(i).toString();
                    textStreamToFile << (freeTextColumns.contains(i)
                                             ? escapeHistoryField(value)
                                             : value);
                }
                //Write the result in the file
                textStreamToFile << '\n';
            }
            deviceFile.close();
        }
        else{
        }
    }
}
//----------------------------------------------------------------------
void Collection::saveStorageTableToFile()
{
    if (databaseMode=="Memory"){
        //Prepare export file
        QFile storageFile(storageFilePath);
        QTextStream out(&storageFile);

        //Prepare header line
        out << "ID"            << "\t"
            << "Name"          << "\t"
            << "Type"          << "\t"
            << "Location"      << "\t"
            << "Path"          << "\t"
            << "Label"         << "\t"
            << "FileSystem"    << "\t"
            << "Total"         << "\t"
            << "Free"          << "\t"
            << "Brand"         << "\t"
            << "Model"         << "\t"
            << "SerialNumber"  << "\t"
            << "BuildDate"     << "\t"
            << "Comment1"      << "\t"
            << "Comment2"      << "\t"
            << "Comment3"      << "\t"
            << "PicturePath"   << "\t"
            << "UserID"        << "\t"
            << '\n';

        //Get data
        QSqlQuery query(QSqlDatabase::database(m_connectionName));
        QString querySQL = QLatin1String(R"(
                         SELECT
                            storage_id            ,
                            ''  AS storage_name   , -- Name column kept in the file format
                            storage_type          ,
                            ''  AS storage_location , -- column kept in the file format
                            ''  AS storage_path   , -- Path column kept in the file format
                            storage_label         ,
                            storage_file_system   ,
                            ''  AS storage_total_space , -- column kept in the file format
                            ''  AS storage_free_space  , -- column kept in the file format
                            storage_brand         ,
                            storage_model         ,
                            storage_serial_number ,
                            storage_build_date    ,
                            storage_comment1      ,
                            storage_comment2      ,
                            storage_comment3      ,
                            storage_picture_path  ,
                            storage_user_id
                        FROM storage
                                    )");
        query.prepare(querySQL);
        query.exec();

        if(storageFile.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            //Iterate the records and generate lines
            while (query.next()) {
                const QSqlRecord record = query.record();
                for (int i=0, recCount = record.count() ; i<recCount ; ++i){
                    if (i>0)
                        out << '\t';
                    out << record.value(i).toString();
                }
                //-- Write the result in the file
                out << '\n';

            }
        }
        storageFile.close();
    }
}
//----------------------------------------------------------------------
void Collection::saveStatiticsTableToFile()
{
    if(databaseMode=="Memory"){
        //Prepare export file
        QFile statisticsFile(statisticsDeviceFilePath);
        QTextStream out(&statisticsFile);

        //Prepare header line
        out << "date_time"              << "\t"
            << "device_id"              << "\t"
            << "device_name"            << "\t"
            << "device_type"            << "\t"
            << "device_file_count"      << "\t"
            << "device_total_file_size" << "\t"
            << "device_free_space"      << "\t"
            << "device_total_space"     << "\t"
            << "record_type"            << "\t"
            << '\n';

        //Get data
        QSqlQuery query(QSqlDatabase::database(m_connectionName));
        QString querySQL = QLatin1String(R"(
                                    SELECT  date_time,
                                            device_id,
                                            device_name,
                                            device_type,
                                            device_file_count,
                                            device_total_file_size,
                                            device_free_space,
                                            device_total_space,
                                            record_type
                                    FROM statistics_device
                                )");
        query.prepare(querySQL);
        query.exec();

        if(statisticsFile.open(QIODevice::WriteOnly | QIODevice::Truncate)) {

            //Iterate the records and generate lines
            while (query.next()) {
                const QSqlRecord record = query.record();
                for (int i=0, recCount = record.count() ; i<recCount ; ++i){
                    if (i>0)
                        out << '\t';
                    out << record.value(i).toString();
                }
                //Write the result to the file
                out << '\n';
            }
        }

        statisticsFile.close();
    }
}
//----------------------------------------------------------------------
void Collection::saveParameterTableToFile()
{
    if(databaseMode=="Memory"){
        //Prepare export file
        QFile parameterFile(parameterFilePath);
        QTextStream out(&parameterFile);

        //Prepare header line
        out << "name"       << "\t"
            << "type"       << "\t"
            << "value1"     << "\t"
            << "value2"     << "\t"
            << '\n';

        //Get data
        QSqlQuery query(QSqlDatabase::database(m_connectionName));
        QString querySQL = QLatin1String(R"(
                                    SELECT  parameter_name,
                                            parameter_type,
                                            parameter_value1,
                                            parameter_value2
                                    FROM parameter
                                )");
        query.prepare(querySQL);
        query.exec();

        if(parameterFile.open(QFile::WriteOnly | QFile::Text)) {
            //Iterate the records and generate lines
            while (query.next()) {
                const QSqlRecord record = query.record();
                for (int i=0, recCount = record.count() ; i<recCount ; ++i){
                    if (i>0)
                        out << '\t';
                    out << record.value(i).toString();
                }
                //Write the result to the file
                out << '\n';
            }
        }

        parameterFile.close();
    }
}
//----------------------------------------------------------------------
void Collection::keepLastSearchHistory(int count, const QString &connectionName)
{
    QSqlQuery query(QSqlDatabase::database(connectionName));
    query.prepare("DELETE FROM search WHERE rowid NOT IN "
                  "(SELECT rowid FROM search ORDER BY date_time DESC LIMIT :count)");
    query.bindValue(":count", count);
    query.exec();
    saveSearchHistoryTableToFile();
}
//----------------------------------------------------------------------
void Collection::clearSearchHistory(const QString &connectionName)
{
    QSqlQuery query(QSqlDatabase::database(connectionName));
    query.prepare("DELETE FROM search");
    query.exec();
    saveSearchHistoryTableToFile();
}
//----------------------------------------------------------------------
void Collection::saveSearchHistoryTableToFile()
{//To keep forward compatibility, new field shall be added at the end of the column list, not in the order of the table
    if(databaseMode=="Memory"){
        //Prepare export
        QFile searchFile(searchHistoryFilePath);
        if(searchFile.open(QIODevice::WriteOnly | QIODevice::Truncate)) {

            QTextStream out(&searchFile);

            //Prepare header line
            out << "date_time"                  << "\t"
                << "text_checked"               << "\t"
                << "text_phrase"                << "\t"
                << "text_criteria"              << "\t"
                << "text_search_in"             << "\t"
                << "file_type"                  << "\t"
                << "file_size_checked"          << "\t"
                << "file_size_min"              << "\t"
                << "file_size_min_unit"         << "\t"
                << "file_size_max"              << "\t"
                << "file_size_max_unit"         << "\t"
                << "date_modified_checked"      << "\t"
                << "date_modified_min"          << "\t"
                << "date_modified_max"          << "\t"
                << "duplicates_checked"         << "\t"
                << "duplicates_name"            << "\t"
                << "duplicates_size"            << "\t"
                << "duplicates_date_modified"   << "\t"
                << "show_folders"               << "\t"
                << "tag_checked"                << "\t"
                << "tag"                        << "\t"
                << "search_location"            << "\t"
                << "search_storage"             << "\t"
                << "search_catalog"             << "\t"
                << "search_catalog_checked"     << "\t"
                << "search_directory_checked"   << "\t"
                << "selected_directory"         << "\t"
                << "text_exclude"               << "\t"
                << "case_sensitive"             << "\t"
                << "differences_checked"        << "\t"
                << "differences_name"           << "\t"
                << "differences_size"           << "\t"
                << "differences_date_modified"  << "\t"
                << "differences_catalogs"       << "\t"
                << "file_type_checked"          << "\t"
                << "file_criteria_checked"      << "\t"
                << "folder_criteria_checked"    << "\t"
                << "selected_device_ID_list"    << "\t"
                << "duplicates_checksum"        << "\t"
                << "duplicates_checksum_equal"  << "\t"
                << "duplicates_compare_devices" << "\t"
                << "duplicates_device1"         << "\t"
                << "duplicates_device2"         << "\t"
                << "differences_checksum"      << "\t"
                << "differences_checksum_equal"  << "\t"
                << "metadata_checked"          << "\t"
                << "metadata_text_checked"     << "\t"
                << "metadata_text_search"      << "\t"
                << "metadata_size_checked"     << "\t"
                << "metadata_size_min_height"  << "\t"
                << "metadata_size_max_height"  << "\t"
                << "metadata_size_min_width"   << "\t"
                << "metadata_size_max_width"   << "\t"
                << "metadata_duration_checked"  << "\t"
                << "metadata_duration_min"     << "\t"
                << "metadata_duration_max"     << "\t"
                << '\n';

            //Get data
            QSqlQuery query(QSqlDatabase::database(m_connectionName));
            QString querySQL = QLatin1String(R"(
                                        SELECT
                                            date_time,
                                            text_checked,
                                            text_phrase,
                                            text_criteria,
                                            text_search_in,
                                            file_type,
                                            file_size_checked,
                                            file_size_min,
                                            file_size_min_unit,
                                            file_size_max,
                                            file_size_max_unit,
                                            date_modified_checked,
                                            date_modified_min,
                                            date_modified_max,
                                            duplicates_checked,
                                            duplicates_name,
                                            duplicates_size,
                                            duplicates_date_modified,
                                            show_folders,
                                            tag_checked,
                                            tag,
                                            '' AS search_location,   -- column kept in the file format
                                            '' AS search_storage,   -- column kept in the file format
                                            '' AS search_catalog,   -- column kept in the file format
                                            search_catalog_checked,
                                            search_directory_checked,
                                            selected_directory,
                                            text_exclude,
                                            case_sensitive,
                                            differences_checked,
                                            differences_name,
                                            differences_size,
                                            differences_date_modified,
                                            differences_catalogs,
                                            file_type_checked,
                                            file_criteria_checked,
                                            folder_criteria_checked,
                                            selected_device_ID_list,
                                            duplicates_checksum,
                                            duplicates_checksum_equal,
                                            duplicates_compare_checked,
                                            duplicates_device1_ID,
                                            duplicates_device2_ID,
                                            differences_checksum,
                                            differences_checksum_equal,
                                            metadata_checked,
                                            metadata_text_checked,
                                            metadata_text_search,
                                            metadata_size_checked,
                                            metadata_size_min_height,
                                            metadata_size_max_height,
                                            metadata_size_min_width,
                                            metadata_size_max_width,
                                            metadata_duration_checked,
                                            metadata_duration_min,
                                            metadata_duration_max
                                        FROM search
                                        ORDER BY date_time DESC
                                       )");
            query.prepare(querySQL);
            query.exec();

            //Iterate the result and write each line
            while (query.next()) {
                const QSqlRecord record = query.record();
                for (int i=0, recCount = record.count() ; i<recCount ; ++i){
                    if (i>0)
                        out << '\t';
                    out << escapeHistoryField(record.value(i).toString());
                }
                out << '\n';
            }
        }
        searchFile.close();
    }
}
//----------------------------------------------------------------------
void Collection::saveTagTableToFile()
{
    if(databaseMode=="Memory"){
        //Prepare export file
        QFile tagFile(tagFilePath);
        QTextStream out(&tagFile);

        //Prepare header line
        out << "ID"         << "\t"
            << "name"       << "\t"
            << "path"       << "\t"
            << "type"       << "\t"
            << "date_time"  << "\t"
            << '\n';

        //Get data
        QSqlQuery query(QSqlDatabase::database(m_connectionName));
        QString querySQL = QLatin1String(R"(
                                    SELECT  ID,
                                            name,
                                            path,
                                            type,
                                            date_time
                                    FROM tag
                                )");
        query.prepare(querySQL);
        query.exec();

        if(tagFile.open(QFile::WriteOnly | QFile::Text)) {
            //Iterate the records and generate lines
            while (query.next()) {
                const QSqlRecord record = query.record();
                for (int i=0, recCount = record.count() ; i<recCount ; ++i){
                    if (i>0)
                        out << '\t';
                    out << record.value(i).toString();
                }
                //Write the result to the file
                out << '\n';
            }
        }
        tagFile.close();
    }
}
//----------------------------------------------------------------------
void Collection::saveMappingTableToFile()
{
    if(databaseMode=="Memory"){
        //Prepare export file
        QFile mappingFile(mappingFilePath);
        QTextStream out(&mappingFile);

        //Prepare header line
        out << "id"                        << "\t"
            << "name"                      << "\t"
            << "type"                      << "\t"
            << "device_source_id"          << "\t"
            << "device_target_id"          << "\t"
            << "backup_last_date"          << "\t"
            << "backup_last_size"          << "\t"
            << "strict_copy"               << "\t"
            << "conflict_mode"             << "\t"
            << "source_mode"               << "\t"
            << "source_collection"         << "\t"
            << "include_empty_dirs"        << "\t"
            << "target_structure"          << "\t"
            << '\n';

        //Get data
        QSqlQuery query(QSqlDatabase::database(m_connectionName));
        QString querySQL = QLatin1String(R"(
                                    SELECT
                                        mapping_id,
                                        mapping_name,
                                        mapping_type,
                                        mapping_device_source_id,
                                        mapping_device_target_id,
                                        mapping_backup_last_date,
                                        mapping_backup_last_size,
                                        mapping_strict_copy,
                                        mapping_conflict_mode,
                                        mapping_source_mode,
                                        mapping_source_collection,
                                        mapping_include_empty_dirs,
                                        COALESCE(mapping_target_structure, 'Mirror')
                                    FROM device_mapping
                                )");
        query.prepare(querySQL);
        query.exec();

        if(mappingFile.open(QFile::WriteOnly | QFile::Text)) {
            //Iterate the records and generate lines
            while (query.next()) {
                const QSqlRecord record = query.record();
                for (int i=0, recCount = record.count() ; i<recCount ; ++i){
                    if (i>0)
                        out << '\t';
                    out << record.value(i).toString();
                }
                //Write the result to the file
                out << '\n';
            }
        }
        mappingFile.close();
    }
}
//----------------------------------------------------------------------
void Collection::saveCatalogFilterTableToFile()
{
    if (databaseMode == "Memory") {
        QFile filterFile(catalogFilterFilePath);
        QTextStream out(&filterFile);

        QSqlQuery query(QSqlDatabase::database(m_connectionName));
        query.prepare(QLatin1String("SELECT filter_catalog_id, filter_type, filter_value FROM catalog_filter ORDER BY filter_catalog_id, filter_type, filter_value"));
        query.exec();

        if (filterFile.open(QFile::WriteOnly | QFile::Text)) {
            out << "catalog_id" << "\t" << "type" << "\t" << "value" << "\n";
            while (query.next()) {
                out << query.value(0).toString() << "\t"
                    << query.value(1).toString() << "\t"
                    << query.value(2).toString() << "\n";
            }
        }
        filterFile.close();
    }
}
//----------------------------------------------------------------------

//File deleting---------------------------------------------------------
Collection::DeleteCatalogResult Collection::deleteCatalogFile(Device *device) {
    if(databaseMode=="Memory"){
        // Move file to trash
        if (device->catalog->filePath != "") {
            QFile file(device->catalog->filePath);
            if (!file.moveToTrash()) {
                return DeleteFailedToMoveToTrash;
            }

            QString foldersFilePath = device->catalog->filePath;
            foldersFilePath.chop(4);
            foldersFilePath += ".folders.idx";
            QFile foldersFile(foldersFilePath);
            foldersFile.moveToTrash(); // Optional: check return value here too

            return DeleteSuccess;
        }
        else {
            return DeleteInvalidPath;
        }
    }
    return DeleteSuccess; // Success for non-Memory mode
}
//----------------------------------------------------------------------

//Exclude directory management ------------------------------------------
bool Collection::addExcludeDirectory(const QString &path)
{
    QString cleanedPath = path;
    int pathLength = cleanedPath.length();
    if (!cleanedPath.isEmpty() && cleanedPath != "/" &&
        QVariant(cleanedPath.at(pathLength - 1)).toString() == "/") {
        cleanedPath.remove(pathLength - 1, 1);
    }

    if (cleanedPath.isEmpty())
        return false;

    QSqlQuery insertQuery(QSqlDatabase::database(m_connectionName));
    QString insertSQL = QLatin1String(R"(
        INSERT INTO parameter (
            parameter_name,
            parameter_type,
            parameter_value2)
        VALUES(
            :parameter_name,
            :parameter_type,
            :parameter_value2)
    )");
    insertQuery.prepare(insertSQL);
    insertQuery.bindValue(":parameter_name", "");
    insertQuery.bindValue(":parameter_type", "exclude_directory");
    insertQuery.bindValue(":parameter_value2", cleanedPath);

    if (!insertQuery.exec()) {
        qWarning() << "WARNING: Failed to add exclude directory:" << insertQuery.lastError().text();
        return false;
    }

    saveParameterTableToFile();
    return true;
}
//----------------------------------------------------------------------
bool Collection::removeExcludeDirectory(const QString &path)
{
    QSqlQuery query(QSqlDatabase::database(m_connectionName));
    QString querySQL = QLatin1String(R"(
        DELETE FROM parameter
        WHERE parameter_type ='exclude_directory'
        AND parameter_value2=:parameter_value2
    )");
    query.prepare(querySQL);
    query.bindValue(":parameter_value2", path);

    if (!query.exec()) {
        qWarning() << "WARNING: Failed to remove exclude directory:" << query.lastError().text();
        return false;
    }

    saveParameterTableToFile();
    return true;
}
//----------------------------------------------------------------------
QStringList Collection::getExcludeDirectories()
{
    QStringList directories;
    QSqlQuery query(QSqlDatabase::database(m_connectionName));
    QString querySQL = QLatin1String(R"(
        SELECT DISTINCT parameter_value2
        FROM parameter
        WHERE parameter_type ='exclude_directory'
        ORDER BY parameter_value2
    )");

    if (!query.exec(querySQL)) {
        qWarning() << "WARNING: Failed to get exclude directories:" << query.lastError().text();
        return directories;
    }

    while (query.next()) {
        directories << query.value(0).toString();
    }
    return directories;
}

QStringList Collection::getImportSourcePaths()
{
    QStringList paths;
    QSqlQuery query(QSqlDatabase::database(m_connectionName));
    if (!query.exec(QLatin1String(R"(
        SELECT DISTINCT mapping_source_collection
        FROM device_mapping
        WHERE mapping_type = 'CollectionImport'
          AND mapping_source_collection != ''
        ORDER BY mapping_source_collection
    )"))) {
        qWarning() << "WARNING: Failed to get import source paths:" << query.lastError().text();
        return paths;
    }
    while (query.next())
        paths << query.value(0).toString();
    return paths;
}
//----------------------------------------------------------------------

//Statistics snapshot ---------------------------------------------------
void Collection::recordDevicesSnapshot(const QDateTime &dateTime)
{
    QSqlQuery query(QSqlDatabase::database(m_connectionName));
    query.exec("SELECT device_id FROM device WHERE device_archived = 0"); // DAR-F10
    while (query.next()) {
        Device device;
        device.ID = query.value(0).toInt();
        device.loadDevice(m_connectionName);
        device.saveStatistics(dateTime, "snapshot");
    }
    saveStatiticsTableToFile();
}
//----------------------------------------------------------------------

//Search history --------------------------------------------------------
QList<QVariantMap> Collection::loadSearchHistory()
{
    QList<QVariantMap> rows;
    QSqlQuery query(QSqlDatabase::database(m_connectionName));
    if (!query.exec(QStringLiteral("SELECT * FROM search ORDER BY date_time DESC"))) {
        qWarning() << "WARNING: Collection::loadSearchHistory failed:" << query.lastError().text();
        return rows;
    }
    while (query.next()) {
        const QSqlRecord record = query.record();
        QVariantMap row;
        for (int i = 0; i < record.count(); ++i)
            row.insert(record.fieldName(i), record.value(i));
        rows << row;
    }
    return rows;
}
//----------------------------------------------------------------------

//Quality check ---------------------------------------------------------
QList<QualityCheckResult> Collection::runQualityChecks()
{
    // SpecQualityCheck.md "Detection", checks 1 to 8. Every query is a SELECT:
    // phase 1 writes nothing (QCK-C7). All three tables are loaded at open in
    // Memory mode, so no pre-load is needed. Checks 2 and 5 are retired
    // (storage names no longer exist, STI-C13); the others keep their numbers.
    static const QList<QPair<int, QString>> queries = {
        // 1 - Storage devices pointing at a missing storage row
        { 1, QLatin1String(R"(
            SELECT d.device_id, d.device_name, d.device_external_id
            FROM   device d
            LEFT JOIN storage s ON s.storage_id = d.device_external_id
            WHERE  d.device_type = 'Storage' AND s.storage_id IS NULL
            ORDER BY d.device_id
        )") },
        // 3 - Storage rows no Storage device points at
        { 3, QLatin1String(R"(
            SELECT s.storage_id, s.storage_user_id
            FROM   storage s
            LEFT JOIN device d ON d.device_external_id = s.storage_id
                              AND d.device_type = 'Storage'
            WHERE  d.device_id IS NULL
            ORDER BY s.storage_id
        )") },
        // 4 - Storage rows sharing the same written number (informational)
        { 4, QLatin1String(R"(
            SELECT s.storage_user_id, s.storage_id, COALESCE(d.device_name, '')
            FROM   storage s
            LEFT JOIN device d ON d.device_external_id = s.storage_id
                              AND d.device_type = 'Storage'
            WHERE  s.storage_user_id IS NOT NULL AND s.storage_user_id <> 0
              AND  s.storage_user_id IN (SELECT storage_user_id FROM storage
                                         GROUP BY storage_user_id HAVING COUNT(*) > 1)
            ORDER BY s.storage_user_id, s.storage_id
        )") },
        // 6 - Catalog devices pointing at a missing catalog row
        { 6, QLatin1String(R"(
            SELECT d.device_id, d.device_name, d.device_external_id
            FROM   device d
            LEFT JOIN catalog c ON c.catalog_id = d.device_external_id
            WHERE  d.device_type = 'Catalog' AND c.catalog_id IS NULL
            ORDER BY d.device_id
        )") },
        // 7 - Catalog rows no Catalog device points at
        { 7, QLatin1String(R"(
            SELECT c.catalog_id, c.catalog_file_path
            FROM   catalog c
            LEFT JOIN device d ON d.device_external_id = c.catalog_id
                              AND d.device_type = 'Catalog'
            WHERE  d.device_id IS NULL
            ORDER BY c.catalog_id
        )") },
        // 8 - Devices whose parent does not exist (0 or NULL marks a root)
        { 8, QLatin1String(R"(
            SELECT d.device_id, d.device_name, d.device_parent_id
            FROM   device d
            LEFT JOIN device p ON p.device_id = d.device_parent_id
            WHERE  d.device_parent_id IS NOT NULL AND d.device_parent_id <> 0
              AND  p.device_id IS NULL
            ORDER BY d.device_id
        )") },
    };

    QList<QualityCheckResult> results;
    for (int i = 0; i < queries.size(); ++i) {
        QualityCheckResult result;
        result.checkNumber = queries.at(i).first;

        QSqlQuery query(QSqlDatabase::database(m_connectionName));
        if (!query.exec(queries.at(i).second)) {
            result.error = query.lastError().text();
            qWarning() << "WARNING: Quality check" << result.checkNumber
                       << "failed:" << result.error;
        }
        const int columnCount = query.record().count();
        while (query.next()) {
            QStringList row;
            for (int c = 0; c < columnCount; ++c)
                row << query.value(c).toString();
            result.rows << row;
        }
        results << result;
    }
    return results;
}
//----------------------------------------------------------------------

//Tag CRUD -------------------------------------------------------------
bool Collection::createTag(const QString &name, const QString &path, const QString &type, const QDateTime &dateTime)
{
    QSqlQuery insertQuery(QSqlDatabase::database(m_connectionName));
    QString insertQuerySQL = QLatin1String(R"(
        INSERT INTO tag(
            ID,
            name,
            path,
            type,
            date_time)
        VALUES(
            NULL,
            :name,
            :path,
            :type,
            :date_time)
    )");
    insertQuery.prepare(insertQuerySQL);
    insertQuery.bindValue(":name", name);
    insertQuery.bindValue(":path", path);
    insertQuery.bindValue(":type", type);
    insertQuery.bindValue(":date_time", dateTime.toString("yyyy/MM/dd hh:mm:ss"));

    if (!insertQuery.exec()) {
        qWarning() << "WARNING: Failed to create tag:" << insertQuery.lastError().text();
        return false;
    }

    saveTagTableToFile();
    return true;
}
//----------------------------------------------------------------------
bool Collection::deleteTag(int tagID)
{
    QSqlQuery query(QSqlDatabase::database(m_connectionName));
    QString querySQL = QLatin1String(R"(
        DELETE FROM tag
        WHERE ID=:ID
    )");
    query.prepare(querySQL);
    query.bindValue(":ID", tagID);

    if (!query.exec()) {
        qWarning() << "WARNING: Failed to delete tag:" << query.lastError().text();
        return false;
    }

    saveTagTableToFile();
    return true;
}
//----------------------------------------------------------------------

//Export operations -----------------------------------------------------
bool Collection::exportAllToMemoryMode(const QString &exportFolder)
{
    // Save original settings
    QString originalFolder = folder;
    QString originalDatabaseMode = databaseMode;

    // Set the export folder and generate paths
    folder = exportFolder;
    generateCollectionFilesPaths();

    // Temporarily set to Memory mode so save functions will run
    databaseMode = "Memory";

    // Initialize export folder structure
    generateCollectionFiles();

    // Export all tables
    saveParameterTableToFile();
    saveDeviceTableToFile();
    saveStorageTableToFile();
    saveTagTableToFile();
    saveMappingTableToFile();
    saveCatalogFilterTableToFile();
    saveSearchHistoryTableToFile();
    saveStatiticsTableToFile();

    // Restore original settings
    databaseMode = originalDatabaseMode;
    folder = originalFolder;
    generateCollectionFilesPaths();

    return true;
}
//----------------------------------------------------------------------
bool Collection::exportToSQLiteFile(
    const QString &filePath,
    std::function<bool(int current, int total, const QString &tableName)> progressCallback)
{
    const QString exportConn = QStringLiteral("katalogExportSQLiteConn");

    // Remove existing file so we start fresh
    QFile existingFile(filePath);
    if (existingFile.exists())
        existingFile.remove();

    // Create and open the target SQLite database
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), exportConn);
        db.setDatabaseName(filePath);
        if (!db.open()) {
            QSqlDatabase::removeDatabase(exportConn);
            return false;
        }
    }

    // Create the full schema in the target
    Database::createAllTables(exportConn);

    // Tables copied in FK-safe order; file and folder last (potentially large)
    const QStringList tables = {
        QStringLiteral("parameter"),
        QStringLiteral("device"),
        QStringLiteral("storage"),
        QStringLiteral("catalog"),
        QStringLiteral("device_mapping"),
        QStringLiteral("catalog_filter"),
        QStringLiteral("tag"),
        QStringLiteral("statistics_device"),
        QStringLiteral("search"),
        QStringLiteral("file"),
        QStringLiteral("folder")
    };

    const int totalTables = tables.size();
    bool success = true;

    for (int idx = 0; idx < totalTables; ++idx) {
        const QString &table = tables.at(idx);

        if (progressCallback && !progressCallback(idx + 1, totalTables, table)) {
            success = false;
            break;
        }

        QSqlQuery srcQ(QSqlDatabase::database(m_connectionName));
        srcQ.setForwardOnly(true);
        if (!srcQ.exec(QStringLiteral("SELECT * FROM ") + table))
            continue; // table absent in older schemas — skip silently

        if (!srcQ.next())
            continue; // empty table

        // Build INSERT from the first record's column names
        const QSqlRecord rec = srcQ.record();
        QStringList cols;
        QStringList placeholders;
        for (int i = 0; i < rec.count(); ++i) {
            cols << rec.fieldName(i);
            placeholders << QStringLiteral("?");
        }

        const QString insertSQL =
            QStringLiteral("INSERT OR IGNORE INTO %1 (%2) VALUES (%3)")
                .arg(table, cols.join(QLatin1Char(',')), placeholders.join(QLatin1Char(',')));

        QSqlDatabase targetDb = QSqlDatabase::database(exportConn);
        targetDb.transaction();
        QSqlQuery ins(targetDb);
        ins.prepare(insertSQL);

        do {
            for (int i = 0; i < rec.count(); ++i)
                ins.bindValue(i, srcQ.value(i));
            ins.exec();
        } while (srcQ.next());

        targetDb.commit();
    }

    QSqlDatabase::database(exportConn).close();
    QSqlDatabase::removeDatabase(exportConn);

    if (!success) {
        QFile(filePath).remove();
        return false;
    }
    return true;
}
//----------------------------------------------------------------------
bool Collection::exportAllCatalogFiles(const QString &outputFolder,
                                        std::function<bool(int current, int total, const QString &catalogName)> progressCallback)
{
    // Get all catalog devices
    QSqlQuery catalogDevicesQuery(QSqlDatabase::database(m_connectionName));
    QString catalogDevicesQuerySQL = QLatin1String(R"(
        SELECT d.device_id, d.device_name, d.device_path, d.device_total_file_count,
               d.device_total_file_size, d.device_external_id
        FROM device d
        WHERE d.device_type = 'Catalog'
        ORDER BY d.device_id
    )");

    if (!catalogDevicesQuery.exec(catalogDevicesQuerySQL)) {
        qWarning() << "WARNING: Catalog devices query failed:" << catalogDevicesQuery.lastError().text();
        return false;
    }

    // Count total catalogs
    QSqlQuery countQuery(QSqlDatabase::database(m_connectionName));
    countQuery.prepare("SELECT COUNT(*) FROM device WHERE device_type = 'Catalog'");
    if (!countQuery.exec() || !countQuery.next()) {
        qWarning() << "WARNING: Count query failed:" << countQuery.lastError().text();
        return false;
    }

    int totalCatalogs = countQuery.value(0).toInt();
    if (totalCatalogs == 0)
        return true;

    // Process each catalog device
    int currentCatalog = 0;
    while (catalogDevicesQuery.next()) {
        currentCatalog++;

        QString deviceName = catalogDevicesQuery.value(1).toString();
        QString devicePath = catalogDevicesQuery.value(2).toString();
        qint64 fileCount = catalogDevicesQuery.value(3).toLongLong();
        qint64 totalFileSize = catalogDevicesQuery.value(4).toLongLong();
        int catalogId = catalogDevicesQuery.value(5).toInt();

        // Notify progress
        if (progressCallback) {
            if (!progressCallback(currentCatalog, totalCatalogs, deviceName))
                return false; // Cancelled
        }

        // Get additional catalog metadata
        QSqlQuery catalogMetaQuery(QSqlDatabase::database(m_connectionName));
        QString catalogMetaQuerySQL = QLatin1String(R"(
            SELECT catalog_include_hidden, catalog_file_type,
                   catalog_include_symblinks, catalog_is_full_device,
                   catalog_include_metadata, catalog_include_checksum, catalog_app_version,
                   catalog_include_sub_dir, catalog_source_type
            FROM catalog
            WHERE catalog_id = :catalog_id
        )");
        catalogMetaQuery.prepare(catalogMetaQuerySQL);
        catalogMetaQuery.bindValue(":catalog_id", catalogId);

        if (!catalogMetaQuery.exec() || !catalogMetaQuery.next()) {
            qWarning() << "WARNING: Catalog metadata query failed for catalog" << catalogId << ":" << catalogMetaQuery.lastError().text();
            continue;
        }

        QString includeHidden = catalogMetaQuery.value(0).toString();
        QString fileType = catalogMetaQuery.value(1).toString();
        QString includeSymblinks = catalogMetaQuery.value(2).toString();
        QString isFullDevice = catalogMetaQuery.value(3).toString();
        QString includeMetadata = catalogMetaQuery.value(4).toString();
        QString includeChecksum = catalogMetaQuery.value(5).toString();
        QString appVersion = catalogMetaQuery.value(6).toString();
        // Not set means included, as in Catalog::loadCatalog()
        const bool includeSubDir = catalogMetaQuery.value(7).isNull() || catalogMetaQuery.value(7).toBool();
        const QString sourceType = catalogMetaQuery.value(8).toString();

        // Create the idx file
        QString idxFilePath = outputFolder + "/" + deviceName + ".idx";
        QFile idxFile(idxFilePath);

        if (!idxFile.open(QIODevice::WriteOnly | QIODevice::Text)) {
            qWarning() << "WARNING: Cannot open idx file for writing:" << idxFilePath;
            continue;
        }

        QTextStream idxStream(&idxFile);

        // Write catalog headers
        idxStream << "<catalogSourcePath>" << devicePath << "\n";
        idxStream << "<catalogFileCount>" << QString::number(fileCount) << "\n";
        idxStream << "<catalogTotalFileSize>" << QString::number(totalFileSize) << "\n";
        idxStream << "<catalogIncludeHidden>" << includeHidden << "\n";
        idxStream << "<catalogFileType>" << fileType << "\n";
        idxStream << "<catalogStorage>" << "\n";   // slot kept for the file format, never read
        idxStream << "<catalogIncludeSymblinks>" << includeSymblinks << "\n";
        idxStream << "<catalogIncludeSubDir>" << QVariant(includeSubDir).toString() << "\n";
        idxStream << "<catalogIsFullDevice>" << isFullDevice << "\n";
        idxStream << "<catalogIncludeMetadata>" << includeMetadata << "\n";
        idxStream << "<catalogIncludeChecksum>" << includeChecksum << "\n";
        idxStream << "<catalogAppVersion>" << appVersion << "\n";
        idxStream << "<catalogID>" << QString::number(catalogId) << "\n";
        idxStream << "<catalogSourceType>" << sourceType << "\n";

        // Get all files for this catalog
        QSqlQuery fileQuery(QSqlDatabase::database(m_connectionName));
        QString fileQuerySQL = QLatin1String(R"(
            SELECT file_full_path,
                   file_size,
                   file_date_updated,
                   file_extension,
                   file_type,
                   mime_type,
                   mime_verified,
                   type_mismatch,
                   image_width,
                   image_height,
                   image_orientation,
                   video_duration_seconds,
                   video_width,
                   video_height,
                   video_codec,
                   video_framerate,
                   video_bitrate,
                   audio_duration_seconds,
                   audio_artist,
                   audio_album,
                   audio_title,
                   audio_genre,
                   audio_year,
                   audio_track_number,
                   audio_bitrate,
                   audio_sample_rate,
                   metadata_extended,
                   metadata_extraction_date
            FROM file
            WHERE file_catalog_id = :catalog_id
            ORDER BY file_full_path
        )");
        fileQuery.prepare(fileQuerySQL);
        fileQuery.bindValue(":catalog_id", catalogId);

        if (!fileQuery.exec()) {
            qWarning() << "WARNING: File query failed for catalog" << catalogId << ":" << fileQuery.lastError().text();
            idxFile.close();
            continue;
        }

        // Write all file entries
        while (fileQuery.next()) {
            for (int i = 0; i < 28; ++i) {
                if (i > 0)
                    idxStream << "\t";
                idxStream << fileQuery.value(i).toString();
            }
            idxStream << "\n";
        }

        idxFile.close();

        // Export folders file
        exportSingleCatalogFoldersFile(catalogId, outputFolder + "/" + deviceName + ".folders.idx");
    }

    return true;
}
//----------------------------------------------------------------------
bool Collection::exportSingleCatalogFoldersFile(int catalogId, const QString &filePath)
{
    QSqlQuery checkQuery(QSqlDatabase::database(m_connectionName));
    checkQuery.prepare("SELECT COUNT(*) FROM folder WHERE folder_catalog_id = :catalog_id");
    checkQuery.bindValue(":catalog_id", catalogId);

    if (!checkQuery.exec() || !checkQuery.next()) {
        qWarning() << "WARNING: Folder count query failed:" << checkQuery.lastError().text();
        return false;
    }

    int folderCount = checkQuery.value(0).toInt();
    if (folderCount == 0)
        return true;

    QSqlQuery folderQuery(QSqlDatabase::database(m_connectionName));
    folderQuery.prepare("SELECT folder_catalog_id, folder_path FROM folder WHERE folder_catalog_id = :catalog_id ORDER BY folder_path");
    folderQuery.bindValue(":catalog_id", catalogId);

    if (!folderQuery.exec()) {
        qWarning() << "WARNING: Folder query failed:" << folderQuery.lastError().text();
        return false;
    }

    QFile foldersFile(filePath);
    if (!foldersFile.open(QIODevice::WriteOnly | QIODevice::Text)) {
        qWarning() << "WARNING: Cannot open folders file for writing:" << filePath;
        return false;
    }

    QTextStream foldersStream(&foldersFile);
    while (folderQuery.next()) {
        foldersStream << folderQuery.value(0).toString() << "\t"
                      << folderQuery.value(1).toString() << "\n";
    }

    foldersFile.close();
    return true;
}
//----------------------------------------------------------------------

//Data management ------------------------------------------------------
bool Collection::insertPhysicalStorageGroup() {
    //Add the default Physical Group and a Virtual sub-device
    QSqlQuery query(QSqlDatabase::database(m_connectionName));
    QString querySQL;

    querySQL = QLatin1String(R"(
                            SELECT COUNT(*)
                            FROM device
                            WHERE device_id = 1
                        )");
    query.prepare(querySQL);
    query.exec();
    query.next();

    bool defaultsCreated = false;
    int result = query.value(0).toInt();
    if(result == 0){
        Device *newDeviceItem1 = new Device();
        newDeviceItem1->setConnectionName(m_connectionName);
        newDeviceItem1->ID = 1;
        newDeviceItem1->parentID = 0;
        newDeviceItem1->name = " Physical Group";
        newDeviceItem1->type = "Virtual";
        newDeviceItem1->externalID = 0;
        newDeviceItem1->groupID = 0;
        newDeviceItem1->insertDevice();

        Device *newDeviceItem2 = new Device();
        newDeviceItem2->setConnectionName(m_connectionName);
        newDeviceItem2->ID = 2;
        newDeviceItem2->parentID = 1;
        newDeviceItem2->name = "Virtual device";
        newDeviceItem2->type = "Virtual";
        newDeviceItem2->externalID = 0;
        newDeviceItem2->groupID = 0;
        newDeviceItem2->insertDevice();

        defaultsCreated = true;
    }

    saveDeviceTableToFile();

    //Add a default storage device, to force any new catalog to have one
    QSqlQuery queryStorage(QSqlDatabase::database(m_connectionName));
    QString queryStorageSQL = QLatin1String(R"(
                                    SELECT COUNT(*)
                                    FROM device
                                    WHERE device_type='Storage'
                                )");
    queryStorage.prepare(queryStorageSQL);
    queryStorage.exec();
    queryStorage.next();

    if (queryStorage.value(0).toInt() == 0){
        //Create Device and related Storage under "Virtual device" (ID=2), or under
        //the Physical group (ID=1) when device 2 is absent: parenting to a missing
        //device 2 made the new device its own parent and hung every open (OPN-F8, OPN-C7)
        Device *newStorageDevice = new Device();
        newStorageDevice->setConnectionName(m_connectionName);
        newStorageDevice->storage->setConnectionName(m_connectionName);
        newStorageDevice->generateDeviceID();
        newStorageDevice->parentID = 2;
        if(!newStorageDevice->verifyParentDeviceExistsInPhysicalGroup())
            newStorageDevice->parentID = 1;

        newStorageDevice->name = "Local disk";
        newStorageDevice->type = "Storage";
        newStorageDevice->path = "/";
        #ifdef Q_OS_WINDOWS
        newStorageDevice->path = "C:";
        #endif
        newStorageDevice->storage->path = newStorageDevice->path;
        newStorageDevice->storage->generateID();
        newStorageDevice->externalID = newStorageDevice->storage->ID;
        newStorageDevice->groupID = 0;
        newStorageDevice->insertDevice();
        newStorageDevice->storage->insertStorage();
        newStorageDevice->saveDevice();
        newStorageDevice->updateStorageOnly("create");

        //Save data to file
        saveDeviceTableToFile();
        saveStorageTableToFile();
    }
    return defaultsCreated;
}
//----------------------------------------------------------------------
namespace {
//Filesystems reached over the network. A QDir::exists() on one of these can
//block for seconds when the peer is unreachable, which is the whole reason
//DAS-C10 lets the caller skip them.
bool isNetworkFileSystem(const QString &fileSystemType)
{
    static const QSet<QString> networkTypes = {
        QStringLiteral("nfs"),   QStringLiteral("nfs3"),  QStringLiteral("nfs4"),
        QStringLiteral("cifs"),  QStringLiteral("smbfs"), QStringLiteral("smb2"),
        QStringLiteral("smb3"),  QStringLiteral("sshfs"), QStringLiteral("fuse.sshfs"),
        QStringLiteral("davfs"), QStringLiteral("fuse.davfs"),
        QStringLiteral("ftpfs"), QStringLiteral("curlftpfs"),
        QStringLiteral("afpfs"), QStringLiteral("ncpfs"), QStringLiteral("glusterfs"),
        QStringLiteral("ceph"),  QStringLiteral("9p"),    QStringLiteral("afs"),
        QStringLiteral("coda")
    };
    return networkTypes.contains(fileSystemType.toLower());
}

//Longest root-path prefix wins, so /home beats / for a path under /home.
//A path matching no mount root is reported as network: the default is the
//non-blocking one, per DAS-C10.
bool pathIsOnNetworkMount(const QString &path,
                          const QList<QPair<QString, bool>> &mounts)
{
    int  longestRoot = -1;
    bool onNetwork   = true;

    for (const QPair<QString, bool> &mount : mounts) {
        const QString &root   = mount.first;
        const QString  prefix = root.endsWith(QLatin1Char('/')) ? root
                                                                : root + QLatin1Char('/');
        if (path == root || path.startsWith(prefix)) {
            if (root.length() > longestRoot) {
                longestRoot = root.length();
                onNetwork   = mount.second;
            }
        }
    }
    return onNetwork;
}
} // namespace

bool Collection::updateAllDeviceActive(bool skipNetworkPaths)
{//Update the value Active for all Devices

    //Read the mount table once for the whole pass rather than once per device
    //(DAS-C9). Only root path and filesystem type are read — never the device
    //path itself, so an unreachable share is not contacted here (DAS-C10).
    QList<QPair<QString, bool>> mounts;
    if (skipNetworkPaths) {
        const QList<QStorageInfo> volumes = QStorageInfo::mountedVolumes();
        mounts.reserve(volumes.size());
        for (const QStorageInfo &volume : volumes)
            mounts.append({ volume.rootPath(),
                            isNetworkFileSystem(QString::fromLatin1(volume.fileSystemType())) });
    }

    //For Storage and Catalog devices
    //Get the list of devices. device_path is selected so a network-mounted
    //device can be skipped without loading it at all.
    QSqlQuery query(QSqlDatabase::database(m_connectionName));
    QString querySQL = QLatin1String(R"(
                                            SELECT device_id, device_path, device_active
                                            FROM   device
                                            WHERE  device_type = 'Storage' OR device_type = 'Catalog'
                                    )");
    query.prepare(querySQL);
    query.exec();

    //Update and save the active state of each Storage and Catalog device
    //loadDevice() already calls updateActiveState() internally, so probing again
    //here would cost a second QDir::exists() and a second UPDATE per device.
    bool anyChanged = false;
    Device loopDevice;
    while (query.next()){
        if (skipNetworkPaths) {
            const QString devicePath = query.value(1).toString();
            if (devicePath.isEmpty() || pathIsOnNetworkMount(devicePath, mounts))
                continue;
        }
        loopDevice.ID = query.value(0).toInt();
        loopDevice.loadDevice(m_connectionName);
        // loadDevice() probes via updateActiveState(); it records the change on
        // the object, so no second probe is needed to learn the outcome.
        if (loopDevice.activeStoredValid && loopDevice.active != query.value(2).toBool())
            anyChanged = true;
    }
    return anyChanged;
}

QString Collection::mountSignature() const
{//Cheap signature of what is currently mounted, used to skip a full active-state
 //probe when nothing has been mounted or unmounted since the last check.
 //Only root paths are read: querying per-volume space or readiness would block
 //on an unreachable network mount, which is exactly what this guard avoids.
    QStringList rootPaths;
    const QList<QStorageInfo> volumes = QStorageInfo::mountedVolumes();
    rootPaths.reserve(volumes.size());
    for (const QStorageInfo &volume : volumes)
        rootPaths << volume.rootPath();

    rootPaths.sort();
    return rootPaths.join(QLatin1Char('\n'));
}
//----------------------------------------------------------------------
Collection::CollectionFolderStatus Collection::validateCollectionFolder(const QString& folderPath, const QString& targetMode) const
{
    QDir dir(folderPath);
    if (!dir.exists()) {
        return INVALID_USER_DATA; // Caller should handle non-existent dirs
    }

    // Check if empty
    QStringList entries = dir.entryList(QDir::NoDotAndDotDot | QDir::AllEntries);
    if (entries.isEmpty()) {
        return VALID_EMPTY;
    }

    // Check for Memory mode indicators (csv)
    bool hasDeviceCsv = QFile::exists(folderPath + "/device.csv");
    bool hasStorageCsv = QFile::exists(folderPath + "/storage.csv");
    bool hasParametersCsv = QFile::exists(folderPath + "/parameters.csv");
    bool hasMemoryModeFiles = hasDeviceCsv || hasStorageCsv || hasParametersCsv;

    // Check for File mode indicators
    QStringList dbFiles = dir.entryList(QStringList() << "*.db", QDir::Files);
    bool hasDbFiles = !dbFiles.isEmpty();

    // Determine folder content type
    bool isMemoryCollection = hasMemoryModeFiles;
    bool isFileCollection = hasDbFiles;
    bool hasUserData = !isMemoryCollection && !isFileCollection && !entries.isEmpty();

    // Validate against target mode
    if (targetMode == "Memory") {
        if (isMemoryCollection) return VALID_MEMORY_MODE;
        if (isFileCollection) return INVALID_FILE_FILES;
        if (hasUserData) return INVALID_USER_DATA;
    }
    else if (targetMode == "File") {
        if (isFileCollection) return VALID_FILE_MODE;
        if (isMemoryCollection) return INVALID_MEMORY_FILES;
        if (hasUserData) return INVALID_USER_DATA;
    }

    return INVALID_USER_DATA;
}
//----------------------------------------------------------------------
QString Collection::getValidationMessage(CollectionFolderStatus status) const
{
    switch (status) {
    case VALID_EMPTY:
        return ""; //tr("This folder is empty and can be used for a new collection.");

    case VALID_MEMORY_MODE:
        return ""; //tr("This folder contains a valid Memory mode collection.");

    case VALID_FILE_MODE:
        return ""; //tr("This folder contains File mode collection auxiliary files.");

    case INVALID_MEMORY_FILES:
        return tr("This folder contains Memory mode collection files, but you are currently in File mode.<br/>"
                  "Switch to Memory mode or select a different folder.");

    case INVALID_FILE_FILES:
        return tr("This folder contains File mode collection files, but you are currently in Memory mode.<br/>"
                  "Switch to File mode or select a different folder.");

    // case INVALID_MIXED_DATA:
    //     return tr("This folder contains both collection and user data.<br/>"
    //               "To avoid mixing data types, please select a dedicated folder for collections.");

    case INVALID_USER_DATA:
    default:
        return tr("This folder contains user data and is not suitable for a collection.<br/>"
                  "Collections should be stored in dedicated folders to avoid mixing with personal files.");
    }
}
//--------------------------------------------------------------------------
bool Collection::executeSplitBySubDirectory(Device *activeDevice)
{
    Device primaryBuffer;
    Device *device = resolvePhysicalDevice(activeDevice, primaryBuffer);

    if (databaseMode == "Memory") {
        device->catalog->loadFoldersToTable();
        QMutex mutex;
        bool stop = false;
        device->catalog->loadCatalogFileListToTable(mutex, stop);
    }

    QList<Catalog*> newCatalogs = device->catalog->executeSplitBySubDirectory(databaseMode, folder);
    if (newCatalogs.isEmpty()) {
        qDeleteAll(newCatalogs);
        return false;
    }

    applySplitResult(device, newCatalogs);
    qDeleteAll(newCatalogs);
    return true;
}
//--------------------------------------------------------------------------
bool Collection::executeSplitByFileType(Device *activeDevice)
{
    Device primaryBuffer;
    Device *device = resolvePhysicalDevice(activeDevice, primaryBuffer);

    if (databaseMode == "Memory") {
        device->catalog->loadFoldersToTable();
        QMutex mutex;
        bool stop = false;
        device->catalog->loadCatalogFileListToTable(mutex, stop);
    }

    QList<Catalog*> newCatalogs = device->catalog->executeSplitByFileType(databaseMode, folder);
    if (newCatalogs.isEmpty()) {
        qDeleteAll(newCatalogs);
        return false;
    }

    applySplitResult(device, newCatalogs);
    qDeleteAll(newCatalogs);
    return true;
}
//----------------------------------------------------------------------
int Collection::duplicateDevice(int deviceId)
{
    Device source;
    source.ID = deviceId;
    source.loadDevice(m_connectionName);

    const bool isCatalog = (source.type == "Catalog");
    if ((!isCatalog && source.type != "Storage") || source.groupID != 0)
        return 0;   // DDU-F3

    const bool isMemory = (databaseMode == "Memory");

    // First free "<name> (2)", "<name> (3)"… among all devices (DDU-F5)
    Device copy;
    copy.setConnectionName(m_connectionName);
    int suffix = 2;
    do {
        copy.name = QString("%1 (%2)").arg(source.name).arg(suffix++);
    } while (copy.verifyDeviceNameExists());

    const QString indexPath   = folder + "/" + copy.name + ".idx";
    const QString foldersPath = folder + "/" + copy.name + ".folders.idx";
    const QString detailPath  = isCatalog ? catalogFilterFilePath : storageFilePath;

    if (isMemory) {
        // The save methods report no error, so refuse up front what cannot be written
        for (const QString &path : {deviceFilePath, detailPath}) {
            const QFileInfo info(path);
            if (info.exists() && !info.isWritable()) {
                qWarning() << "WARNING: Collection::duplicateDevice - file not writable:" << path;
                return 0;
            }
        }

        if (isCatalog) {
            if (!QFileInfo(source.catalog->filePath).isReadable()) {
                qWarning() << "WARNING: Collection::duplicateDevice - index file not readable:" << source.catalog->filePath;
                return 0;
            }
            // Never overwrite a file that belongs to no device
            if (QFileInfo::exists(indexPath) || QFileInfo::exists(foldersPath)) {
                qWarning() << "WARNING: Collection::duplicateDevice - file already exists:" << indexPath;
                return 0;
            }

            // Load the original's content (DDU-C2). The folders are always read
            // again: once the file list is loaded, the folder table may hold only
            // the folders that contain files, and the empty ones would be lost.
            const QDateTime filesLoaded = source.catalog->dateLoaded;
            source.catalog->dateLoaded = QDateTime();
            source.catalog->loadFoldersToTable();
            if (source.catalog->dateLoaded.isNull())
                source.catalog->dateLoaded = filesLoaded;
            QMutex mutex;
            bool stopRequested = false;
            source.catalog->loadCatalogFileListToTable(mutex, stopRequested);
        }
    }

    QSqlDatabase db = QSqlDatabase::database(m_connectionName);

    // Copies the rows of one table whose keyColumn is keyValue. Every column is
    // taken as it is, except those in newValues; skipColumn is left to the database.
    auto copyRows = [&db](const QString &table, const QString &keyColumn, int keyValue,
                          const QVariantMap &newValues, const QString &skipColumn = QString()) {
        const QSqlRecord record = db.record(table);
        QStringList targets, sources;
        QVariantList bound;
        for (int i = 0; i < record.count(); ++i) {
            const QString column = record.fieldName(i);
            if (column == skipColumn)
                continue;
            targets << column;
            if (newValues.contains(column)) {
                sources << "?";
                bound << newValues.value(column);
            } else {
                sources << column;
            }
        }
        if (targets.isEmpty())
            return false;

        QSqlQuery query(db);
        query.prepare(QString("INSERT INTO %1 (%2) SELECT %3 FROM %1 WHERE %4 = ?")
                          .arg(table, targets.join(", "), sources.join(", "), keyColumn));
        for (const QVariant &value : std::as_const(bound))
            query.addBindValue(value);
        query.addBindValue(keyValue);
        if (!query.exec()) {
            qWarning() << "WARNING: Collection::duplicateDevice -" << table << ":" << query.lastError().text();
            return false;
        }
        return true;
    };

    // Deleting a catalog leaves its exclusions behind, and its ID may be reused
    auto deleteRows = [&db](const QString &table, const QString &keyColumn, int keyValue) {
        QSqlQuery query(db);
        query.prepare(QString("DELETE FROM %1 WHERE %2 = ?").arg(table, keyColumn));
        query.addBindValue(keyValue);
        return query.exec();
    };

    // A saved file holds at least a header and one line per row
    auto fileIsComplete = [&db](const QString &path, const QString &table) {
        QSqlQuery query(db);
        return query.exec("SELECT COUNT(*) FROM " + table) && query.next()
               && Catalog().countFileLines(path) > query.value(0).toInt();
    };

    auto copyCatalogContent = [&]() {
        Catalog newCatalog;
        newCatalog.setConnectionName(m_connectionName);
        newCatalog.generateID();
        const int sourceId = source.externalID;
        const int newId    = newCatalog.ID;
        copy.externalID = newId;

        if (!copyRows("device", "device_id", source.ID,
                      {{"device_id", copy.ID}, {"device_name", copy.name}, {"device_external_id", newId}})
            || !copyRows("catalog", "catalog_id", sourceId,
                         {{"catalog_id", newId},
                          {"catalog_file_path", isMemory ? indexPath : source.catalog->filePath},
                          {"catalog_app_version", source.catalog->appVersion}})
            || !deleteRows("file", "file_catalog_id", newId)
            || !copyRows("file", "file_catalog_id", sourceId,
                         {{"file_catalog_id", newId}, {"file_catalog", copy.name}})   // DDU-C3
            || !deleteRows("folder", "folder_catalog_id", newId)
            || !copyRows("folder", "folder_catalog_id", sourceId, {{"folder_catalog_id", newId}})
            || !deleteRows("catalog_filter", "filter_catalog_id", newId)
            || !copyRows("catalog_filter", "filter_catalog_id", sourceId,
                         {{"filter_catalog_id", newId}}, "filter_id"))
            return false;

        if (!isMemory)
            return true;

        newCatalog.loadCatalog();
        newCatalog.name = copy.name;
        if (!newCatalog.saveCatalogToFile(databaseMode, folder)
            || !newCatalog.saveFoldersToFile(databaseMode, folder))
            return false;

        QSqlQuery count(db);
        count.prepare("SELECT (SELECT COUNT(*) FROM file WHERE file_catalog_id = ?),"
                      "       (SELECT COUNT(*) FROM folder WHERE folder_catalog_id = ?)");
        count.addBindValue(newId);
        count.addBindValue(newId);
        if (!count.exec() || !count.next()
            || newCatalog.countFileLines(indexPath) <= count.value(0).toInt()
            || newCatalog.countFileLines(foldersPath) < count.value(1).toInt())
            return false;

        // Memory mode reads the update date from the index file (DDU-F6)
        QFile indexFile(indexPath);
        return indexFile.open(QIODevice::Append)
               && indexFile.setFileTime(QFileInfo(source.catalog->filePath).lastModified(),
                                        QFileDevice::FileModificationTime);
    };

    auto copyStorage = [&]() {
        Storage newStorage;
        newStorage.setConnectionName(m_connectionName);
        newStorage.generateID();   // also the next free user Storage ID (DDU-F9)
        copy.externalID = newStorage.ID;

        return copyRows("device", "device_id", source.ID,
                        {{"device_id", copy.ID}, {"device_name", copy.name},
                         {"device_external_id", newStorage.ID},
                         {"device_total_file_size", 0}, {"device_total_file_count", 0}})
               && copyRows("storage", "storage_id", source.externalID,
                           {{"storage_id", newStorage.ID}, {"storage_user_id", newStorage.userID}});
    };

    auto saveFiles = [&]() {
        saveDeviceTableToFile();
        if (isCatalog)
            saveCatalogFilterTableToFile();
        else
            saveStorageTableToFile();
    };

    if (!db.transaction()) {
        qWarning() << "WARNING: Collection::duplicateDevice - transaction:" << db.lastError().text();
        return 0;
    }

    copy.ID = Device::generateNextDeviceID(m_connectionName);
    bool done = isCatalog ? copyCatalogContent() : copyStorage();
    if (done && isMemory) {
        saveFiles();
        done = fileIsComplete(deviceFilePath, "device")
               && fileIsComplete(detailPath, isCatalog ? "catalog_filter" : "storage");
    }
    if (done && !db.commit()) {
        qWarning() << "WARNING: Collection::duplicateDevice - commit:" << db.lastError().text();
        done = false;
    }
    if (done)
        return copy.ID;

    // Leave nothing of the copy: neither rows nor files (DDU-F16). The index
    // files did not exist before, so these are the ones written above.
    db.rollback();
    if (isMemory) {
        if (isCatalog) {
            QFile::remove(indexPath);
            QFile::remove(foldersPath);
        }
        saveFiles();
    }
    return 0;
}
//--------------------------------------------------------------------------
Device* Collection::resolvePhysicalDevice(Device *activeDevice, Device &buffer)
{
    QSqlQuery queryParentType(QSqlDatabase::database(m_connectionName));
    queryParentType.prepare(QLatin1String(
        "SELECT device_type FROM device WHERE device_id = :parentID"));
    queryParentType.bindValue(":parentID", activeDevice->parentID);
    if (!queryParentType.exec() || !queryParentType.next())
        return activeDevice;

    if (queryParentType.value(0).toString() != "Virtual")
        return activeDevice;

    // activeDevice is a virtual assignment — find the primary (non-virtual-parented) row
    QSqlQuery queryPrimary(QSqlDatabase::database(m_connectionName));
    queryPrimary.prepare(QLatin1String(R"(
        SELECT d.device_id FROM device d
        JOIN device p ON p.device_id = d.device_parent_id
        WHERE d.device_external_id = :externalID
          AND d.device_id          != :activeDeviceID
          AND d.device_type        = 'Catalog'
          AND p.device_type        != 'Virtual'
        LIMIT 1
    )"));
    queryPrimary.bindValue(":externalID",     activeDevice->externalID);
    queryPrimary.bindValue(":activeDeviceID", activeDevice->ID);
    if (!queryPrimary.exec() || !queryPrimary.next())
        return activeDevice;

    buffer.ID = queryPrimary.value(0).toInt();
    buffer.catalog->setConnectionName(m_connectionName);
    buffer.loadDevice(m_connectionName);
    return &buffer;
}
//--------------------------------------------------------------------------
void Collection::applySplitResult(Device *activeDevice, const QList<Catalog*> &newCatalogs)
{
    // Insert new device rows under the same parent as the original
    Device parentDevice;
    parentDevice.ID = activeDevice->parentID;
    parentDevice.loadDevice(m_connectionName);

    for (Catalog *c : std::as_const(newCatalogs)) {
        Device newDev;
        newDev.setConnectionName(m_connectionName);  // this collection, not the default connection
        newDev.ID             = Device::generateNextDeviceID(m_connectionName);
        newDev.parentID       = parentDevice.ID;
        newDev.name           = c->name;
        newDev.type           = "Catalog";
        newDev.externalID     = c->ID;
        newDev.path           = c->sourcePath;
        newDev.totalFileSize  = c->totalFileSize;
        newDev.totalFileCount = c->fileCount;
        newDev.groupID        = parentDevice.groupID;
        newDev.active         = activeDevice->active;
        newDev.order          = 0;
        newDev.insertDevice();
    }

    // Find virtual devices the original catalog was assigned to, so the splits
    // can be assigned to the same virtual devices after deleteDevice() removes the originals
    QList<int> virtualParentIDs;
    QSqlQuery queryAssignments(QSqlDatabase::database(m_connectionName));
    queryAssignments.prepare(QLatin1String(R"(
        SELECT d.device_parent_id
        FROM device d
        JOIN device p ON p.device_id = d.device_parent_id
        WHERE d.device_external_id = :externalID
          AND d.device_id          != :activeDeviceID
          AND d.device_type        = 'Catalog'
          AND p.device_type        = 'Virtual'
    )"));
    queryAssignments.bindValue(":externalID",     activeDevice->externalID);
    queryAssignments.bindValue(":activeDeviceID", activeDevice->ID);
    queryAssignments.exec();
    while (queryAssignments.next())
        virtualParentIDs.append(queryAssignments.value(0).toInt());

    QString origFilePath        = activeDevice->catalog->filePath;
    QString origFoldersFilePath = origFilePath;
    origFoldersFilePath.replace(origFoldersFilePath.lastIndexOf(".idx"), 4, ".folders.idx");

    // deleteDevice() also removes virtual assignment rows for this catalog
    activeDevice->deleteDevice(false);

    // Re-assign each split catalog to every virtual device the original was on
    for (int virtualParentID : std::as_const(virtualParentIDs)) {
        Device virtualParent;
        virtualParent.ID = virtualParentID;
        virtualParent.loadDevice(m_connectionName);

        for (Catalog *c : std::as_const(newCatalogs)) {
            Device newDev;
            newDev.setConnectionName(m_connectionName);  // this collection, not the default connection
            newDev.ID             = Device::generateNextDeviceID(m_connectionName);
            newDev.parentID       = virtualParentID;
            newDev.name           = c->name;
            newDev.type           = "Catalog";
            newDev.externalID     = c->ID;
            newDev.path           = c->sourcePath;
            newDev.totalFileSize  = c->totalFileSize;
            newDev.totalFileCount = c->fileCount;
            newDev.groupID        = virtualParent.groupID;
            newDev.active         = activeDevice->active;
            newDev.order          = 0;
            newDev.insertDevice();
        }
    }

    if (databaseMode == "Memory") {
        saveDeviceTableToFile();
        QFile::remove(origFilePath);
        QFile::remove(origFoldersFilePath);
    }
}
//----------------------------------------------------------------------
