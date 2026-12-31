#ifndef APPMANAGER_H
#define APPMANAGER_H

#include <functional>
#include <QObject>
#include <QMutex>
#include <QDebug>

//QtCore
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QStringList>
#include <QStringListModel>
#include <QTranslator>
#include <QDateTime>
#include <QAbstractTableModel>
#include <QSortFilterProxyModel>
#include <QStorageInfo>
#include <QStandardPaths>
#include <QTextStream>
#include <QSaveFile>
#include <QSettings>
#include <QFont>
#include <QFontInfo>
#include <QGuiApplication>
//QtGui
#include <QFileSystemModel>
#include <QClipboard>
#include <QStandardItemModel>
#include <QDesktopServices>
#include <QCloseEvent>
#include <QPixmap>
//QtSql
#include <QtSql>

//#include<QtSql/QSqlError>
//#include<QtSql/QSqlDatabase>
//#include<QtSql/QSqlQuery>
#include<QFile>

//QtMultimedia
//#include <QMediaPlayer>
//#include <QMediaMetaData>
//QtNetwork
#include <QNetworkAccessManager>
#include <QNetworkReply>
//QtCharts
//#include <QDateTimeAxis>
//#include <QtCharts/QBarSeries>
//#include <QtCharts/QBarSet>
//#include <QtCharts/QLineSeries>
//#include <QtCharts/QBarCategoryAxis>
//#include <QtCharts/QValueAxis>
//#include <QScatterSeries>
//#include <QtCharts/QLegendMarker>

//KF6
#include <KArchive>

//Katalog object classes
#include "core/collection.h"
#include "core/device.h"
#include "core/tag.h"
#include "core/deviceupdatemanager.h"
#include "core/catalogprogressmanager.h"
#include "core/collectionimporter.h"
#include "core/statistics.h"
#include "core/backupmappingmanager.h"
#include "core/catalogdifferenceengine.h"
#include "adapters/search.h"
#include "adapters/devicelistmodel.h"
#include "adapters/explorefilesmodel.h"
#include "adapters/devicetablemodel.h"
#include "adapters/backuppreviewmodel.h"
#include "filesview.h"
#include <QElapsedTimer>

class BackupJobStoppable;
class QThread;

