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
// File Name:   databasemanager.cpp
// Purpose:     Database connection lifecycle and migration orchestration
// Description: Shared by K2 (Qt Widgets) and K3 (Qt Quick). UI-agnostic:
//              no QWidget, no QDialog, no QMessageBox. Callers handle UI.
// Author:      Stephane Couturier
/////////////////////////////////////////////////////////////////////////////
*/

#include "core/databasemanager.h"
#include "core/database.h"
#include "core/collection.h"
#include <QSqlDatabase>
#include <QVersionNumber>

//----------------------------------------------------------------------
QSqlError DatabaseManager::connect(const QString &connectionName, Collection *collection)
{
    // Database::initialize() opens the connection, sets pragmas, and creates all tables.
    QSqlError err = Database::initialize(connectionName, collection);
    if (err.type() != QSqlError::NoError)
        return err;

    // In Memory mode, catalog data must be loaded from CSV/idx files.
    if (collection->databaseMode == "Memory") {
        collection->generateCollectionFilesPaths();
        collection->load();
    }

    return QSqlError();
}
//----------------------------------------------------------------------
void DatabaseManager::disconnect(const QString &connectionName)
{
    QSqlDatabase db = QSqlDatabase::database(connectionName, false);
    if (db.isOpen())
        db.close();
    QSqlDatabase::removeDatabase(connectionName);
}
//----------------------------------------------------------------------
QSqlError DatabaseManager::reconnect(const QString &connectionName, Collection *collection)
{
    disconnect(connectionName);
    return connect(connectionName, collection);
}
//----------------------------------------------------------------------
QSqlError DatabaseManager::runMigrations(const QString &connectionName, Collection *collection)
{
    const QVersionNumber schemaVersion =
        QVersionNumber::fromString(collection->loadDatabaseSchemaVersion());

    if (schemaVersion < QVersionNumber::fromString("2.6")) {
        collection->dbSchemaVersion = "2.6";
        QSqlError err = Database::runMigration_2_6(connectionName);
        if (err.type() != QSqlError::NoError) return err;
        collection->setDatabaseSchemaVersion();
    }

    if (schemaVersion < QVersionNumber::fromString("2.8")) {
        collection->dbSchemaVersion = "2.8";
        QSqlError err = Database::runMigration_2_8(connectionName);
        if (err.type() != QSqlError::NoError) return err;
        collection->setDatabaseSchemaVersion();
    }

    if (schemaVersion < QVersionNumber::fromString("2.9")) {
        collection->dbSchemaVersion = "2.9";
        QSqlError err = Database::runMigration_2_9(connectionName);
        if (err.type() != QSqlError::NoError) return err;
        collection->setDatabaseSchemaVersion();
    }

    if (schemaVersion < QVersionNumber::fromString("2.10")) {
        collection->dbSchemaVersion = "2.10";
        QSqlError err = Database::runMigration_2_10(connectionName);
        if (err.type() != QSqlError::NoError) return err;
        collection->setDatabaseSchemaVersion();
    }

    if (schemaVersion < QVersionNumber::fromString("2.11")) {
        collection->dbSchemaVersion = "2.11";
        QSqlError err = Database::runMigration_2_11(connectionName);
        if (err.type() != QSqlError::NoError) return err;
        collection->setDatabaseSchemaVersion();
    }

    if (schemaVersion < QVersionNumber::fromString("2.12")) {
        collection->dbSchemaVersion = "2.12";
        QSqlError err = Database::runMigration_2_12(connectionName);
        if (err.type() != QSqlError::NoError) return err;
        collection->setDatabaseSchemaVersion();
    }

    // 2.12 -> 3.0 (SpecVersions.md "Schema number at release: 3.0"). Databases
    // stamped "2.13" by a 3.0 beta or RC run it too, so every step stays
    // harmless to repeat on a database where some changes are already present.
    if (schemaVersion < QVersionNumber::fromString("3.0")) {
        collection->dbSchemaVersion = "3.0";
        QSqlError err = Database::runMigration_3_0(connectionName);
        if (err.type() != QSqlError::NoError) return err;
        collection->setDatabaseSchemaVersion();
    }

    // 3.0 -> 3.1 (SpecVersions.md "Schema changes 3.0 -> 3.1"): released, frozen.
    if (schemaVersion < QVersionNumber::fromString("3.1")) {
        collection->dbSchemaVersion = "3.1";
        QSqlError err = Database::runMigration_3_1(connectionName);
        if (err.type() != QSqlError::NoError) return err;
        collection->setDatabaseSchemaVersion();
    }

    // 3.1 -> 3.2 (SpecVersions.md "Schema changes 3.1 -> 3.2"): stays harmless to
    // repeat until 3.2 is released.
    if (schemaVersion < QVersionNumber::fromString("3.2")) {
        collection->dbSchemaVersion = "3.2";
        QSqlError err = Database::runMigration_3_2(connectionName);
        if (err.type() != QSqlError::NoError) return err;
        collection->setDatabaseSchemaVersion();
    }

    return QSqlError();
}
