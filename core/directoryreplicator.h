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
// File Name:   directoryreplicator.h
// Purpose:     Replicate a catalog's directory structure to a target path
// Description: Reads folder paths from the folder table for a set of catalog IDs,
//              computes relative paths, and creates the corresponding directories
//              under a target root. Shared by Backup, Archive, and future features.
// Author:      Stephane Couturier
/////////////////////////////////////////////////////////////////////////////
*/
#ifndef DIRECTORYREPLICATOR_H
#define DIRECTORYREPLICATOR_H

#include <QString>
#include <QStringList>
#include <QList>

struct ReplicationResult {
    QStringList created;        // Directories successfully created on target
    QStringList alreadyExist;   // Directories that already existed on target
    QStringList errors;         // Directories that failed (with error description)

    int createdCount() const   { return created.size(); }
    int skippedCount() const   { return alreadyExist.size(); }
    int errorCount() const     { return errors.size(); }
    int totalProcessed() const { return created.size() + alreadyExist.size() + errors.size(); }
};

class DirectoryReplicator
{
public:
    explicit DirectoryReplicator(const QString &connectionName);

    /**
     * @brief Replicate directory structure from source catalogs to a target path.
     *
     * Reads all folder paths from the folder table for the given catalog IDs,
     * strips the sourcePath prefix to obtain relative paths, then creates
     * each directory under targetPath.
     *
     * @param catalogIds        Catalog IDs (catalog.ID / folder.folder_catalog_id)
     * @param sourcePath        Source catalog root path (to compute relative paths)
     * @param targetPath        Target root path where directories will be created
     * @param includeEmptyDirs  If false, directories that hold no entry at all in the
     *                          catalog index - no file and no subdirectory - are not
     *                          created (SpecBackup.md BKP-F17)
     * @param dryRun            If true, compute what would happen without creating anything
     * @param fullHierarchy     If true (Results links, SpecBackup.md BKP-F11), sourcePath is
     *                          not stripped: each folder keeps its whole path under the
     *                          target, by the rule of fullHierarchyFolder() (BKP-F33)
     * @return ReplicationResult with created, skipped, and error lists
     */
    ReplicationResult replicate(
        const QList<int> &catalogIds,
        const QString &sourcePath,
        const QString &targetPath,
        bool includeEmptyDirs = true,
        bool dryRun = false,
        bool fullHierarchy = false
    );

    /**
     * @brief Replicate directory structure by walking the source filesystem directly.
     *
     * Used in Drive source mode: scans the source path on disk instead of reading
     * from the folder table. All directories found under sourcePath are created
     * under targetPath at the same relative location. The source device must be
     * connected and mounted.
     *
     * @param sourcePath        Source root path to walk
     * @param targetPath        Target root path where directories will be created
     * @param includeEmptyDirs  If false, directories that hold no entry at all on disk -
     *                          no file and no subdirectory, hidden entries counted - are
     *                          not created (SpecBackup.md BKP-F17)
     * @param dryRun            If true, compute without creating anything
     * @return ReplicationResult with created, skipped, and error lists
     */
    ReplicationResult replicateFromDrive(
        const QString &sourcePath,
        const QString &targetPath,
        bool includeEmptyDirs = true,
        bool dryRun = false
    );

private:
    QString m_connectionName;

    /**
     * @brief Load all folder paths from the folder table for given catalog IDs.
     * @return List of absolute folder paths from the database.
     */
    QStringList loadSourceFolders(const QList<int> &catalogIds);

    /**
     * @brief Convert absolute folder paths to relative paths by stripping the source root.
     * @return List of relative paths (e.g. "Photos/2024" from "/mnt/drive/Photos/2024").
     */
    static QStringList toRelativePaths(const QStringList &absolutePaths, const QString &sourcePath);

    /**
     * @brief Drop the folders that hold no entry at all, per SpecBackup.md BKP-F17.
     *
     * A folder counts as empty when the catalog index shows neither a file directly
     * in it nor a subdirectory under it. The index is authoritative for what the
     * catalog knows: a folder whose only content is a hidden file reads as empty
     * when the source catalog was scanned with hidden entries excluded.
     *
     * @param catalogIds        Catalog IDs whose file rows decide "holds a file"
     * @param absoluteFolders   All folder paths of those catalogs
     * @return The subset of absoluteFolders that hold at least one entry.
     */
    QStringList removeEmptyFolders(const QList<int> &catalogIds, const QStringList &absoluteFolders);
};

#endif // DIRECTORYREPLICATOR_H