class AppManager : public QObject
{
    Q_OBJECT
    Q_PROPERTY(DeviceListModel* deviceListModel READ getDeviceListModel NOTIFY deviceListModelChanged)
    // Every device, never collapsed: the device tree combo boxes (DVP-F42, CBX-F8)
    Q_PROPERTY(DeviceListModel* allDevicesModel READ getAllDevicesModel CONSTANT)
    Q_PROPERTY(qreal systemTextPointSize READ getSystemTextPointSize CONSTANT)
    // Current text size (system size × setting). QML reads this rather than
    // Kirigami.Theme.defaultFont, which on Windows/macOS is a startup snapshot
    // and does not follow the application font.
    Q_PROPERTY(qreal textPointSize READ getTextPointSize NOTIFY textPointSizeChanged)
    Q_PROPERTY(QSortFilterProxyModel* deviceFilterModel  READ getDeviceFilterModel  CONSTANT)
    Q_PROPERTY(QAbstractItemModel*    searchSortModel   READ getSearchSortModel    CONSTANT)
    Q_PROPERTY(QAbstractItemModel*    exploreSortModel  READ getExploreSortModel   CONSTANT)
    Q_PROPERTY(QAbstractItemModel*    backupPreviewModel READ getBackupPreviewModel CONSTANT)
    // Per-file report of the last backup run (SpecBackup.md BKP-F29)
    Q_PROPERTY(bool backupReportAvailable READ backupReportAvailable NOTIFY backupReportChanged)
    Q_PROPERTY(QAbstractItemModel*    deviceTableModel  READ getDeviceTableModel   CONSTANT)
    Q_PROPERTY(int     selectedDeviceId   READ getSelectedDeviceId   NOTIFY selectedDeviceChanged)
    Q_PROPERTY(QString selectedDeviceName READ getSelectedDeviceName NOTIFY selectedDeviceChanged)
    Q_PROPERTY(QString selectedDeviceType READ getSelectedDeviceType NOTIFY selectedDeviceChanged)
    Q_PROPERTY(QString selectedDevicePath READ getSelectedDevicePath NOTIFY selectedDeviceChanged)
    Q_PROPERTY(bool    selectedDeviceIsActive READ getSelectedDeviceIsActive NOTIFY selectedDeviceChanged)
    Q_PROPERTY(bool    selectedDeviceIsArchived READ getSelectedDeviceIsArchived NOTIFY selectedDeviceChanged)
    Q_PROPERTY(QString databaseMode           READ getDatabaseMode           NOTIFY databaseModeChanged)
    Q_PROPERTY(QString appReleaseDate         READ getAppReleaseDate         CONSTANT)
    Q_PROPERTY(QString databaseSchemaVersion  READ getDatabaseSchemaVersion  NOTIFY databaseModeChanged FINAL)
    Q_PROPERTY(QString imageFolderPath        READ getImageFolderPath        WRITE setImageFolderPath   NOTIFY imageFolderPathChanged)
    Q_PROPERTY(bool canExpandDevices READ canExpandDevices NOTIFY deviceExpandLevelChanged)
    Q_PROPERTY(bool canCollapseDevices READ canCollapseDevices NOTIFY deviceExpandLevelChanged)
    Q_PROPERTY(bool showDeviceInfo READ getShowDeviceInfo WRITE setShowDeviceInfo NOTIFY showDeviceInfoChanged)
    Q_PROPERTY(bool showActiveOnly   READ getShowActiveOnly   WRITE setShowActiveOnly   NOTIFY deviceActiveFilterChanged)
    Q_PROPERTY(bool showInactiveOnly READ getShowInactiveOnly WRITE setShowInactiveOnly NOTIFY deviceActiveFilterChanged)
    Q_PROPERTY(bool hideCatalogs     READ getHideCatalogs     WRITE setHideCatalogs     NOTIFY hideCatalogsChanged)
    Q_PROPERTY(bool showArchived     READ getShowArchived     WRITE setShowArchived     NOTIFY showArchivedChanged)
    Q_PROPERTY(QVariantList operationQueue READ getOperationQueue NOTIFY operationQueueChanged)
    Q_PROPERTY(int operationQueueWaitingCount READ getOperationQueueWaitingCount NOTIFY operationQueueChanged)
    Q_PROPERTY(bool selectionIconOpensPicture READ getSelectionIconOpensPicture WRITE setSelectionIconOpensPicture NOTIFY selectionIconOpensPictureChanged)
    Q_PROPERTY(bool selectionShowPictures READ getSelectionShowPictures WRITE setSelectionShowPictures NOTIFY selectionShowPicturesChanged)
    Q_PROPERTY(bool refreshDeviceStatusOnActivation READ getRefreshDeviceStatusOnActivation WRITE setRefreshDeviceStatusOnActivation NOTIFY refreshDeviceStatusOnActivationChanged)
    Q_PROPERTY(bool showSelectionPage READ getShowSelectionPage WRITE setShowSelectionPage NOTIFY showSelectionPageChanged)
    Q_PROPERTY(bool deviceFilterFromSelection READ getDeviceFilterFromSelection WRITE setDeviceFilterFromSelection NOTIFY deviceFilterFromSelectionChanged)
    // Devices page display mode and its Full Table option (SpecDevicesPage
    // DVP-F4). DisplayFullDeviceTable is the key K2 already writes, so a
    // collection carries one shared value between the two versions.
    Q_PROPERTY(bool deviceDisplayAsGallery READ getDeviceDisplayAsGallery WRITE setDeviceDisplayAsGallery NOTIFY deviceDisplayAsGalleryChanged)
    Q_PROPERTY(bool deviceDisplayAsTable READ getDeviceDisplayAsTable WRITE setDeviceDisplayAsTable NOTIFY deviceDisplayAsTableChanged)
    Q_PROPERTY(bool deviceDisplayFullTable READ getDeviceDisplayFullTable WRITE setDeviceDisplayFullTable NOTIFY deviceDisplayFullTableChanged)
    // Which of the three Devices views is shown (SpecDevicesPage DVP-F7).
    // Stored under K2's own Devices/DisplayContents key, so the choice follows a
    // collection between the two versions.
    Q_PROPERTY(QString deviceDisplayContents READ getDeviceDisplayContents WRITE setDeviceDisplayContents NOTIFY deviceDisplayContentsChanged)
    Q_PROPERTY(bool searchKeepsSelection READ getSearchKeepsSelection WRITE setSearchKeepsSelection NOTIFY searchKeepsSelectionChanged)
    Q_PROPERTY(bool checkVersionChoice READ getCheckVersionChoice WRITE setCheckVersionChoice NOTIFY checkVersionChoiceChanged)
    Q_PROPERTY(bool fileSortCaseSensitive READ getFileSortCaseSensitive WRITE setFileSortCaseSensitive NOTIFY fileSortCaseSensitiveChanged)
    // Permanent file deletion is off until the user asks for it. Gates the
    // Delete actions on Search Results and Explore; Move to Trash is not gated,
    // being recoverable.
    Q_PROPERTY(bool allowFileDeletion READ getAllowFileDeletion WRITE setAllowFileDeletion NOTIFY allowFileDeletionChanged)
    // 0 = Desktop Theme, 1 = Katalog Colors, 2 = Desktop Theme (gray). Same
    // Settings/Theme key and numbering as K2 for 0 and 1, so a user's existing
    // choice carries over untouched; 2 is K3-only and K2 will coerce it to 1.
    Q_PROPERTY(int  themeId READ getThemeId WRITE setThemeId NOTIFY themeIdChanged)
    Q_PROPERTY(bool katalogTheme READ getKatalogTheme NOTIFY themeIdChanged)
    // K2's own "Use bigger icon size" choice, on K2's own key, so the two
    // versions share one preference (SpecTheme.md THM-F7 / THM-C8).
    Q_PROPERTY(bool biggerIconSize READ getBiggerIconSize WRITE setBiggerIconSize NOTIFY biggerIconSizeChanged)
    Q_PROPERTY(QVariantList recentCollections READ getRecentCollections NOTIFY recentCollectionsChanged)
    Q_PROPERTY(QString currentCollectionDisplayName READ getCurrentCollectionDisplayName NOTIFY recentCollectionsChanged)
    Q_PROPERTY(QString currentCollectionIconName    READ getCurrentCollectionIconName    NOTIFY recentCollectionsChanged)
    Q_PROPERTY(bool    searchIsRunning   READ getSearchIsRunning   NOTIFY searchStateChanged)
    // Memory-mode Explore load, reported in the activity panel (EXP-F28, OPQ-F19)
    Q_PROPERTY(bool    exploreLoadIsRunning READ getExploreLoadIsRunning NOTIFY exploreLoadStateChanged)
    Q_PROPERTY(QString exploreStatusText    READ getExploreStatusText    NOTIFY exploreStatusTextChanged)
    Q_PROPERTY(bool    searchIsPaused    READ getSearchIsPaused    NOTIFY searchStateChanged)
    Q_PROPERTY(QString searchStatusText  READ getSearchStatusText  NOTIFY searchStatusTextChanged)
    // Search results footer filters (SpecSearchResultsFilters.md). Both narrow
    // the rows already displayed; neither runs a search.
    Q_PROPERTY(QString searchNameFilter    READ getSearchNameFilter    WRITE setSearchNameFilter    NOTIFY searchFiltersChanged)
    Q_PROPERTY(QVariantList searchCatalogFilters READ getSearchCatalogFilters NOTIFY searchFiltersChanged)
    // Results ticked for the batch actions, and those of them a filter hides (SRS-F13, SRS-F28)
    Q_PROPERTY(int     searchTickedCount       READ getSearchTickedCount       NOTIFY searchTickedChanged)
    Q_PROPERTY(int     searchHiddenTickedCount READ getSearchHiddenTickedCount NOTIFY searchTickedChanged)
    Q_PROPERTY(QVariantList searchCatalogsFound READ getSearchCatalogsFound NOTIFY searchCatalogsFoundChanged)
    Q_PROPERTY(bool    catalogIsCreating READ getCatalogIsCreating NOTIFY catalogIsCreatingChanged)
    Q_PROPERTY(QString catalogStatusText READ getCatalogStatusText NOTIFY catalogStatusTextChanged)
    Q_PROPERTY(bool    importIsRunning   READ getImportIsRunning   NOTIFY importIsRunningChanged)
    Q_PROPERTY(QString importStatusText  READ getImportStatusText  NOTIFY importStatusTextChanged)
    Q_PROPERTY(QString importReportText  READ getImportReportText  NOTIFY importReportTextChanged)
    // Collection export (SpecCollectionExport.md)
    Q_PROPERTY(bool    exportIsRunning   READ getExportIsRunning   NOTIFY exportStateChanged)
    Q_PROPERTY(QString exportStatusText  READ getExportStatusText  NOTIFY exportStateChanged)
    Q_PROPERTY(DeviceListModel* importSourceDeviceModel READ getImportSourceDeviceModel NOTIFY importSourceChanged)
    Q_PROPERTY(bool updateBeforeBackup READ updateBeforeBackup WRITE setUpdateBeforeBackup NOTIFY updateBeforeBackupChanged)
    Q_PROPERTY(bool catalogUpdateForBackupRunning READ catalogUpdateForBackupRunning NOTIFY catalogUpdateForBackupRunningChanged)
    Q_PROPERTY(QString catalogUpdateForBackupStatusText READ getCatalogUpdateForBackupStatusText NOTIFY catalogUpdateForBackupStatusChanged)
    Q_PROPERTY(bool backupPreviewRunning READ backupPreviewRunning NOTIFY backupPreviewRunningChanged)
    Q_PROPERTY(QString backupPreviewStatusText READ getBackupPreviewStatusText NOTIFY backupPreviewStatusChanged)
    Q_PROPERTY(int runningBackupMappingId READ runningBackupMappingId NOTIFY runningBackupMappingIdChanged)
    Q_PROPERTY(bool    deviceUpdateIsRunning  READ getDeviceUpdateIsRunning  NOTIFY deviceUpdateStateChanged)
    Q_PROPERTY(QString deviceUpdateStatusText READ getDeviceUpdateStatusText NOTIFY deviceUpdateStatusChanged)
    Q_PROPERTY(bool    isFirstRun             READ isFirstRun                NOTIFY firstRunChanged)

public:
    explicit AppManager(QObject *parent = nullptr);

    //Application version
    QString currentVersion;
    QString releaseDate;
    bool checkVersionChoice;
    bool m_fileSortCaseSensitive = false;
    bool firstRun;
    bool developmentMode;
    int themeID;

