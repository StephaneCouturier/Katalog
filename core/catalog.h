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
// File Name:   catalog.h
// Purpose:     Class/model for the catalog (list of files from a directory on a device)
// Description:
// Author:      Stephane Couturier
/////////////////////////////////////////////////////////////////////////////
*/

#ifndef CATALOG_H
#define CATALOG_H

#include <QAbstractTableModel>
#include <QLocale>
#include <QDateTime>
#include <QSqlQuery>
#include <QFileInfo>
#include <QRegularExpression>
#include <QDirIterator>
#include <QStringListModel>

#include <QMutex>
#include <QObject>
#include <QThread>
#include <QSqlDatabase>
#include <QDebug>

class Catalog : public QAbstractTableModel
{
    Q_OBJECT

public:
    explicit Catalog(QObject *parent = nullptr);
    ~Catalog();

    //Attributes
        //Saved
        int ID = 0;
        QString name;
        QString filePath;
        QDateTime dateUpdated;
        QString sourcePath;
        qint64  fileCount = 0;
        qint64  totalFileSize = 0;
        bool    includeHidden;
        QString fileType;
        bool    includeSymblinks;
        bool    includeSubDir;
        bool    isFullDevice;
        QDateTime dateLoaded;
        QString includeMetadata;
        QString includeChecksum;
        QString appVersion;
        QString sourceType = SOURCE_FOLDER; // what the catalog is made from (SRS-C10)

        //Temporary
        QStringList excludedFolders;
        QStringListModel *fileListModel;

        //Parameters
        int catalogRefreshRate = 1000;

    //Methods
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    enum Roles {
        FileNameRole   = Qt::UserRole + 1,
        FileSizeRole   = Qt::UserRole + 2,
        FileDateRole   = Qt::UserRole + 3,
        FolderPathRole = Qt::UserRole + 4,
        CatalogRole    = Qt::UserRole + 5
    };

    static QString normalizeSourcePath(const QString &selectedSourcePath);
    void setSourcePath(QString selectedSourcePath);
    void updateFileCount();
    void updateTotalFileSize();
    void setDateLoaded(QDateTime dateTime);
    void setDateUpdated(QDateTime dateTime);

    void generateID();
    void insertCatalog();
    void loadCatalog();
    void deleteCatalog();
    void saveCatalog();
    void clearCatalogData();

    void loadExcludedFolders();

    // Per-catalog exclude folders (catalog_filter table)
    QStringList getExcludeFolders() const;
    bool addExcludeFolder(const QString &path);
    bool removeExcludeFolder(const QString &path);

    void renameCatalog(QString newCatalogName);
    void renameCatalogFile(QString newCatalogName);
    bool updateCatalogFileHeaders(QString databaseMode);
    bool saveCatalogToFile(QString databaseMode, QString collectionFolder);
    bool saveFoldersToFile(QString databaseMode, QString collectionFolder);

    void loadCatalogFileListToTable(QMutex &mutex, bool &stopRequested);
    void loadFoldersToTable();
    bool catalogNameExists();

    // Inserts files into this catalog (file_catalog = name, file_full_path =
    // folder/name) and their folders, duplicates ignored; rootFolder, if not
    // empty, is added as a folder too. Used by the VVV import.
    void insertFileList(const QList<QString> &fileNames,
                        const QList<QString> &folderPaths,
                        const QList<qint64>  &fileSizes,
                        const QList<QString> &fileDateTimes,
                        const QString        &rootFolder);

    void populateFileData( const QList<QString> &fileNames,
                           const QList<qint64>  &fileSizes,
                           const QList<QString> &filePaths,
                           const QList<QString> &fileDateTimes,
                           const QList<QString> &fileCatalogs);

    int countFileLines(const QString &filePath);
    void getFileExtensions();
    void populateFileTypes(QMutex &mutex, bool &stopRequested);

    // Update management
    void generateTempID();
    void moveFilesToTempID();
    void restoreFromTempID();
    void cleanupTempID();
    int getTempID() const;

    // Split operations
    QStringList listImmediateSubdirectories() const;
    QList<Catalog*> executeSplitBySubDirectory(const QString &databaseMode,
                                                const QString &collectionFolder);
    QList<Catalog*> executeSplitByFileType(const QString &databaseMode,
                                            const QString &collectionFolder);

    //Metadata
    static const QString METADATA_NONE;
    static const QString METADATA_MEDIA_BASIC;
    static const QString METADATA_MEDIA_EXTENDED;
    static const QString METADATA_FULL;
    static QString metadataLevelDisplayName(const QString &internalValue);

    //Checksum
    static const QString CHECKSUM_NONE;
    // Values of catalog_source_type (SRS-C10): stored, never shown
    static const QString SOURCE_FOLDER;
    static const QString SOURCE_SEARCH_RESULTS;
    static const QString CHECKSUM_SHA256;
    QString getFileChecksum(const QString &fileName, const QString &folderPath) const;
    static QString getFileMetadataJson(int catalogId, const QString &fileName, const QString &folderPath, const QString &connectionName);

    // Explore
    struct ExploreFileEntry {
        QString name;
        qint64  size         = 0;
        QString dateUpdated;
        QString folderPath;
        QString fullPath;
        QString entryType;   // "file" or "folder"
        QString fileType;
        QString mimeType;
        int     imageWidth  = 0;
        int     imageHeight = 0;
        double  videoDurationSeconds = 0.0;
        int     videoWidth  = 0;
        int     videoHeight = 0;
        double  audioDurationSeconds = 0.0;
        QString audioArtist;
        QString audioAlbum;
        QString audioTitle;
        QString checksumSha256;
        QString checksumExtractionDate;
    };

    static QList<ExploreFileEntry> getExploreEntries(
        const QString &connectionName,
        int catalogId,
        const QString &folderPath,
        bool showFolders,
        bool showSubFolders);

    static int getExploreFolderCount(const QString &connectionName, int catalogId);

    struct ExploreFolderStats { qint64 fileCount = 0; qint64 totalSize = 0; };
    static ExploreFolderStats getExploreFolderStats(
        const QString &connectionName, int catalogId, const QString &folderPath);

    // Metadata management
    bool clearMetadataBasicFields();
    bool clearMetadataExtendedField();
    bool clearMetadataExtractionDate();
    bool clearMetadataExtractionDateForNonMedia();
    void handleMetadataTransition(const QString& previousIncludeMetadata,
                                  const QString& newIncludeMetadata);
    bool hasFilesNeedingMigration() const;

    void setConnectionName(const QString &name) { m_connectionName = name; }
    QString connectionName() const { return m_connectionName; }

private:
    QString m_connectionName = "defaultConnection";
    QStringList fileExtensions;
    QList<QString> fileNames;
    QList<qint64>  fileSizes;
    QList<QString> filePaths;
    QList<QString> fileDateTimes;
    QList<QString> fileCatalogs;
    QThread *workerThread;

    int m_tempID = 0; // Temporary ID for update management

signals:
    void loadProgress(int filesLoaded, int totalFiles);

};

#endif // CATALOG_H