    //Objects
    Collection *collection = new Collection();
    Device *selectedDevice = new Device(); //selected device from selection panel, used for operations on any screen
    Device *activeDevice   = new Device(); //active device from any screen, used for operations from that screen
    Device *catalogDevice  = new Device(); //selected catalog/device from Catalog screen
    Device *exploreDevice  = new Device(); //tempory catalog/device to be use in Exploore screen
    SearchSync *searchObject = nullptr;
    DeviceListModel *deviceListModel = nullptr;
    QSortFilterProxyModel *m_deviceFilterModel = nullptr;
    QString lastDatabaseError;
    int m_deviceExpandLevel = -1; // -1=show all; 0..N=show levels 0..N

public slots:
    //Global
    void initiateApp();
    void checkVersion();

    // Database selection methods
    void selectSQLiteDatabase();
    QString getDatabaseFilePath() const;
    void setDatabaseFilePath(const QString &path);
    bool reconnectToDatabase();
    QString getCurrentDatabaseInfo() const;
    void initializeDeviceListModel();
    void refreshAllUI();
    void refreshDeviceList();
    // Rebuilds the device list model and notifies QML, without probing. Split
    // out so the activation refresh can reload only when a status actually
    // changed, instead of resetting the model on every activation.
    void reloadDeviceListModel();
    void refreshSearchResults();
    void refreshStatistics();

    //Database
    QString startDatabase();

    // Collection management
    Q_INVOKABLE QString getDatabaseMode() const;
    Q_INVOKABLE QString getCollectionFolder() const;
    Q_INVOKABLE void openDatabaseFile();
    Q_INVOKABLE void openCollectionMemory(const QString &folder);
    Q_INVOKABLE void openCollectionHosted(const QString &hostName, const QString &dbName,
                                          int port, const QString &userName, const QString &password);
    // "localhost", "private" or "invalid" (SpecHostedSecurity.md HST-F2..F4)
    Q_INVOKABLE QString hostedHostCheck(const QString &hostName) const;
    Q_INVOKABLE void    createNewSQLiteCollection(const QString &path);
    Q_INVOKABLE QString getNewCollectionDefaultPath() const;
    // Default folder for folder pickers: .db folder (File), collection folder
    // (Memory), or user home (Hosted). Reusable across pages.
    Q_INVOKABLE QString getCollectionBrowsePath() const;

    //Useful functions
    void executeSearch();
    void setSearchObject(SearchSync *search);

    DeviceListModel* getDeviceListModel() const { return deviceListModel; }
    DeviceListModel* getAllDevicesModel() const { return m_allDevicesModel; }
    QSortFilterProxyModel* getDeviceFilterModel() const { return m_deviceFilterModel; }

    Q_INVOKABLE void setDeviceFilter(const QString &text);
    Q_INVOKABLE void expandDevices();
    Q_INVOKABLE void collapseDevices();
    Q_INVOKABLE void expandDevice(int deviceId);
    Q_INVOKABLE void collapseDevice(int deviceId);
    Q_INVOKABLE void openDeviceFolder(int deviceId);
    Q_INVOKABLE bool canExpandDevices() const;
    Q_INVOKABLE bool canCollapseDevices() const;
    bool getShowDeviceInfo() const;
    void setShowDeviceInfo(bool value);
    // Active / inactive filter of the Selection list; at most one is on (SEL-F13)
    bool getShowActiveOnly() const;
    void setShowActiveOnly(bool value);
    bool getShowInactiveOnly() const;
    void setShowInactiveOnly(bool value);
    bool getHideCatalogs() const;   // Selection list only (SEL-F19)
    void setHideCatalogs(bool value);
    bool getShowArchived() const;   // Selection and Devices pages (DAR-F4)
    void setShowArchived(bool value);
    bool getSelectedDeviceIsArchived() const;
    bool getSelectionIconOpensPicture() const;
    void setSelectionIconOpensPicture(bool value);
    bool getSelectionShowPictures() const;
    void setSelectionShowPictures(bool value);
    // Full path of a storage's picture, empty when there is none (DVP-F34).
    // storageId is the internal key, the device's external ID.
    Q_INVOKABLE QString storagePictureFile(int storageId) const;
    bool getRefreshDeviceStatusOnActivation() const;
    void setRefreshDeviceStatusOnActivation(bool value);
    bool getAllowFileDeletion() const;
    void setAllowFileDeletion(bool value);
    int  getThemeId() const;
    void setThemeId(int value);
    // Only Katalog Colors forces the brand palette; both Desktop variants follow
    // the desktop, one from its accent and one from its greys.
    bool getKatalogTheme() const { return getThemeId() == 1; }
    bool getBiggerIconSize() const;
    void setBiggerIconSize(bool value);
    // Called when the application becomes active. Does nothing unless the
    // setting above is on; then skips cheaply when nothing was mounted or
    // unmounted, or when a probe already ran in the last 30 seconds.
    Q_INVOKABLE void refreshDeviceActiveOnActivation();
    bool getShowSelectionPage() const;
    void setShowSelectionPage(bool value);
    bool getDeviceFilterFromSelection() const;
    void setDeviceFilterFromSelection(bool value);
    bool getDeviceDisplayAsGallery() const;
    void setDeviceDisplayAsGallery(bool value);
    bool getDeviceDisplayAsTable() const;
    void setDeviceDisplayAsTable(bool value);
    bool getDeviceDisplayFullTable() const;
    void setDeviceDisplayFullTable(bool value);
    QString getDeviceDisplayContents() const;
    void setDeviceDisplayContents(const QString &value);
    bool getSearchKeepsSelection() const;
    void setSearchKeepsSelection(bool value);
    QString getAppReleaseDate() const { return releaseDate; }
    bool getCheckVersionChoice() const;
    void setCheckVersionChoice(bool value);
    bool getFileSortCaseSensitive() const;
    void setFileSortCaseSensitive(bool value);
    QString getSelectedDevicePath() const;
    Q_INVOKABLE void    openSettingsFile();
    Q_INVOKABLE QString getSettingsFilePath() const;
    Q_INVOKABLE QString getDatabaseSchemaVersion();
    Q_INVOKABLE void    setLastPage(const QString &pageName);
    Q_INVOKABLE QString getLastPage() const;
    Q_INVOKABLE QVariantMap getWindowGeometry() const;
    Q_INVOKABLE void        saveWindowGeometry(int x, int y, int width, int height, bool maximized);
    Q_INVOKABLE QVariantMap getDefaultWindowSize(const QString &screenName) const;
    // "1280×800": tooltip of the Reset window size button, not translated (WIN-C5).
    Q_INVOKABLE QString     getDefaultWindowSizeText() const
    { return QString::number(kDefaultWindowWidth) + QChar(0x00D7) + QString::number(kDefaultWindowHeight); }
    Q_INVOKABLE void        setTextScale(qreal scale);
    qreal                   getSystemTextPointSize() const { return QFontInfo(m_systemFont).pointSizeF(); }
    qreal                   getTextPointSize() const { return QFontInfo(QGuiApplication::font()).pointSizeF(); }

    void selectDeviceById(int deviceId);
    QString getSelectedDeviceName() const;
    int     getSelectedDeviceId()   const;
    QString getSelectedDeviceType() const;
    bool    getSelectedDeviceIsActive() const;

    Q_INVOKABLE QStringList  getTagNames() const;

    // Statistics
    Q_INVOKABLE QVariantMap getStatisticsData(const QString &source, const QString &dataType, const QString &startDate) const;
    Q_INVOKABLE QString     getStatisticsSetting(const QString &key) const;
    Q_INVOKABLE int         getColumnWidthSetting(const QString &key) const;
    Q_INVOKABLE void        setColumnWidthSetting(const QString &key, int width);
    // Explore tree / file list division, in K2's splitter keys (EXP-F34/C27)
    Q_INVOKABLE QVariantList getExploreSplitterWidths() const;
    Q_INVOKABLE void         setExploreSplitterSizes(int treeWidth, int treeHeight, int filesWidth, int filesHeight);
    Q_INVOKABLE void        setStatisticsSetting(const QString &key, const QVariant &value);

    // Backup
    Q_INVOKABLE QVariantList getBackupMappings(const QString &filterType = "None", int deviceId = -1, const QString &mappingType = "All") const;
    Q_INVOKABLE QVariantMap  getBackupTotals(const QString &filterType = "None", int deviceId = -1, const QString &mappingType = "All") const;
    Q_INVOKABLE QString      createBackupMapping(const QString &name, const QString &type, int sourceId, int targetId, bool strictCopy, const QString &conflictMode, bool sourceDrive, bool includeEmptyDirs, bool flat);
    Q_INVOKABLE QString      updateBackupMapping(int mappingId, const QString &name, const QString &type, int sourceId, int targetId, bool strictCopy, const QString &conflictMode, bool sourceDrive, bool includeEmptyDirs, bool flat);
    Q_INVOKABLE QString      duplicateBackupMapping(int mappingId);
    Q_INVOKABLE bool         deleteBackupMapping(int mappingId);
    Q_INVOKABLE bool         invertBackupMapping(int mappingId);
    Q_INVOKABLE void         startBackupPreview(int mappingId);
    // A link card's "Export to CSV": computes that link's preview, then exports it
    // instead of opening the Preview page (BKP-F26)
    Q_INVOKABLE void         exportBackupLinkToCsv(int mappingId);
    Q_INVOKABLE void         stopBackupPreview();
    Q_INVOKABLE QVariantMap  lastBackupPreviewSummary() const { return m_lastPreviewSummary; }
    bool                     backupReportAvailable() const { return !m_lastReportSummary.isEmpty(); }
    // Fills the preview table with the last run's rows; returns its totals line (BKP-F29)
    Q_INVOKABLE QString      showLastBackupReport();
    Q_INVOKABLE void         runBackup(int mappingId);
    // Run several links one after another (SpecBackup.md BKP-F18). The eligible ids are
    // chosen on the page, from the links currently listed under its filters.
    Q_INVOKABLE void         runListedBackups(const QVariantList &mappingIds);
    Q_INVOKABLE void         stopBackup();
    Q_INVOKABLE void         pauseBackup();
    Q_INVOKABLE void         resumeBackup();
    Q_INVOKABLE QVariantMap  replicateDirectories(int mappingId);
    Q_INVOKABLE QString      exportLastBackupPreviewToCsv();
    Q_INVOKABLE QString      generateLuckyBackupProfile(const QVariantList &mappingIds);
    Q_INVOKABLE QString      getBackupSetting(const QString &key) const;
    Q_INVOKABLE void         setBackupSetting(const QString &key, const QVariant &value);

    // Catalog-update-before-backup
    bool updateBeforeBackup() const;
    void setUpdateBeforeBackup(bool v);
    bool catalogUpdateForBackupRunning() const { return m_catalogUpdateForBackupRunning; }
    QString getCatalogUpdateForBackupStatusText() const { return m_catalogUpdateForBackupStatusText; }
    bool backupPreviewRunning() const { return m_backupPreviewRunning; }
    int runningBackupMappingId() const { return m_runningBackupMappingId; }
    QString getBackupPreviewStatusText() const { return m_backupPreviewStatusText; }
    Q_INVOKABLE void prepareCatalogsForMapping(int mappingId);

    Q_INVOKABLE QVariantList getTagEntries(const QString &filterName = QString()) const;
    Q_INVOKABLE bool         createTag(const QString &name, const QString &path);
    Q_INVOKABLE bool         deleteTag(int tagID);

    // Search progress
    bool    getSearchIsRunning()  const { return m_searchIsRunning; }
    bool    getSearchIsPaused()   const { return m_searchIsPaused; }
    QString getSearchStatusText() const { return m_searchStatusText; }
    void onSearchProgress(int filesProcessed);
    Q_INVOKABLE void stopSearch();
    bool    getExploreLoadIsRunning() const { return m_exploreLoadIsRunning; }
    QString getExploreStatusText()    const { return m_exploreStatusText; }
    Q_INVOKABLE void stopExploreLoad();
    Q_INVOKABLE void pauseSearch();
    Q_INVOKABLE void resumeSearch();

    // Catalog creation progress
    bool    getCatalogIsCreating()  const { return m_catalogIsCreating; }
    QString getCatalogStatusText()  const { return m_catalogStatusText; }

    // Import progress
    bool    getImportIsRunning()  const { return m_importIsRunning; }
    QString getImportStatusText() const { return m_importStatusText; }
    QString getImportReportText() const { return m_importReportText; }

    // Collection export (SpecCollectionExport.md)
    bool    getExportIsRunning()  const { return m_exportIsRunning; }
    QString getExportStatusText() const { return m_exportStatusText; }
    Q_INVOKABLE void exportToSQLiteFile(const QString &filePath);
    Q_INVOKABLE void exportToMemoryMode(const QString &folderPath);
    Q_INVOKABLE void cancelExport() { m_exportCancelRequested = true; }

    // Catalog creation
    Q_INVOKABLE QString      createCatalog(const QString &name, const QString &path,
                                           int storageId,
                                           const QString &fileType, bool includeSubDir,
                                           bool includeHidden, bool includeSymlinks,
                                           bool isFullDevice,
                                           const QString &includeMetadata,
                                           const QString &includeChecksum,
                                           const QStringList &perCatalogExcludes);
    Q_INVOKABLE void         stopCatalogCreation();
    Q_INVOKABLE bool         isDirectoryEmpty(const QString &path) const;

    // Storage pre-selection for Create page (used by DeviceTreeComboBox storageOnly mode)
    Q_INVOKABLE int getDefaultStorageId() const;

    // Device edit
    Q_INVOKABLE QVariantMap  getDeviceDetails(int deviceId) const;
    Q_INVOKABLE QString      saveDeviceBasicFields(int deviceId, const QString &name, int parentId, const QString &path, const QString &comment);
    Q_INVOKABLE QVariantMap  checkCatalogOptionChanges(int deviceId, const QString &fileType, bool includeSubDir,
                                                       bool includeHidden,
                                                       const QString &includeMetadata, const QString &includeChecksum,
                                                       bool isFullDevice) const;
    Q_INVOKABLE QString      saveCatalogOptions(int deviceId, const QString &fileType, bool includeSubDir,
                                                bool includeHidden,
                                                const QString &includeMetadata, const QString &includeChecksum,
                                                bool isFullDevice);
    Q_INVOKABLE QString      saveStorageDetails(int deviceId, const QVariantMap &fields);
    Q_INVOKABLE void         triggerDeviceRescan(int deviceId);
    Q_INVOKABLE void         triggerStoragePathReplace(int deviceId, const QString &previousPath, const QString &newPath);
    Q_INVOKABLE QStringList  getDeviceExcludeFolders(int deviceId) const;
    Q_INVOKABLE bool         addDeviceExcludeFolder(int deviceId, const QString &path);
    Q_INVOKABLE bool         removeDeviceExcludeFolder(int deviceId, const QString &path);

    // Device delete
    Q_INVOKABLE QVariantMap  checkDeviceDeleteAllowed(int deviceId) const;
    Q_INVOKABLE QString      deleteDevice(int deviceId);
    // Backup page links that deleting this device also deletes (BKP-F44 warning)
    Q_INVOKABLE int          countBackupLinksForDevice(int deviceId) const;
    // Links shown now that archiving this device would hide (DAR-F14)
    Q_INVOKABLE int          countBackupLinksHiddenByArchive(int deviceId) const;
    Q_INVOKABLE bool         deviceIsArchived(int deviceId) const;
    // Whether Archive, or Restore when it is archived, is possible (DAR-F16, F17, F32, F35, F36)
    Q_INVOKABLE bool         canToggleArchived(int deviceId) const;
    // Archive (true) or restore (false). Refused while another operation runs (DAR-F23)
    Q_INVOKABLE bool         setDeviceArchived(int deviceId, bool archived);
    // Deletes a results link's two catalogs, and so the link (BKP-F48, BKP-F44).
    // No file on disk is touched. Returns "" or an error message.
    Q_INVOKABLE QString      deleteResultsLink(int mappingId);

    // Devices page operations
    Q_INVOKABLE QVariantList getDeviceList(const QString &viewFilter = "All", int scopeDeviceId = 0) const;
    Q_INVOKABLE int          addDeviceVirtual(int parentId);
    Q_INVOKABLE int          addDeviceStorage(int parentId);
    Q_INVOKABLE void         updateDevice(int deviceId);
    Q_INVOKABLE void         updateAllActiveDevices(bool showEachReport = false);
    // Operation queue (SpecOperationQueue.md)
    QVariantList             getOperationQueue() const;
    int                      getOperationQueueWaitingCount() const { return m_pendingDeviceUpdates.size(); }
    Q_INVOKABLE void         removeQueuedOperation(int index);
    Q_INVOKABLE void         clearOperationQueue();
    Q_INVOKABLE void         stopDeviceUpdate();
    Q_INVOKABLE void         gentleStopDeviceUpdate();
    Q_INVOKABLE QVariantMap  recordDevicesSnapshot();
    Q_INVOKABLE void         splitCatalogBySubDirectory(int deviceId);   // result: splitCompleted
    Q_INVOKABLE void         splitCatalogByFileType(int deviceId, bool verifyFirst);
    Q_INVOKABLE QVariantMap  verifyDeviceChecksums(int deviceId);
    // MIME verification of one catalog (SpecMimeVerification.md MIV-F1..F5)
    Q_INVOKABLE void         verifyMimeTypes(int deviceId);
    // Duplicate a physical Catalog or Storage; ends with duplicateCompleted (SpecDeviceDuplicate.md)
    Q_INVOKABLE void         duplicateDevice(int deviceId, const QString &deviceName);
    Q_INVOKABLE QString      unassignDevice(int deviceId, int parentId);
    Q_INVOKABLE QString      assignCatalogToDevice(int catalogDeviceId, int virtualDeviceId);
    Q_INVOKABLE void         launchFilelight(int deviceId);
    Q_INVOKABLE QString      importFromVVV(const QString &path);
    bool    getDeviceUpdateIsRunning()  const { return m_deviceUpdateIsRunning; }
    QString getDeviceUpdateStatusText() const { return m_deviceUpdateStatusText; }

    // Explore page
    // Opens a catalog in Explore. Returns the open's result, or one of:
    // refused (another operation runs, EXP-F32), deferred (a load runs; the
    // request is kept as the pending one, EXP-F31), loading (a Memory-mode load
    // has started; the result comes with exploreCatalogOpened, EXP-F28).
    Q_INVOKABLE QVariantMap  exploreOpenCatalog(int deviceId);
    Q_INVOKABLE QVariantList getExploreFolders();
    Q_INVOKABLE QVariantList getExploreEntries(const QString &folderPath, bool showFolders, bool showSubFolders);
    Q_INVOKABLE void         loadExploreEntries(const QString &folderPath, bool showFolders, bool showSubFolders);
    Q_INVOKABLE void         exploreRemoveRow(int proxyRow);
    Q_INVOKABLE QVariantMap  getExploreFolderStats(const QString &folderPath);
    Q_INVOKABLE QString      exploreGetChecksum(const QString &fileName, const QString &folderPath);

    // Sort
    Q_INVOKABLE void sortSearch(int column, int order);
    Q_INVOKABLE void sortExplore(int column, int order);
    Q_INVOKABLE void sortDeviceTable(int column, int order);
    /** Device tree table: opens or closes one row's children (DVP-F13). */
    Q_INVOKABLE void toggleDeviceTableRow(int row);
    Q_INVOKABLE QVariantMap deviceTableRowInfo(int row) const;

    QString getSearchNameFilter() const;
    void    setSearchNameFilter(const QString &text);
    /** The selected catalog IDs; empty means every catalog (SRF-F5). */
    QVariantList getSearchCatalogFilters() const;
    Q_INVOKABLE void toggleSearchCatalogFilter(int catalogId);
    /** Selection helpers (SRF-F11): every listed catalog, or the empty set. */
    Q_INVOKABLE void selectAllSearchCatalogFilters();
    Q_INVOKABLE void clearSearchCatalogFilters();
    /** The catalogs present in the current results: {catalogId, name} entries. */
    QVariantList getSearchCatalogsFound() const;
    Q_INVOKABLE int  getSearchSortColumn()  const;
    Q_INVOKABLE int  getSearchSortOrder()   const;
    Q_INVOKABLE int  getExploreSortColumn() const;
    Q_INVOKABLE int  getExploreSortOrder()  const;

    // Sort model accessors (for Q_PROPERTY)
    QAbstractItemModel *getSearchSortModel()  const { return m_searchSortModel; }
    QAbstractItemModel *getExploreSortModel() const { return m_exploreSortModel; }
    QAbstractItemModel *getBackupPreviewModel() const { return m_backupPreviewModel; }
    QAbstractItemModel *getDeviceTableModel()   const { return m_deviceTableSortModel; }

    /** Feeds the Devices page table with the rows already loaded for the cards. */
    Q_INVOKABLE void populateDeviceTable(const QString &viewFilter, const QVariantList &rows);
    /** Width hint for a visible table column, for the QML columnWidthProvider. */
    Q_INVOKABLE int  deviceTableColumnWidth(int column) const;
    Q_INVOKABLE int  deviceTableColumnOfKey(const QString &key) const;

    // Storage helpers
    Q_INVOKABLE QStringList  getStoragePictureList() const;
    Q_INVOKABLE QString      getStorageImageFolderPath() const;
    Q_INVOKABLE QString      formatDataSize(qlonglong bytes) const;
    Q_INVOKABLE QString      formatDataSizeDelta(qlonglong bytes) const;
    Q_INVOKABLE QVariantMap  refreshStorageFromDisk(int deviceId);

    // URL / path conversion helpers (cross-platform, wrap QUrl)
    Q_INVOKABLE QString      pathToFileUrl(const QString &path) const;
    Q_INVOKABLE QString      pathFromFileUrl(const QString &url) const;
    Q_INVOKABLE QString      normalizeSourcePath(const QString &path) const;

    // Exclude directories (collection-level)
    Q_INVOKABLE QStringList  getExcludeDirectories() const;
    Q_INVOKABLE bool         addExcludeDirectory(const QString &path);
    Q_INVOKABLE void         removeExcludeDirectory(const QString &path);

    // Search history
    Q_INVOKABLE QVariantList getSearchHistory() const;
    Q_INVOKABLE QVariantMap  restoreSearchHistory(const QString &dateTime);
    Q_INVOKABLE void         clearSearchHistory();
    Q_INVOKABLE void         keepLastSearchHistory(int count);

    // File / folder operations from results
    Q_INVOKABLE void    openFile(const QString &filePath);
    Q_INVOKABLE void    openFolder(const QString &folderPath);
    // Probes ONE device path at the moment of the click, rather than reading the
    // cached device_active, so a drive disconnected after the results were
    // produced is still detected (SpecDeviceActiveStatus.md DAS-F12).
    // deviceId <= 0 means the row has no device behind it (a connected-directory
    // search browses a live folder), and is reported active.
    Q_INVOKABLE bool    probeDeviceActive(int deviceId);
    // Same probe for a Search results row. `row` is a row of the SORTED proxy and
    // is resolved through it, never by indexing the result arrays, and the device
    // is read by role name so no role number is hardcoded in QML.
    Q_INVOKABLE bool    searchRowDeviceIsActive(int row);
    Q_INVOKABLE int     searchRowDeviceId(int row) const;
    // Same probe for the device the Explore page is currently showing.
    Q_INVOKABLE bool    probeExploreDeviceActive();
    // Busy cursor over the whole window while long work blocks it, as K2 does
    // around opening a catalog in Explore. Calls do not stack.
    Q_INVOKABLE void    setBusyCursor(bool busy);
    // The delay that lets a change reach the screen before blocking work starts
    // (kStartDeferralMs, OPQ-F11), for QML callers.
    Q_INVOKABLE int     startDeferralMs() const;
    // Whether the file or folder about to be opened exists, tested once at click
    // time on that one path, so a stale catalog does not hand a missing path to
    // the desktop environment (SpecDeviceActiveStatus.md DAS-F13).
    Q_INVOKABLE bool    pathExists(const QString &path) const;
    // Row of a device in the filtered Selection list, or -1 when it is not shown.
    // Lets the UI scroll to a device without hardcoding a role number.
    Q_INVOKABLE int     selectionRowForDevice(int deviceId) const;

    Q_INVOKABLE void    copyToClipboard(const QString &text);
    // Version and environment facts for pasting into a bug report (SpecAbout.md).
    Q_INVOKABLE QString systemInformation();
    // Ticked results (SRS-F24, SRS-F25); every batch action below runs on them, or on all
    // results when nothing is ticked (SRS-F13).
    int                 getSearchTickedCount() const;
    int                 getSearchHiddenTickedCount() const;
    Q_INVOKABLE void    toggleSearchResultTicked(int row);
    Q_INVOKABLE void    tickShownSearchResults();
    Q_INVOKABLE void    clearTickedSearchResults();
    Q_INVOKABLE QString exportSearchResultsToCSV();
    Q_INVOKABLE QString exportSearchResultsAsCatalog();
    Q_INVOKABLE int     createResultsCopyLink(const QString &targetFolder, bool move = false,
                                              bool flat = false, bool deleteWhenDone = false);
    Q_INVOKABLE int          batchMoveSearchResultsToTrash();
    Q_INVOKABLE int          batchDeleteSearchResults();
    Q_INVOKABLE QVariantMap  batchVerifyChecksums();
    Q_INVOKABLE QVariantMap  batchGetMetadata();
    // "Open with": all file results in one application chosen by the user (SRS-F21, SRS-F22).
    // False only in the Flatpak version without the permission to start host applications (SRS-C9).
    Q_INVOKABLE bool         canOpenWithApplication() const;
    // A Flatpak file picker returns a sandbox path: there, only a command can be given.
    Q_INVOKABLE bool         canPickApplicationFile() const;
    // Applications already used, most recent first.
    Q_INVOKABLE QStringList  openWithApplications() const;
    Q_INVOKABLE void         removeOpenWithApplication(const QString &command);
    // { total, available }: results as distinct files, and those that can be reached now.
    Q_INVOKABLE QVariantMap  openWithFileCounts() const;
    // `command` is a program file or a command line. Returns "" when started, else
    // "no-files", "too-many" or "not-started" (codes, worded by the page).
    Q_INVOKABLE QString      openSearchResultsWith(const QString &command);

    // Single-file operations from context menu
    // catalogId: catalog of the search result, or open in Explore, which then stops
    // listing the file or folder (SRS-F17, EXP-F37)
    Q_INVOKABLE bool    moveFileToTrash(const QString &fullPath, int catalogId = 0);
    // The line of a file trashed or deleted from the row menu leaves the results (SRS-F31)
    Q_INVOKABLE void    removeSearchResult(const QString &fullPath, int catalogId);
    Q_INVOKABLE bool    moveFolderToTrash(const QString &folderPath, int catalogId);
    Q_INVOKABLE bool    deleteSingleFile(const QString &fullPath, int catalogId = 0);
    Q_INVOKABLE bool         catalogIncludesExtendedMetadata(int catalogId);
    Q_INVOKABLE bool         catalogIncludesMetadata(int catalogId);
    Q_INVOKABLE QString      getFileMetadataJson(int catalogId, const QString &fileName, const QString &folderPath);
    Q_INVOKABLE QVariantList getFileMetadataParsedFields(int catalogId, const QString &fileName, const QString &folderPath);
    Q_INVOKABLE QString calculateAndSaveChecksum(const QString &filePath, const QString &fileName, const QString &folderPath, int catalogId);
    Q_INVOKABLE QString verifyFileChecksum(const QString &filePath, const QString &expectedChecksum);
    Q_INVOKABLE QString calculateChecksumMd5(const QString &filePath);

    Q_INVOKABLE bool    shouldShowAlphaWarning() const;
    Q_INVOKABLE void    setAlphaWarningShown();
    bool                isFirstRun() const { return m_firstRun; }
    Q_INVOKABLE void    clearFirstRun();

    // Recent collections
    QVariantList getRecentCollections() const;
    Q_INVOKABLE void openRecentCollection(const QVariantMap &entry);
    QString getCurrentCollectionDisplayName() const;
    QString getCurrentCollectionIconName() const;

    // Hosted database settings
    Q_INVOKABLE QString getHostName() const;
    Q_INVOKABLE QString getDatabaseName() const;
    Q_INVOKABLE QString getPhpMyAdminUrl() const;
    Q_INVOKABLE void    setPhpMyAdminUrl(const QString &url);
    Q_INVOKABLE int     getDatabasePort() const;
    Q_INVOKABLE QString getDatabaseUserName() const;
    Q_INVOKABLE QString getDatabasePassword() const;

    // Image folder
    Q_INVOKABLE QString getImageFolderPath() const;
    Q_INVOKABLE void    setImageFolderPath(const QString &path);

    // Collection import
    Q_INVOKABLE QStringList       getImportSourcePaths() const;
    // Quality check (SpecQualityCheck.md): list of {check, rows, error}
    Q_INVOKABLE QVariantList      runQualityChecks() const;
    Q_INVOKABLE void              openImportSource(const QString &path);
    Q_INVOKABLE QString           importDevice(int srcDeviceId);
    DeviceListModel              *getImportSourceDeviceModel() const { return m_importSourceDeviceModel; }
    Q_INVOKABLE QString      updateAllImportsFromSource(const QString &path);

    // Language
    Q_INVOKABLE QVariantList getLanguageList() const;
    Q_INVOKABLE QString      getCurrentLanguage() const;
    Q_INVOKABLE void         setLanguage(const QString &languageCode);

signals:
    void textPointSizeChanged();
    void searchStateChanged();
    void exploreLoadStateChanged();
    void exploreStatusTextChanged();
    // End of a Memory-mode Explore load: the open's result, or stopped
    void exploreCatalogOpened(const QVariantMap &info);
    // The latest open requested during a load, to run now that it has ended
    void exploreOpenPending(int deviceId);
    void searchStatusTextChanged();
    void searchFiltersChanged();
    void searchTickedChanged();
    void searchResultsAboutToBeRemoved();   // lines leave the results on screen (SRS-F31)
    void searchResultsRemoved();
    void searchCatalogsFoundChanged();
    void catalogIsCreatingChanged();
    void catalogStatusTextChanged();
    void catalogCreationCompleted(bool success, const QString &report);
    void excludeDirectoriesChanged();
    void deviceListModelChanged();
    void deviceExpandLevelChanged();
    void showDeviceInfoChanged();
    void deviceActiveFilterChanged();
    void hideCatalogsChanged();
    void showArchivedChanged();
    void operationQueueChanged();
    void selectionIconOpensPictureChanged();
    void selectionShowPicturesChanged();
    void refreshDeviceStatusOnActivationChanged();
    void allowFileDeletionChanged();
    void themeIdChanged();
    void biggerIconSizeChanged();
    void showSelectionPageChanged();
    void searchKeepsSelectionChanged();
    void deviceFilterFromSelectionChanged();
    void deviceDisplayAsGalleryChanged();
    void deviceDisplayAsTableChanged();
    void deviceDisplayFullTableChanged();
    void deviceDisplayContentsChanged();
    void checkVersionChoiceChanged();
    // A newer release is published (SpecVersionCheck.md VCK-F2)
    void newVersionAvailable(const QString &currentVersion, const QString &latestVersion,
                             const QString &releaseNotesUrl);
    void fileSortCaseSensitiveChanged();
    void databasePathChanged(const QString &newPath);
    void databaseConnectionChanged(bool success, const QString &message);
    void deviceListRefreshed();
    void searchResultsRefreshed();
    void statisticsRefreshed();
    void uiRefreshCompleted();
    void selectedDeviceChanged(int deviceId);
    void databaseModeChanged();
    void recentCollectionsChanged();
    void languageChanged(const QString &code);
    void imageFolderPathChanged();
    void importSourceChanged();
    void importIsRunningChanged();
    void importStatusTextChanged();
    void importReportTextChanged();
    void exportStateChanged();
    void exportCompleted(const QString &targetPath);
    void tagsChanged();
    void backupMappingsChanged();
    void backupProgress(int filesDone, int totalFiles, qint64 bytesCopied, qint64 totalBytes, const QString &currentFile);
    void backupReportChanged();
    void backupFinished(int copiedCount, int movedCount, int renamedCount, int conflictCount, int errorCount, qint64 totalBytesCopied, bool wasCancelled);
    void backupNotification(const QString &message, bool isError);
    void backupCsvExported(const QString &filePath);
    void updateBeforeBackupChanged();
    void catalogUpdateForBackupRunningChanged();
    void catalogUpdateForBackupStatusChanged();
    void catalogsForMappingPrepared(int mappingId, bool success, const QString &error);
    void runningBackupMappingIdChanged();
    void backupPreviewRunningChanged();
    void backupPreviewStatusChanged();
    void backupPreviewReady(int mappingId, bool success, bool cancelled);
    void deviceUpdateStateChanged();
    void deviceUpdateStatusChanged();
    void deviceUpdateReportsReady(QVariantList reports);
    void firstRunChanged();
    void deviceListChanged();
    // Another storage already carries the number just saved (STI-F5). The save
    // went through; this is a warning, not a refusal.
    void storageUserIdDuplicate();
    void checksumVerificationCompleted(QVariantMap result);
    void splitCompleted(bool success, const QString &error);
    // error is empty when the copy succeeded (SpecDeviceDuplicate.md)
    void duplicateCompleted(const QString &error);
    // mismatchCount < 0 means the verification failed with errorMessage
    void mimeVerificationFinished(int mismatchCount, const QString &reportPath, const QString &errorMessage);

private:
    // Memory-mode Explore load (EXP-F28 to EXP-F32, EXP-C22 to EXP-C24)
    void         runExploreLoad(int deviceId);
    QVariantMap  finishExploreOpen(int deviceId);
    bool    m_exploreLoadIsRunning  = false;
    bool    m_exploreStopRequested  = false;
    QMutex  m_exploreMutex;
    int     m_exploreLoadingId      = -1;
    int     m_explorePendingId      = -1;
    QString m_exploreStatusText;
    bool m_busyCursor = false;
    // Default window size (WIN-C1, SpecWindowGeometry.md): first start and reset.
    static constexpr int kDefaultWindowWidth  = 1280;
    static constexpr int kDefaultWindowHeight = 800;

    // The single naming rule for a collection, shared by the drawer header and the
    // Open menu's recent entries so the two cannot drift apart
    // (SpecCollectionIdentity.md CID-C5). Callers supply the values they hold;
    // the mode decides which ones are used.
    static QString collectionDisplayName(const QString &mode, const QString &path,
                                         const QString &hostName, const QString &dbName);

    QString m_connectionName = "defaultConnection";
    // Device active-status refresh policy (SpecDeviceActiveStatus.md).
    // Mutable: getDeviceList() is const but legitimately re-probes before reading.
    // The mount table as it was when the devices were last checked. Used only
    // to decide whether devices on network mounts need checking too
    // (SpecDeviceActiveStatus.md DAS-F5/DAS-C3). Mutable because
    // getDeviceList() is const and checks.
    mutable QString m_lastMountSignature;
    bool    m_firstRun = false;
    bool    m_searchIsRunning  = false;
    bool    m_searchIsPaused   = false;
    QString m_searchStatusText;
    bool    m_catalogIsCreating = false;
    QString m_catalogStatusText;
    Device *m_creatingDevice   = nullptr;
    QDateTime m_catalogCreateStartTime;
    DeviceUpdateManager    *m_deviceUpdateManager    = nullptr;
    CatalogProgressManager *m_catalogProgressManager = nullptr;
    CollectionImporter     *m_importer               = nullptr;
    bool    m_importIsRunning  = false;
    QString m_importStatusText;
    QString m_importReportText;
    bool    m_exportIsRunning       = false;
    bool    m_exportCancelRequested = false;
    QString m_exportStatusText;
    bool    exportIsBlocked() const;
    int     countBackupLinks(int deviceId, bool hideArchived) const;
    QString subDevicesRefusal(int deviceId) const;      // Delete refused (DAR-F30)
    bool    mappingUsesArchivedDevice(int mappingId) const;
    QSet<int> archivedCatalogIds() const;
    // Runs the MIME job on dev (Memory mode: loads the file list first, saves
    // the .idx after), then calls onDone(mismatchCount, reportPath, error)
    void    runMimeVerification(Device *dev,
                                std::function<void(int, const QString &, const QString &)> onDone);
    // Runs split after a repaint, under the busy cursor; emits splitCompleted
    void    startSplit(std::function<bool()> split);
    void    setExportStatus(const QString &text);
    void    finishExport(const QString &status, const QString &reason = QString());
    DeviceListModel        *m_importSourceDeviceModel = nullptr;
    DeviceListModel        *m_allDevicesModel = nullptr;
    void saveDeviceActiveFilter(bool activeOnly, bool inactiveOnly);
    void applyDeviceActiveFilter();
    QFont                   m_systemFont;   // OS font captured at startup: base of the text-size setting (TYP-F1)

    void setupDeviceUpdateManager();
    void onCatalogCreationCompleted(const QList<qint64> &results);
    void onCatalogCreationError(const QString &error);
    void onCatalogCreationCancelled();

    // Backup helpers
    // Runs the preview compare via core (CatalogDifferenceEngine::compareForBackup) with
    // cooperative yielding + m_previewStopRequested so the UI stays responsive and can be
    // cancelled (BKP-F16/BKP-C8); populates the model + m_lastPreviewSummary, then emits
    // backupPreviewReady.
    void runPreviewCompare(int mappingId);
    void executeBackupJob(int mappingId);
    void setRunningBackupMappingId(int mappingId);
    void startNextListedBackup();
    void onBackupProgressInternal(int filesDone, int totalFiles, qint64 bytesCopied, qint64 totalBytes, const QString &currentFile);
    void onBackupFinishedInternal(const BackupReport &report);

    BackupJobStoppable     *m_backupJob             = nullptr;
    QThread                *m_backupThread          = nullptr;
    bool                    m_backupIsArchive        = false;
    // Skip-mode conflicts of the running link: left over, never passed to the job (BKP-F48)
    int                     m_backupSkippedConflicts = 0;
    // Results links whose first run ended clean with delete when done: deleted once the
    // run or the listed-links sequence ends (BKP-F48)
    QList<int>              m_resultsLinksToDelete;
    void                    deleteFinishedResultsLinks();
    QSet<int>               m_resultsAutoDeleteIds;     // links created with delete when done, until their first run (BKP-F48)
    bool                    m_backupAutoDelete = false; // the running link is on its first run with delete when done
    QElapsedTimer           m_backupTimer;
    Device                  m_backupSourceDevice;
    Device                  m_backupTargetDevice;
    int                     m_runningBackupMappingId = -1;
    // Links still waiting in a "Run listed links" sequence (SpecBackup.md BKP-C10).
    QList<int>              m_pendingBackupMappings;
    QList<BackupPreviewRow> m_lastPreviewRows;
    bool                    m_exportAfterPreview = false;
    void                    beginBackupPreview(int mappingId);
    QList<BackupPreviewRow> m_lastReportRows;          // BKP-F29, session only (BKP-C15)
    int                     m_lastReportFlaggedCount = 0; // trailing conflict + error rows
    QString                 m_lastReportSummary;
    void                    clearBackupReport();

    // Async, cancellable preview state (BKP-F16/BKP-C8)
    bool        m_backupPreviewRunning        = false;
    bool        m_previewStopRequested        = false;
    QString     m_backupPreviewStatusText;
    QVariantMap m_lastPreviewSummary;
    int         m_previewAfterUpdateMappingId = -1;  // preview waiting on the pre-preview catalog update

    // Post-backup catalog re-scan queue (refreshes the card's totals/diff). Backup
    // re-scans the target; Archive re-scans source (files moved out) AND target.
    QList<int>              m_postBackupUpdateQueue;
    void                    runNextPostBackupUpdate();

    // Catalog-update-before-backup state
    enum class BackupCatalogUpdatePhase { None, UpdatingSource, UpdatingTarget };
    BackupCatalogUpdatePhase m_backupCatalogUpdatePhase       = BackupCatalogUpdatePhase::None;
    int                      m_pendingCatalogUpdateMappingId  = -1;
    int                      m_pendingBackupAfterUpdate       = -1;
    Device                   m_pendingCatalogUpdateSourceDevice;
    Device                   m_pendingCatalogUpdateTargetDevice;
    bool                     m_catalogUpdateForBackupRunning  = false;
    QString                  m_catalogUpdateForBackupStatusText;
    void setupCatalogUpdateForBackupConnections();
    void onCatalogUpdateForBackupStep();

    // Devices page state
    bool    m_deviceUpdateIsRunning  = false;
    QString m_deviceUpdateStatusText;

    // Operation queue (SpecOperationQueue.md). One entry per requested catalog
    // create or device update; they run strictly one at a time, in order.
    // A create's device and catalog rows already exist in the database by the
    // time it is queued, so an entry only needs the device id.
    struct QueuedOperation {
        int     deviceId = 0;
        bool    isCreate = false;
        QString deviceName;
        // A path-root replacement is an update entry (SpecOperationQueue.md,
        // note on OPQ-C2), distinguished only by what the entry runs and by
        // carrying the two paths the replacement needs.
        bool    isReplaceRoot = false;
        QString previousPath;
        QString newPath;
    };
    QList<QueuedOperation> m_pendingDeviceUpdates;
    QueuedOperation        m_runningOperation;
    bool                   m_hasRunningOperation = false;
    void enqueueOperation(int deviceId, bool isCreate, const QString &deviceName);
    void enqueueReplaceRoot(int deviceId, const QString &deviceName,
                            const QString &previousPath, const QString &newPath);
    bool isDeviceQueuedOrRunning(int deviceId) const;
    void emitQueueChanged();
    // Releases the entry that just ended and hands over to the next one; called
    // from every completion, cancellation and error handler.
    void finishRunningOperation();
    // Starts the next entry once core has finished with the previous one.
    void scheduleNextOperation();
    bool    m_nextOperationScheduled = false;
    // How long to wait before starting the next entry. Must outlast core's own
    // deferred teardown of the operation that just ended — DeviceUpdateManager
    // arms cleanupOperation() 10 ms after completion — and the wait is invisible
    // next to operations that run for minutes.
    static constexpr int operationChainDelayMs = 150;
    // Entries started since the queue was last empty; with the entries still
    // waiting it gives the "catalog N of M" batch context, which stays right
    // when the queue grows mid-drain.
    int     m_operationsStarted      = 0;
    int     m_currentUpdateDeviceId  = 0;
    bool    m_isBatchUpdate          = false;
    // Reports of the operations finished since the queue was last empty, in run
    // order. Shown together once nothing is waiting (OPQ-F10).
    QVariantList m_finishedReports;
    void showFinishedReports();
    void setupDeviceUpdateManagerForDevices();
    void onDevicePageUpdateCompleted(const QList<qint64> &results);
    void startNextDeviceUpdate();
    QVariantMap buildUpdateReport(int deviceId, const QList<qint64> &results);
    QVariantMap buildBatchUpdateReport(const QList<qint64> &results);
    int         createSearchResultsCatalog(const QString &timestamp, QString *catalogNameOut);
    bool        isResultsCopyMapping(int mappingId) const;

    ExploreFilesModel *m_exploreFilesModel = nullptr;
    FilesView         *m_exploreSortModel  = nullptr;
    DeviceTableModel      *m_deviceTableModel     = nullptr;
    QSortFilterProxyModel *m_deviceTableSortModel = nullptr;
    BackupPreviewModel *m_backupPreviewModel = nullptr;
    FilesView         *m_searchSortModel   = nullptr;
    QList<int>         batchResultRows() const;   // rows of searchObject (SRS-F13)

    // Files gone from disk, or folders, leave the given catalogs (SRS-F17, EXP-F37)
    void removeFilesFromCatalogs(const QHash<int, QStringList> &pathsByCatalog, bool folders = false);
    void removeResultsFromCatalogs(const QList<int> &rows, const QSet<QString> &gonePaths);
    void removeMovedFilesFromCatalogs(const BackupReport &report);
    // Move files: results catalog device -> file path -> original catalogs. In memory only.
    QHash<int, QHash<QString, QList<int>>> m_movedResultsOrigins;
    // Lines whose file is gone leave the results on screen (SRS-F31). isGone(path, catalog ID)
    void removeSearchResultLines(const std::function<bool(const QString &, int)> &isGone);
    void removeSearchResultLines(const QList<int> &rows);
    int             m_searchRun = 0;            // counts the searches run
    QHash<int, int> m_movedResultsSearchRun;    // results catalog device -> search it came from

    // Size of the drawer's Open > recent list (SpecCollectionOpen.md OPN-F7).
    // Main.qml holds one menu action per slot, so it must match this.
    static constexpr int maxRecentCollections = 10;
    void saveToRecentCollections(const QString &mode, const QString &path,
                                 const QString &displayName,
                                 const QString &hostName = QString(),
                                 const QString &dbName   = QString(),
                                 int port = 3306,
                                 const QString &userName = QString(),
                                 const QString &password = QString());
};

#endif // APPMANAGER_H
