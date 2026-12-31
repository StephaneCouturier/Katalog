#include "appmanager.h"
#include "core/catalog.h"
#include "core/language.h"
#include "core/database.h"
#include <QDir>
#include "core/databasemanager.h"
#include "core/device.h"
#include "core/catalogjobstoppable.h"
#include "core/filechecksum.h"
#include "core/filemetadata.h"
#include "core/searchjobstoppable.h"
#include "core/statusbarmessagebuilder.h"
#include "core/catalog.h"
#include "core/backupjobstoppable.h"
#include "core/backupprofilegenerator.h"
#include "core/directoryreplicator.h"
#include "core/storage.h"
#include "core/foldertreeloader.h"
#include <QThread>
#include <QJsonDocument>
#include <QJsonObject>
#include "version.h"
#include <QGuiApplication>
#include <QScreen>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QTimer>
#include <QVersionNumber>
#include <QSysInfo>
#include <QLocale>
#include <kcoreaddons_version.h>
#include <QProcess>
#include <QProcessEnvironment>
#ifdef Q_OS_UNIX
#include <unistd.h>
#endif
#include <numeric>

namespace {

// How long the start of a scan is held back so the activity panel reaches the
// screen first (OPQ-F11). The scan runs on the GUI thread — CatalogJobStoppable
// pumps the event loop by hand — so once it starts, nothing is painted until it
// yields. A zero-delay timer is not enough: it can fire before the window's
// pending update request is turned into a swapped frame, which leaves the panel
// logically visible but never drawn. 50 ms is about three frames at 60 Hz, and
// is imperceptible at the start of an operation that is about to do real work.
constexpr int kStartDeferralMs = 50;
// Stored device_mapping.mapping_type of a Results Copy link, not translated (BKP-F32)
const QString kResultsCopyType = QStringLiteral("ResultsCopy");
// Stored type of a Results Archive link, not translated (BKP-F46)
const QString kResultsArchiveType = QStringLiteral("ResultsArchive");
// A link whose source is a search-results catalog: Results Backup or Results Archive.
// Its source path is empty, files keep their full hierarchy (BKP-F33..F36, F46).
static bool isResultsLinkType(const QString &type)
{
    return type == kResultsCopyType || type == kResultsArchiveType;
}
// A link that moves files out of its source (BKP-F6, BKP-F46)
static bool isArchiveLinkType(const QString &type)
{
    return type == QLatin1String("Archive") || type == kResultsArchiveType;
}

// Settings key of the applications used by "Open with" (SRS-F22)
const QString kOpenWithApplicationsKey = QStringLiteral("Search/OpenWithApplications");

bool isFlatpak()
{
    return qEnvironmentVariableIsSet("FLATPAK_ID") || QFile::exists(QStringLiteral("/.flatpak-info"));
}

// Whether the user granted this Flatpak the right to start host applications (SRS-C9).
bool flatpakCanStartHostApplications()
{
    QFile info(QStringLiteral("/.flatpak-info"));
    if (!info.open(QIODevice::ReadOnly | QIODevice::Text))
        return false;
    bool inSessionBusPolicy = false;
    const QStringList lines = QString::fromUtf8(info.readAll()).split(QLatin1Char('\n'));
    for (const QString &line : lines) {
        if (line.startsWith(QLatin1Char('[')))
            inSessionBusPolicy = line.trimmed() == QLatin1String("[Session Bus Policy]");
        else if (inSessionBusPolicy && (line.trimmed() == QLatin1String("org.freedesktop.Flatpak=talk")
                                        || line.trimmed() == QLatin1String("org.freedesktop.Flatpak=own")))
            return true;
    }
    return false;
}

// Environment for a started application. The AppImage launcher points several variables
// at its bundled libraries and plugins; another application must not load those (SRS-C9).
QProcessEnvironment externalApplicationEnvironment()
{
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    const QString appDir = env.value(QStringLiteral("APPDIR"));
    if (appDir.isEmpty() || !env.contains(QStringLiteral("APPIMAGE")))
        return env;
    const QStringList pathVariables{"PATH", "LD_LIBRARY_PATH", "QT_PLUGIN_PATH",
                                    "QML2_IMPORT_PATH", "QML_IMPORT_PATH", "XDG_DATA_DIRS"};
    for (const QString &name : pathVariables) {
        QStringList kept;
        const QStringList entries = env.value(name).split(QLatin1Char(':'), Qt::SkipEmptyParts);
        for (const QString &entry : entries) {
            if (entry != appDir && !entry.startsWith(appDir + QLatin1Char('/')))
                kept << entry;
        }
        if (kept.isEmpty())
            env.remove(name);
        else
            env.insert(name, kept.join(QLatin1Char(':')));
    }
    if (env.value(QStringLiteral("QT_QPA_PLATFORMTHEME")) == QLatin1String("xdgdesktopportal"))
        env.remove(QStringLiteral("QT_QPA_PLATFORMTHEME"));
    return env;
}

// Whether the system accepts a command line of this size, so a list is never cut (SRS-C9).
bool commandLineFits(const QString &program, const QStringList &arguments, const QProcessEnvironment &env)
{
#ifdef Q_OS_WIN
    Q_UNUSED(env)
    qint64 size = program.size() + 3;
    for (const QString &argument : arguments)
        size += argument.size() + 3;              // quotes and separator
    return size < 32000;                          // CreateProcess allows 32767 characters
#else
    const qint64 perItem = 1 + qint64(sizeof(char *));
    qint64 size = 2 * program.toLocal8Bit().size() + 2 * perItem;
    for (const QString &argument : arguments)
        size += argument.toLocal8Bit().size() + perItem;
    const QStringList variables = env.toStringList();
    for (const QString &variable : variables)
        size += variable.toLocal8Bit().size() + perItem;
    const long limit = sysconf(_SC_ARG_MAX);
    return size < (limit > 0 ? qint64(limit) : 131072) - 4096;
#endif
}

// Render a stored search phrase or exclude string for a single-line display.
// Terms are stored joined with '\n'; each is quoted separately and the quoted
// terms are joined with ", ", so nothing but punctuation is added and the
// result never contains a newline. See SpecSearchList.md (SRL-F11, SRL-C9).
QString quoteSearchTerms(const QString &stored)
{
    const QStringList terms = stored.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    QStringList quoted;
    quoted.reserve(terms.size());
    for (const QString &term : terms) {
        const QString trimmed = term.trimmed();
        if (!trimmed.isEmpty())
            quoted << QLatin1Char('"') + trimmed + QLatin1Char('"');
    }
    return quoted.join(QLatin1String(", "));
}

} // namespace

AppManager::AppManager(QObject *parent) : QObject(parent)
{
    // Created before the QML engine loads, so this is still the OS font.
    m_systemFont = QGuiApplication::font();
    m_importSourceDeviceModel = new DeviceListModel(this);
    m_importSourceDeviceModel->setIncludeCollectionRoot(true);
    m_allDevicesModel = new DeviceListModel(this);
}
//----------------------------------------------------------------------
void AppManager::initiateApp()
{
    currentVersion  = KATALOG_VERSION_STRING;
    releaseDate     = KATALOG_RELEASE_DATE;

    //Define Setting file path and name: pre-release builds keep their own file,
    //portable file beside the executable first (shared with the command line)
    collection->settingsFilePath = Collection::resolveSettingsFilePath(currentVersion);
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);

    // Read database mode and path so collection->folder can be derived correctly.
    // Database::initialize() reads these same keys again inside startDatabase(),
    // but we need folder set before any core code uses it.
    collection->databaseMode     = settings.value("Settings/databaseMode").toString();
    collection->databaseFilePath = settings.value("Settings/DatabaseFilePath").toString();
    if (collection->databaseMode.isEmpty())
        collection->databaseMode = "File";

    if (collection->databaseMode == "Memory") {
        collection->folder = settings.value("LastCollectionFolder").toString();
    } else if (collection->databaseMode == "File") {
        if (!collection->databaseFilePath.isEmpty())
            collection->folder = QFileInfo(collection->databaseFilePath).absolutePath();
    }

    m_firstRun = !QFile(collection->settingsFilePath).exists()
              || (collection->databaseMode == "Memory" && collection->folder.isEmpty())
              || (collection->databaseMode == "File"   && collection->databaseFilePath.isEmpty());

    selectedDevice->ID = settings.value("Selection/SelectedDeviceID", 1).toInt();
    if (selectedDevice->ID == 0) selectedDevice->type = "All";
    selectedDevice->loadDevice(m_connectionName);

    //Check for new version
    checkVersionChoice = settings.value("Settings/CheckVersion", true).toBool();
    if ( checkVersionChoice == true)
        checkVersion();

    m_fileSortCaseSensitive = settings.value("Settings/FileCaseSensitiveSort", false).toBool();

    //qDebug()<<"initiated App.";
}
//----------------------------------------------------------------------
void AppManager::setSearchObject(SearchSync *search)
{
    searchObject = search;
    search->setDatabaseConnection(m_connectionName);
    connect(search, &Search::searchProgress, this, &AppManager::onSearchProgress);

    m_searchSortModel = new FilesView(this);
    m_searchSortModel->setSourceModel(search);
    connect(m_searchSortModel, &FilesView::tickedChanged, this, &AppManager::searchTickedChanged);

    m_exploreFilesModel = new ExploreFilesModel(this);
    m_exploreSortModel  = new FilesView(this);
    m_exploreSortModel->setSourceModel(m_exploreFilesModel);

    m_backupPreviewModel = new BackupPreviewModel(this);

    // Devices page Table display mode. The proxy sorts on the model's SortRole,
    // which carries the still-typed value, so counts and sizes sort numerically
    // (SpecDevicesPage DVP-F2).
    m_deviceTableModel     = new DeviceTableModel(this);
    m_deviceTableSortModel = new QSortFilterProxyModel(this);
    m_deviceTableSortModel->setSourceModel(m_deviceTableModel);
    m_deviceTableSortModel->setSortRole(DeviceTableModel::SortRole);
    m_deviceTableSortModel->setSortCaseSensitivity(Qt::CaseInsensitive);

    m_searchSortModel->setCaseSensitive(m_fileSortCaseSensitive);
    m_exploreSortModel->setCaseSensitive(m_fileSortCaseSensitive);

    // Restore saved sort state so data is sorted correctly when it first arrives
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    int searchCol   = settings.value("Search/lastSearchSortSection", -1).toInt();
    int searchOrder = settings.value("Search/lastSearchSortOrder",    0).toInt();
    if (searchCol >= 0)
        m_searchSortModel->sort(searchCol, searchOrder);
    int exploreCol   = settings.value("Explore/lastExploreSortSection", -1).toInt();
    int exploreOrder = settings.value("Explore/lastExploreSortOrder",    0).toInt();
    // An index naming a column Explore never shows (e.g. 4, the folders-first
    // key of beta1/beta2) falls back to the default order (SpecExplore EXP-C15).
    static const QList<int> exploreNeverShown = {3, 4, 5, 7, 13, 14, 15};
    if (exploreCol >= 0 && exploreCol <= 20 && !exploreNeverShown.contains(exploreCol))
        m_exploreSortModel->sort(exploreCol, exploreOrder);
}
//----------------------------------------------------------------------
void AppManager::onSearchProgress(int filesProcessed)
{
    if (!searchObject) return;

    StatusBarMessageBuilder builder;
    builder.setOperation(tr("Search"));

    if (filesProcessed == -1) {
        // Search stopped/cancelled
        builder.setStatus(tr("Stopped"));
        if (!searchObject->currentCatalogName.isEmpty())
            builder.setDeviceContext(searchObject->currentCatalogIndex, searchObject->totalCatalogs, searchObject->currentCatalogName);
        if (searchObject->totalFilesProcessed > 0)
            builder.setProcess(tr("Evaluated"), searchObject->totalFilesProcessed);
        if (searchObject->fileNames.size() > 0)
            builder.setResult((searchObject->searchOnFolderCriteria && searchObject->showFoldersOnly) ? tr("Folders found") : tr("Files found"), searchObject->fileNames.size());
    } else if (filesProcessed == -4) {
        // Loading progress tick (Memory mode CSV loading)
        builder.setStatus(tr("In Progress"));
        SearchJobStoppable *sjs = dynamic_cast<SearchJobStoppable*>(searchObject);
        if (sjs) {
            if (searchObject->totalCatalogs > 0)
                builder.setDeviceContext(searchObject->currentCatalogIndex, searchObject->totalCatalogs, searchObject->currentCatalogName);
            builder.setProcess(sjs->currentOperationVerb, sjs->currentCatalogFilesLoaded, sjs->currentCatalogTotalFiles);
        }
    } else if (filesProcessed < 0) {
        // -2 (loading started) and -3 (loading finished)
        builder.setStatus(tr("In Progress"));
        if (searchObject->totalCatalogs > 0)
            builder.setDeviceContext(searchObject->currentCatalogIndex, searchObject->totalCatalogs, searchObject->currentCatalogName);
        if (searchObject->fileNames.size() > 0)
            builder.setResult((searchObject->searchOnFolderCriteria && searchObject->showFoldersOnly) ? tr("Folders found") : tr("Files found"), searchObject->fileNames.size());
    } else {
        // Regular progress (filesProcessed >= 0)
        builder.setStatus(tr("In Progress"));
        if (searchObject->searchInCatalogsChecked && searchObject->totalCatalogs > 0)
            builder.setDeviceContext(searchObject->currentCatalogIndex, searchObject->totalCatalogs, searchObject->currentCatalogName);
        builder.setProcess(tr("Evaluated"), filesProcessed, searchObject->estimatedTotalFiles);
        if (searchObject->fileNames.size() > 0)
            builder.setResult((searchObject->searchOnFolderCriteria && searchObject->showFoldersOnly) ? tr("Folders found") : tr("Files found"), searchObject->fileNames.size());
    }

    m_searchStatusText = builder.build();
    emit searchStatusTextChanged();
    QCoreApplication::processEvents();
}
//----------------------------------------------------------------------
void AppManager::stopSearch()
{
    if (searchObject) searchObject->stopSearch();
}
//----------------------------------------------------------------------
void AppManager::pauseSearch()
{
    if (searchObject) {
        searchObject->pauseSearch();
        m_searchIsPaused = true;
        emit searchStateChanged();
    }
}
//----------------------------------------------------------------------
void AppManager::resumeSearch()
{
    if (searchObject) {
        searchObject->resumeSearch();
        m_searchIsPaused = false;
        emit searchStateChanged();
    }
}
//----------------------------------------------------------------------
void AppManager::executeSearch()
{
    if (!searchObject) {
        qWarning() << "AppManager::executeSearch: Search object not set";
        return;
    }

    if (!selectedDevice) {
        qWarning() << "AppManager::executeSearch: No device selected";
        return;
    }

    // A catalog update or creation is a blocking call on this same thread that
    // keeps the UI alive by pumping the event loop, so a search can be requested
    // while one runs. Running it here would nest inside that job's call stack and
    // share its database connection. The UI also refuses this (Main.qml
    // runSearch), but the guard belongs where the damage would be done.
    if (m_deviceUpdateIsRunning || m_catalogIsCreating || m_exploreLoadIsRunning
        || (m_deviceUpdateManager && m_deviceUpdateManager->operationRunning())) {
        qWarning() << "AppManager::executeSearch: refused, a catalog operation is running";
        return;
    }

    // Memory mode requires CSV loading during search
    searchObject->setMemoryModeEnabled(collection->databaseMode == "Memory");

    // Capture device path at search time so Results page shows the right device
    searchObject->devicePath = Device::getDevicePath(selectedDevice->ID, m_connectionName);

    // Record the device the search is about to run against. K2 does this in
    // saveSearchCriteria (mainwindow_tab_search_pr.cpp:288-314); K3 never did, so
    // the field kept whatever a previous history restore had left in it and every
    // entry was saved against the same stale device (SpecSelection.md SEL-F1).
    // 0 is the "All devices" convention, as in K2.
    searchObject->selectedDeviceIDList.clear();
    if (searchObject->searchInCatalogsChecked)
        searchObject->selectedDeviceIDList.append(
            (selectedDevice->type == QLatin1String("All")) ? 0 : selectedDevice->ID);
    else
        searchObject->selectedDeviceIDList.append(0);

    // Give the search the two devices chosen in "Between" and "And": it reads
    // these objects, not the IDs, which only serve the history. K2 does this in
    // saveSearchCriteria (mainwindow_tab_search_pr.cpp:273-283) (SDF-F1).
    // The type is cleared because these objects are reused: with no device chosen
    // (ID 0) nothing is loaded, and the previous search's device would remain.
    searchObject->diffDevice1->ID = searchObject->differencesDeviceID1;
    searchObject->diffDevice2->ID = searchObject->differencesDeviceID2;
    searchObject->diffDevice1->type.clear();
    searchObject->diffDevice2->type.clear();

    // Save criteria to history table before search (mirrors SearchManager::startSearchJobStoppable)
    searchObject->saveSearchHistoryToTable(m_connectionName);

    m_searchIsRunning = true;
    ++m_searchRun;
    m_searchStatusText = StatusBarMessageBuilder().setOperation(tr("Search")).setStatus(tr("In Progress")).build();
    emit searchStateChanged();
    emit searchStatusTextChanged();

    // Execute search (synchronous — onSearchProgress() fires via direct connection during this call)
    searchObject->searchFiles(selectedDevice);

    m_searchIsRunning = false;
    m_searchIsPaused  = false;
    emit searchStateChanged();

    // Build completion message
    {
        StatusBarMessageBuilder builder;
        builder.setOperation(tr("Search")).setStatus(tr("Completed"));
        if (searchObject->totalCatalogs > 0 && !searchObject->currentCatalogName.isEmpty())
            builder.setDeviceContext(searchObject->currentCatalogIndex, searchObject->totalCatalogs, searchObject->currentCatalogName);
        if (searchObject->totalFilesProcessed > 0)
            builder.setProcess(tr("Evaluated"), searchObject->totalFilesProcessed);
        QString resultTitle = (searchObject->searchOnFolderCriteria && searchObject->showFoldersOnly) ? tr("Folders found") : tr("Files found");
        builder.setResult(resultTitle, searchObject->fileNames.size());
        m_searchStatusText = builder.build();
        // Deliberately not cleared on a timer here. The activity panel owns how
        // long a completed message stays up, under its own single constant; a
        // second five-second timer would race it on the same message (OPQ-C14).
        emit searchStatusTextChanged();
    }

    // New results: drop any filter left from the previous search, or it would
    // silently hide rows of this one (SRF-F7), and republish the catalog list
    // the footer offers.
    if (m_searchSortModel)
        m_searchSortModel->clearFilters();
    emit searchFiltersChanged();
    emit searchCatalogsFoundChanged();

    // Persist history to CSV file (no-op for File/Hosted modes — guarded inside the method)
    collection->saveSearchHistoryTableToFile();

}
//----------------------------------------------------------------------
QString AppManager::getSearchNameFilter() const
{
    return m_searchSortModel ? m_searchSortModel->nameFilter() : QString();
}
//----------------------------------------------------------------------
void AppManager::setSearchNameFilter(const QString &text)
{
    if (!m_searchSortModel || m_searchSortModel->nameFilter() == text)
        return;
    m_searchSortModel->setNameFilter(text);
    emit searchFiltersChanged();
}
//----------------------------------------------------------------------
QVariantList AppManager::getSearchCatalogFilters() const
{
    QVariantList result;
    if (!m_searchSortModel)
        return result;
    // The ticked catalogs: every listed one the user has not unticked (SRF-F5).
    const QList<int> hidden = m_searchSortModel->hiddenCatalogs();
    const QVariantList found = getSearchCatalogsFound();
    for (const QVariant &entry : found) {
        const int id = entry.toMap().value(QStringLiteral("catalogId")).toInt();
        if (!hidden.contains(id))
            result.append(id);
    }
    return result;
}
//----------------------------------------------------------------------
void AppManager::toggleSearchCatalogFilter(int catalogId)
{
    if (!m_searchSortModel)
        return;
    m_searchSortModel->toggleCatalogHidden(catalogId);
    emit searchFiltersChanged();
}
//----------------------------------------------------------------------
// Ticks every catalog: the default state, and the starting point for unticking
// a few - "everything except these" (SRF-F11).
void AppManager::selectAllSearchCatalogFilters()
{
    if (!m_searchSortModel)
        return;
    m_searchSortModel->setHiddenCatalogs({});
    emit searchFiltersChanged();
}
//----------------------------------------------------------------------
// Unticks every catalog, so no row is shown until one is ticked again - the
// starting point for "only these" (SRF-F11).
void AppManager::clearSearchCatalogFilters()
{
    if (!m_searchSortModel)
        return;
    QList<int> all;
    const QVariantList found = getSearchCatalogsFound();
    for (const QVariant &entry : found)
        all.append(entry.toMap().value(QStringLiteral("catalogId")).toInt());
    m_searchSortModel->setHiddenCatalogs(all);
    emit searchFiltersChanged();
}
//----------------------------------------------------------------------
// The catalogs the current results actually come from, each once, in the order
// they first appear. Read straight off the results already in memory - K2 builds
// the same list in Search::processResults (core/search.cpp:475-508), but this
// needs no core change and no query (SRF-C2).
QVariantList AppManager::getSearchCatalogsFound() const
{
    QVariantList result;
    if (!searchObject)
        return result;

    QSet<int> seen;
    for (int i = 0; i < searchObject->fileCatalogIDs.size() && i < searchObject->fileCatalogs.size(); ++i) {
        const int id = searchObject->fileCatalogIDs.at(i);
        if (seen.contains(id))
            continue;
        seen.insert(id);
        QVariantMap entry;
        entry[QStringLiteral("catalogId")] = id;
        entry[QStringLiteral("name")]      = searchObject->fileCatalogs.at(i);
        result.append(entry);
    }
    return result;
}
//----------------------------------------------------------------------
// Also add a method to get current database info for display:
QString AppManager::getCurrentDatabaseInfo() const
{
    QFileInfo dbInfo(collection->databaseFilePath);
    if (dbInfo.exists()) {
        return QString("Database: %1 (%2)")
        .arg(dbInfo.fileName())
            .arg(QLocale().formattedDataSize(dbInfo.size()));
    } else {
        return "Database: Not found";
    }
}
//----------------------------------------------------------------------
void AppManager::checkVersion()
{
    // Port of K2's MainWindow::checkVersion() (SpecVersionCheck.md). Skipped on
    // first run (VCK-F6) and inside Flatpak, whose updates come from Flathub (VCK-F5).
    if (m_firstRun)
        return;
    if (qEnvironmentVariableIsSet("FLATPAK_ID") || QFile::exists(QStringLiteral("/.flatpak-info")))
        return;

    // GitHub redirects this address to .../releases/tag/v<latest version>.
    // Asynchronous: startup and first paint never wait for the reply (VCK-C1).
    QNetworkRequest request(QUrl(QStringLiteral("https://github.com/StephaneCouturier/Katalog/releases/latest")));
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::NoLessSafeRedirectPolicy);
    auto *manager = new QNetworkAccessManager(this);
    QNetworkReply *reply = manager->get(request);

    connect(reply, &QNetworkReply::finished, this, [this, manager, reply]() {
        reply->deleteLater();
        manager->deleteLater();
        if (reply->error() != QNetworkReply::NoError)
            return;   // silent, as in K2 (VCK-F4)

        // Read the version from the address the redirect ended on.
        const QString tagMarker = QStringLiteral("/releases/tag/v");
        const QString finalUrl = reply->url().toString();
        const int pos = finalUrl.indexOf(tagMarker);
        if (pos < 0)
            return;
        const QString latestVersion = finalUrl.mid(pos + tagMarker.size());
        const QVersionNumber latest = QVersionNumber::fromString(latestVersion);
        const QVersionNumber current = QVersionNumber::fromString(currentVersion);
        if (latest.isNull())
            return;

        // A pre-release is older than the final release with the same number (VCK-F3).
        const bool currentIsPreRelease = currentVersion.contains(QLatin1String("beta"), Qt::CaseInsensitive)
                                      || currentVersion.contains(QLatin1String("alpha"), Qt::CaseInsensitive);
        const bool newer = latest > current || (latest == current && currentIsPreRelease);
        if (!newer)
            return;

        emit newVersionAvailable(currentVersion, latestVersion,
                                 QStringLiteral("https://github.com/StephaneCouturier/Katalog/releases/tag/v") + latestVersion);
    });
}
//----------------------------------------------------------------------
//Database management --------------------------------------------------
QString AppManager::startDatabase()
{
    const QString conn = m_connectionName;

    QSqlError err = DatabaseManager::connect(conn, collection);
    if (err.type() != QSqlError::NoError) {
        qWarning() << "startDatabase failed:" << err.text();
        return "startDatabase: " + err.text();
    }

    QSqlError migErr = DatabaseManager::runMigrations(conn, collection);
    if (migErr.type() != QSqlError::NoError)
        qWarning() << "startDatabase: migrations failed (non-fatal):" << migErr.text();

    // Before the device list, whose cards look their pictures up in this folder.
    collection->loadImageFolderPath();
    emit imageFolderPathChanged();
    collection->insertPhysicalStorageGroup();
    initializeDeviceListModel();
    selectedDevice->loadDevice(conn);
    emit databaseModeChanged();
    emit recentCollectionsChanged();
    qInfo() << "Katalog" << currentVersion << "– database ready:" << collection->databaseMode;
    return "startDatabase: No Error";
}
//----------------------------------------------------------------------
void AppManager::initializeDeviceListModel()
{
    if (deviceListModel) {
        delete deviceListModel;
    }
    // Recompute each device's active state from the filesystem (drive mounted?) before
    // loading the list — the stored device_active is stale when opening a collection
    // (it reflects connectivity at the time it was last saved, possibly on another machine).
    collection->updateAllDeviceActive();
    // Seed the mount table so the activation that follows startup does not treat
    // it as changed and check network mounts for nothing.
    m_lastMountSignature = collection->mountSignature();
    deviceListModel = new DeviceListModel(this);
    deviceListModel->loadFromConnection(m_connectionName);
    applyDeviceActiveFilter();
    deviceListModel->setHideCatalogs(getHideCatalogs());
    deviceListModel->setShowArchived(getShowArchived());
    m_allDevicesModel->loadFromConnection(m_connectionName);
    m_deviceExpandLevel = -1; // reset to fully expanded on new connection

    if (!m_deviceFilterModel) {
        m_deviceFilterModel = new QSortFilterProxyModel(this);
        m_deviceFilterModel->setFilterRole(DeviceListModel::NameRole);
        m_deviceFilterModel->setFilterCaseSensitivity(Qt::CaseInsensitive);
    }
    m_deviceFilterModel->setSourceModel(deviceListModel);

    //qDebug() << "DeviceListModel initialized with" << deviceListModel->rowCount() << "devices";
}
//----------------------------------------------------------------------
void AppManager::openDeviceFolder(int deviceId)
{
    Device device;
    device.ID = deviceId;
    device.loadDevice(m_connectionName);
    if (!device.path.isEmpty())
        QDesktopServices::openUrl(QUrl::fromLocalFile(device.path));
}
//----------------------------------------------------------------------
void AppManager::expandDevice(int deviceId)
{
    if (deviceListModel)
        deviceListModel->expandDevice(deviceId);
}
//----------------------------------------------------------------------
void AppManager::collapseDevice(int deviceId)
{
    if (deviceListModel)
        deviceListModel->collapseDevice(deviceId);
}
//----------------------------------------------------------------------
void AppManager::setDeviceFilter(const QString &text)
{
    if (m_deviceFilterModel)
        m_deviceFilterModel->setFilterFixedString(text);
}
//----------------------------------------------------------------------
void AppManager::expandDevices()
{
    if (!deviceListModel || !canExpandDevices()) return;

    if (m_deviceExpandLevel == -1) return;

    int maxDepth = Device::getMaxHierarchyDepth(m_connectionName);
    m_deviceExpandLevel++;
    if (m_deviceExpandLevel >= maxDepth)
        m_deviceExpandLevel = -1; // show all once past max

    deviceListModel->clearCollapsedUpToLevel(m_deviceExpandLevel);
    deviceListModel->setMaxLevel(m_deviceExpandLevel);
    emit deviceExpandLevelChanged();
}
//----------------------------------------------------------------------
void AppManager::collapseDevices()
{
    if (!deviceListModel || !canCollapseDevices()) return;

    if (m_deviceExpandLevel == -1) {
        int maxDepth = Device::getMaxHierarchyDepth(m_connectionName);
        m_deviceExpandLevel = qMax(0, maxDepth - 1);
    } else {
        m_deviceExpandLevel--;
    }

    deviceListModel->setMaxLevel(m_deviceExpandLevel);
    emit deviceExpandLevelChanged();
}
//----------------------------------------------------------------------
bool AppManager::getShowDeviceInfo() const
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    return settings.value("Selection/ShowDeviceInfo", true).toBool();
}
//----------------------------------------------------------------------
void AppManager::setShowDeviceInfo(bool value)
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    settings.setValue("Selection/ShowDeviceInfo", value);
    settings.sync();
    emit showDeviceInfoChanged();
}
//----------------------------------------------------------------------
bool AppManager::getShowActiveOnly() const
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    return settings.value("Selection/ShowActiveOnly", false).toBool();
}
//----------------------------------------------------------------------
void AppManager::setShowActiveOnly(bool value)
{
    saveDeviceActiveFilter(value, value ? false : getShowInactiveOnly());
}
//----------------------------------------------------------------------
bool AppManager::getShowInactiveOnly() const
{
    // Active only wins if a settings file holds both (SEL-F13)
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    return settings.value("Selection/ShowInactiveOnly", false).toBool() && !getShowActiveOnly();
}
//----------------------------------------------------------------------
void AppManager::setShowInactiveOnly(bool value)
{
    saveDeviceActiveFilter(value ? false : getShowActiveOnly(), value);
}
//----------------------------------------------------------------------
bool AppManager::getHideCatalogs() const
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    return settings.value("Selection/HideCatalogs", false).toBool();
}
//----------------------------------------------------------------------
void AppManager::setHideCatalogs(bool value)
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    settings.setValue("Selection/HideCatalogs", value);
    settings.sync();
    if (deviceListModel)
        deviceListModel->setHideCatalogs(value);
    emit hideCatalogsChanged();
}
//----------------------------------------------------------------------
bool AppManager::getShowArchived() const
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    return settings.value("Selection/ShowArchived", false).toBool();
}
//----------------------------------------------------------------------
void AppManager::setShowArchived(bool value)
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    settings.setValue("Selection/ShowArchived", value);
    settings.sync();
    if (deviceListModel)
        deviceListModel->setShowArchived(value);
    // The Devices page filters the list it already holds: no drive is probed (SEL-C16)
    emit showArchivedChanged();
}
//----------------------------------------------------------------------
void AppManager::saveDeviceActiveFilter(bool activeOnly, bool inactiveOnly)
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    settings.setValue("Selection/ShowActiveOnly", activeOnly);
    settings.setValue("Selection/ShowInactiveOnly", inactiveOnly);
    settings.sync();
    applyDeviceActiveFilter();
    emit deviceActiveFilterChanged();
}
//----------------------------------------------------------------------
void AppManager::applyDeviceActiveFilter()
{
    if (!deviceListModel)
        return;
    deviceListModel->setActiveFilter(
        getShowActiveOnly()     ? DeviceListModel::ActiveFilter::ActiveOnly
        : getShowInactiveOnly() ? DeviceListModel::ActiveFilter::InactiveOnly
                                : DeviceListModel::ActiveFilter::All);
}
//----------------------------------------------------------------------
bool AppManager::getSelectionIconOpensPicture() const
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    // Off by default: nothing on the card tells that its icon can be clicked.
    return settings.value("Settings/SelectionIconOpensPicture", false).toBool();
}
//----------------------------------------------------------------------
void AppManager::setSelectionIconOpensPicture(bool value)
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    settings.setValue("Settings/SelectionIconOpensPicture", value);
    settings.sync();
    emit selectionIconOpensPictureChanged();
}
//----------------------------------------------------------------------
bool AppManager::getSelectionShowPictures() const
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    // Off by default: the picture takes width from the device details.
    return settings.value("Settings/SelectionShowPictures", false).toBool();
}
//----------------------------------------------------------------------
void AppManager::setSelectionShowPictures(bool value)
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    settings.setValue("Settings/SelectionShowPictures", value);
    settings.sync();
    emit selectionShowPicturesChanged();
}
//----------------------------------------------------------------------
// The chosen picture, else <user Storage ID>.jpg (STI-C8), as the edit form
// shows it. Only a file that exists is returned, so a card without one keeps
// its layout (DVP-C29). No images folder set: no picture.
static QString existingStoragePicture(const Storage &storage, const QString &imageFolder)
{
    if (imageFolder.isEmpty())
        return QString();
    const QString fileName = !storage.picturePath.isEmpty()
        ? storage.picturePath
        : QString::number(storage.userID) + QStringLiteral(".jpg");
    const QString full = QDir(imageFolder).filePath(fileName);
    return QFileInfo(full).isFile() ? full : QString();
}
//----------------------------------------------------------------------
QString AppManager::storagePictureFile(int storageId) const
{
    Storage storage;
    storage.ID = storageId;
    storage.setConnectionName(m_connectionName);
    storage.loadStorage(m_connectionName);
    return existingStoragePicture(storage, collection->imageFolderPath);
}
//----------------------------------------------------------------------
bool AppManager::getRefreshDeviceStatusOnActivation() const
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    // Opt-in: nobody acquires a background filesystem probe they did not ask for.
    return settings.value("Settings/RefreshDeviceStatusOnActivation", false).toBool();
}
//----------------------------------------------------------------------
void AppManager::setRefreshDeviceStatusOnActivation(bool value)
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    settings.setValue("Settings/RefreshDeviceStatusOnActivation", value);
    settings.sync();
    emit refreshDeviceStatusOnActivationChanged();
}
//----------------------------------------------------------------------
bool AppManager::getAllowFileDeletion() const
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    // Off unless asked for: a user who never opens Settings cannot delete a file
    // from a context menu by accident. This gates availability only — the
    // confirmation dialogs still stand behind it. Stored application-wide, like
    // every other Application setting: settingsFilePath is a Collection member
    // but points at one file for the whole app, so the choice is made once.
    return settings.value("Settings/AllowFileDeletion", false).toBool();
}
//----------------------------------------------------------------------
void AppManager::setAllowFileDeletion(bool value)
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    settings.setValue("Settings/AllowFileDeletion", value);
    settings.sync();
    emit allowFileDeletionChanged();
}
//----------------------------------------------------------------------
int AppManager::getThemeId() const
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    // Same key, same numbering and the same fallback as K2
    // (mainwindow_setup.cpp:370-374), so a user who already chose a theme there
    // keeps it here without touching Settings again. Default is Katalog Colors.
    // 2 is K3-only: K2 knows 0 and 1, and coerces anything else back to 1.
    int themeId = settings.value("Settings/Theme", 1).toInt();
    if (themeId < 0 || themeId > 2)
        themeId = 1;
    return themeId;
}
//----------------------------------------------------------------------
void AppManager::setThemeId(int value)
{
    const int themeId = (value >= 0 && value <= 2) ? value : 1;
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    settings.setValue("Settings/Theme", themeId);
    settings.sync();
    emit themeIdChanged();
}
//----------------------------------------------------------------------
bool AppManager::getBiggerIconSize() const
{
    // K2 stores the checkbox's Qt check state - 2 for checked, 0 for unchecked -
    // and reads it back with toBool(), which is why writing a plain bool here
    // round-trips through K2 unharmed (THM-C8).
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    return settings.value("Settings/ThemeBiggerIconSize", false).toBool();
}
//----------------------------------------------------------------------
void AppManager::setBiggerIconSize(bool value)
{
    if (getBiggerIconSize() == value)
        return;
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    settings.setValue("Settings/ThemeBiggerIconSize", value);
    settings.sync();
    emit biggerIconSizeChanged();
}
//----------------------------------------------------------------------
void AppManager::refreshDeviceActiveOnActivation()
{
    if (!getRefreshDeviceStatusOnActivation())
        return;

    // Every time the window becomes active, re-check the folders of devices on
    // local mounts: a catalogued folder can be renamed or deleted without the
    // mount table changing at all, and that is the common case. The check is one
    // QDir::exists() per device and runs with no delay, so returning to Katalog
    // shows the truth immediately (DAS-F10).
    // Devices on network mounts are checked only when the mount table changed
    // (DAS-F5), because QDir::exists() on an unreachable share blocks this
    // thread. Network devices are a separate use case, not covered here.
    const bool mountsChanged = (collection->mountSignature() != m_lastMountSignature);
    const bool statusChanged = collection->updateAllDeviceActive(!mountsChanged);
    m_lastMountSignature = collection->mountSignature();

    // Rebuild the list only when something actually changed, so an ordinary
    // window switch does not throw away the user's scroll position (DAS-O4).
    if (statusChanged)
        reloadDeviceListModel();
}
//----------------------------------------------------------------------
bool AppManager::getShowSelectionPage() const
{
    // Mirrors K2's Selection/Filters panel show/hide (mainwindow_tab_filters.cpp).
    // K2 stores "go-next" when hidden and "go-previous" when shown; default = shown.
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    return settings.value("Settings/ShowHideFilters", "go-previous").toString() != "go-next";
}
//----------------------------------------------------------------------
void AppManager::setShowSelectionPage(bool value)
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    settings.setValue("Settings/ShowHideFilters", value ? "go-previous" : "go-next");
    settings.sync();
    emit showSelectionPageChanged();
}
//----------------------------------------------------------------------
bool AppManager::getDeviceFilterFromSelection() const
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    // On for a collection that has never stored a choice (SpecDevicesPage.md
    // DVP-F9). Applied here, as the fallback of the read, and never seeded by
    // writing the key: an untouched collection must stay distinguishable from
    // one the user deliberately set to off (DVP-C8).
    return settings.value("Devices/FilterFromSelection", true).toBool();
}
//----------------------------------------------------------------------
void AppManager::setDeviceFilterFromSelection(bool value)
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    settings.setValue("Devices/FilterFromSelection", value);
    settings.sync();
    emit deviceFilterFromSelectionChanged();
}
//----------------------------------------------------------------------
bool AppManager::getDeviceDisplayAsGallery() const
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    // K3's own key, false when absent: older collections open as before (DVP-C31).
    return settings.value("Devices/DisplayAsGallery", false).toBool();
}
//----------------------------------------------------------------------
void AppManager::setDeviceDisplayAsGallery(bool value)
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    settings.setValue("Devices/DisplayAsGallery", value);
    settings.sync();
    emit deviceDisplayAsGalleryChanged();
}
//----------------------------------------------------------------------
bool AppManager::getDeviceDisplayAsTable() const
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    // Cards is what a collection with no stored value opens in (DVP-C1).
    return settings.value("Devices/DisplayAsTable", false).toBool();
}
//----------------------------------------------------------------------
void AppManager::setDeviceDisplayAsTable(bool value)
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    settings.setValue("Devices/DisplayAsTable", value);
    settings.sync();
    emit deviceDisplayAsTableChanged();
}
//----------------------------------------------------------------------
bool AppManager::getDeviceDisplayFullTable() const
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    // K2 writes this same key from its own Full Table checkbox, as an int; a
    // collection therefore carries one shared value between the two versions
    // (DVP-F4).
    return settings.value("Devices/DisplayFullDeviceTable", false).toBool();
}
//----------------------------------------------------------------------
void AppManager::setDeviceDisplayFullTable(bool value)
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    settings.setValue("Devices/DisplayFullDeviceTable", value);
    settings.sync();
    if (m_deviceTableModel)
        m_deviceTableModel->setFullTable(value);
    emit deviceDisplayFullTableChanged();
}
//----------------------------------------------------------------------
QString AppManager::getDeviceDisplayContents() const
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    // K2 stores "Tree" where K3's view filter says "All"; the two other values
    // match by name (mainwindow_tab_device_ui.cpp:45,55,65). Translating at this
    // boundary keeps the shared key readable by K2 (DVP-F7).
    const QString stored = settings.value("Devices/DisplayContents", "Tree").toString();
    if (stored == QLatin1String("Storage") || stored == QLatin1String("Catalogs"))
        return stored;
    // Absent or unrecognised: the Device tree. A deliberate divergence from K2,
    // which falls back to its Catalogs list - see DVP-F8 for why that fallback
    // is an artefact rather than a requirement.
    return QStringLiteral("All");
}
//----------------------------------------------------------------------
void AppManager::setDeviceDisplayContents(const QString &value)
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    settings.setValue("Devices/DisplayContents",
                      value == QLatin1String("All") ? QStringLiteral("Tree") : value);
    settings.sync();
    emit deviceDisplayContentsChanged();
}
//----------------------------------------------------------------------
void AppManager::populateDeviceTable(const QString &viewFilter, const QVariantList &rows)
{
    if (!m_deviceTableModel) return;
    m_deviceTableModel->setView(viewFilter);
    m_deviceTableModel->setMemoryMode(collection->databaseMode == QLatin1String("Memory"));
    m_deviceTableModel->setFullTable(getDeviceDisplayFullTable());
    m_deviceTableModel->populate(rows);
}
//----------------------------------------------------------------------
int AppManager::deviceTableColumnWidth(int column) const
{
    return m_deviceTableModel ? m_deviceTableModel->columnWidth(column) : 100;
}
//----------------------------------------------------------------------
int AppManager::deviceTableColumnOfKey(const QString &key) const
{
    return m_deviceTableModel ? m_deviceTableModel->visibleColumnOfKey(key) : -1;
}
//----------------------------------------------------------------------
void AppManager::sortDeviceTable(int column, int order)
{
    if (!m_deviceTableSortModel) return;
    // The tree sorts inside the model, among each parent's own children. The
    // proxy is left unsorted for it: sorting the flattened rows would lift
    // devices out from under their parents (DVP-F14).
    if (m_deviceTableModel && m_deviceTableModel->isTreeView()) {
        m_deviceTableSortModel->sort(-1);
        m_deviceTableModel->sortTree(column, static_cast<Qt::SortOrder>(order));
        return;
    }
    m_deviceTableSortModel->sort(column, static_cast<Qt::SortOrder>(order));
}
//----------------------------------------------------------------------
void AppManager::toggleDeviceTableRow(int row)
{
    // Expanding or collapsing only re-derives the visible rows from the ones
    // already loaded - no reload, and so no active-status probe (DVP-C11).
    if (m_deviceTableModel)
        m_deviceTableModel->toggleExpanded(row);
}
//----------------------------------------------------------------------
// Tree state of a row for keyboard Left/Right (CDT-F10). Row indices are the
// model's own: in the tree view the proxy is left unsorted (see sortDeviceTable).
QVariantMap AppManager::deviceTableRowInfo(int row) const
{
    return m_deviceTableModel ? m_deviceTableModel->treeRowInfo(row) : QVariantMap();
}
//----------------------------------------------------------------------
bool AppManager::getSearchKeepsSelection() const
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    return settings.value("Search/KeepsSelection", true).toBool();
}
//----------------------------------------------------------------------
void AppManager::setSearchKeepsSelection(bool value)
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    settings.setValue("Search/KeepsSelection", value);
    settings.sync();
    emit searchKeepsSelectionChanged();
}
//----------------------------------------------------------------------
bool AppManager::getCheckVersionChoice() const
{
    return checkVersionChoice;
}
//----------------------------------------------------------------------
void AppManager::setCheckVersionChoice(bool value)
{
    if (checkVersionChoice == value)
        return;
    checkVersionChoice = value;
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    settings.setValue("Settings/CheckVersion", value);
    emit checkVersionChoiceChanged();
}
//----------------------------------------------------------------------
bool AppManager::getFileSortCaseSensitive() const
{
    return m_fileSortCaseSensitive;
}
//----------------------------------------------------------------------
void AppManager::setFileSortCaseSensitive(bool value)
{
    if (m_fileSortCaseSensitive == value)
        return;
    m_fileSortCaseSensitive = value;
    if (m_searchSortModel)  m_searchSortModel->setCaseSensitive(value);
    if (m_exploreSortModel) m_exploreSortModel->setCaseSensitive(value);
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    settings.setValue("Settings/FileCaseSensitiveSort", value);
    emit fileSortCaseSensitiveChanged();
}
//----------------------------------------------------------------------
void AppManager::openSettingsFile()
{
    QDesktopServices::openUrl(QUrl::fromLocalFile(collection->settingsFilePath));
}
//----------------------------------------------------------------------
QString AppManager::getSettingsFilePath() const
{
    return collection->settingsFilePath;
}
//----------------------------------------------------------------------
QString AppManager::getDatabaseSchemaVersion()
{
    return collection->loadDatabaseSchemaVersion();
}
//----------------------------------------------------------------------
void AppManager::setLastPage(const QString &pageName)
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    settings.setValue("Settings/lastPage", pageName);
}
//----------------------------------------------------------------------
QString AppManager::getLastPage() const
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    return settings.value("Settings/lastPage", "Search").toString();
}
//----------------------------------------------------------------------
// Window geometry
//----------------------------------------------------------------------
// Stored in the settings file AppManager::initiateApp resolved — beside the
// executable for a portable build, otherwise in ~/.config — and not in the
// platform-native store the QtCore Settings QML type uses. A portable build
// must not leave window state behind in the user's home or the registry, and
// that store's identity varies per platform.
//
// The position is saved and asked for on every platform, with nothing here
// testing which one is running. A platform that cannot place a window where the
// application asks — Wayland today, where the compositor decides and Qt drops
// the coordinates — simply ignores the request, and the window opens wherever
// that platform chose. Nothing has to detect this, and nothing has to be
// changed here if it ever stops being true.
//----------------------------------------------------------------------
QVariantMap AppManager::getWindowGeometry() const
{
    const int defaultWidth  = kDefaultWindowWidth;
    const int defaultHeight = kDefaultWindowHeight;

    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    int width  = settings.value("Settings/WindowWidth",  defaultWidth).toInt();
    int height = settings.value("Settings/WindowHeight", defaultHeight).toInt();

    if (width  <= 0) width  = defaultWidth;
    if (height <= 0) height = defaultHeight;

    QVariantMap geometry;
    geometry["maximized"]   = settings.value("Settings/WindowMaximized", false).toBool();
    geometry["hasPosition"] = false;

    const bool hasStoredPosition = settings.contains("Settings/WindowX")
                                   && settings.contains("Settings/WindowY");
    const int x = settings.value("Settings/WindowX").toInt();
    const int y = settings.value("Settings/WindowY").toInt();

    //The stored position is reused only if the window would still be reachable:
    //the middle of its title bar has to land on a screen that exists now, so a
    //window saved on a second monitor does not reopen off-screen once that
    //monitor is gone. Without a position, the platform places the window itself.
    const QScreen *targetScreen = nullptr;
    if (hasStoredPosition) {
        const QPoint titleBarCentre(x + width / 2, y + 10);
        const QList<QScreen *> screens = QGuiApplication::screens();
        for (const QScreen *screen : screens) {
            if (screen->availableGeometry().contains(titleBarCentre)) {
                targetScreen = screen;
                break;
            }
        }
    }

    //A size stored on a larger monitor must not survive that monitor being
    //unplugged — but it is measured against the screen the window is actually
    //reopening on, not always the primary one, so a window kept on a wide
    //secondary display keeps its width.
    if (targetScreen == nullptr)
        targetScreen = QGuiApplication::primaryScreen();
    if (targetScreen != nullptr) {
        const QRect available = targetScreen->availableGeometry();
        width  = qMin(width,  available.width());
        height = qMin(height, available.height());
    }

    geometry["width"]  = width;
    geometry["height"] = height;

    if (hasStoredPosition && targetScreen != nullptr && targetScreen->availableGeometry().contains(QPoint(x + width / 2, y + 10))) {
        geometry["x"]           = x;
        geometry["y"]           = y;
        geometry["hasPosition"] = true;
    }

    return geometry;
}
//----------------------------------------------------------------------
void AppManager::setTextScale(qreal scale)
{
    // App-wide text size (TYP-F7): scaling the application font reaches every
    // control, including those the style or Kirigami draw with the application
    // font (combo boxes, toolbar buttons, drawer entries, headings).
    QFont font = m_systemFont;
    if (m_systemFont.pointSizeF() > 0)
        font.setPointSizeF(m_systemFont.pointSizeF() * scale);
    else
        font.setPixelSize(qRound(m_systemFont.pixelSize() * scale));
    QGuiApplication::setFont(font);
    emit textPointSizeChanged();
}
//----------------------------------------------------------------------
// Default size for the Reset window size button (WIN-F4), clamped to the
// available area of the screen the window is on. The screen is found by name:
// a Wayland window does not know its own position.
QVariantMap AppManager::getDefaultWindowSize(const QString &screenName) const
{
    int width  = kDefaultWindowWidth;
    int height = kDefaultWindowHeight;

    const QScreen *targetScreen = nullptr;
    const QList<QScreen *> screens = QGuiApplication::screens();
    for (const QScreen *screen : screens) {
        if (screen->name() == screenName) {
            targetScreen = screen;
            break;
        }
    }
    if (targetScreen == nullptr)
        targetScreen = QGuiApplication::primaryScreen();
    if (targetScreen != nullptr) {
        const QRect available = targetScreen->availableGeometry();
        width  = qMin(width,  available.width());
        height = qMin(height, available.height());
    }

    QVariantMap size;
    size["width"]  = width;
    size["height"] = height;
    return size;
}
//----------------------------------------------------------------------
void AppManager::saveWindowGeometry(int x, int y, int width, int height, bool maximized)
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);

    if (width  > 0) settings.setValue("Settings/WindowWidth",  width);
    if (height > 0) settings.setValue("Settings/WindowHeight", height);
    settings.setValue("Settings/WindowMaximized", maximized);
    settings.setValue("Settings/WindowX", x);
    settings.setValue("Settings/WindowY", y);
}
//----------------------------------------------------------------------
bool AppManager::canExpandDevices() const
{
    return m_deviceExpandLevel != -1; // -1 means already showing all
}
//----------------------------------------------------------------------
bool AppManager::canCollapseDevices() const
{
    return m_deviceExpandLevel != 0; // 0 means only top-level visible
}
//----------------------------------------------------------------------
void AppManager::selectSQLiteDatabase()
{
    // Get current directory or use a default
    QString currentDir = QFileInfo(collection->databaseFilePath).absolutePath();
    if (currentDir.isEmpty() || !QDir(currentDir).exists()) {
        QStringList standardsPaths = QStandardPaths::standardLocations(QStandardPaths::HomeLocation);
        currentDir = standardsPaths.isEmpty() ? "/" : standardsPaths[0];
    }

    // This will be handled by QML FileDialog, so we just emit a signal
    // The actual file selection will happen in QML
    emit databasePathChanged(collection->databaseFilePath);
}
//----------------------------------------------------------------------
QString AppManager::getDatabaseFilePath() const
{
    return collection->databaseFilePath;
}
//----------------------------------------------------------------------
void AppManager::openDatabaseFile()
{
    QDesktopServices::openUrl(QUrl::fromLocalFile(collection->databaseFilePath));
}
//----------------------------------------------------------------------
void AppManager::setDatabaseFilePath(const QString &path)
{
    if (path.isEmpty()) {
        qWarning() << "AppManager::setDatabaseFilePath: Empty path provided";
        emit databaseConnectionChanged(false, tr("Empty database path provided"));
        return;
    }

    //qDebug() << "AppManager::setDatabaseFilePath:" << path;

    // Check if file exists
    QFile dbFile(path);
    if (!dbFile.exists()) {
        qWarning() << "AppManager::setDatabaseFilePath: Database file does not exist:" << path;
        emit databaseConnectionChanged(false, tr("Database file does not exist: %1").arg(path));
        return;
    }

    // Store old settings for rollback if needed
    QString oldPath = collection->databaseFilePath;
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    QString oldMode = settings.value("Settings/databaseMode").toString();
    QString oldFilePath = settings.value("Settings/DatabaseFilePath").toString();

    // Save new settings before reconnecting so Database::initialize() reads them
    settings.setValue("Settings/databaseMode",    "File");
    settings.setValue("Settings/DatabaseFilePath", path);
    settings.sync();

    if (reconnectToDatabase()) {
        saveToRecentCollections("File", path, QFileInfo(path).fileName());
        emit databaseConnectionChanged(true, tr("Opened: %1").arg(QFileInfo(path).fileName()));
    } else {
        // Rollback settings and connection
        settings.setValue("Settings/databaseMode",    oldMode);
        settings.setValue("Settings/DatabaseFilePath", oldFilePath);
        settings.sync();
        collection->databaseFilePath = oldPath;
        reconnectToDatabase();
        emit databaseConnectionChanged(false, tr("Failed to open database: %1").arg(lastDatabaseError));
    }
}
//----------------------------------------------------------------------
void AppManager::createNewSQLiteCollection(const QString &path)
{
    if (path.isEmpty()) return;

    // Create the containing folder first: the file dialog returns a path without
    // creating anything, so a folder the user typed rather than picked does not
    // exist yet and the file below could not be written.
    QDir().mkpath(QFileInfo(path).absolutePath());

    // Create an empty file — SQLite will write the schema on first connection.
    QFile dbFile(path);
    if (!dbFile.open(QFile::WriteOnly)) {
        emit databaseConnectionChanged(false, tr("Could not create file: %1").arg(path));
        return;
    }
    dbFile.close();

    // Connect, run migrations (creates schema), add to recents, refresh UI.
    setDatabaseFilePath(path);

    // Seed the three default devices K2 always creates for a new collection.
    // insertPhysicalStorageGroup() is idempotent — it checks for device_id=1 first.
    bool defaultsCreated = collection->insertPhysicalStorageGroup();
    if (defaultsCreated) {
        // Translate the hard-coded English names K2 inserted into the user's locale.
        const QString conn = m_connectionName;
        auto renameDevice = [&](int id, const QString &newName) {
            Device dev;
            dev.setConnectionName(conn);
            dev.ID = id;
            dev.loadDevice(conn);
            dev.name = newName;
            dev.saveDevice();
        };
        renameDevice(1, tr(" Physical Group"));
        renameDevice(2, tr("Virtual device"));

        // The collection is new: the device insertPhysicalStorageGroup() just
        // named "Local disk" is the only one with that name.
        Device localDisk;
        localDisk.setConnectionName(conn);
        localDisk.name = QStringLiteral("Local disk");
        localDisk.getIDFromDeviceName();
        if (localDisk.ID > 0)
            renameDevice(localDisk.ID, tr("Local disk"));

        refreshAllUI();
    }
}
//----------------------------------------------------------------------
QString AppManager::getCollectionBrowsePath() const
{
    // File mode   → folder containing the .db file
    if (collection->databaseMode == "File" && !collection->databaseFilePath.isEmpty())
        return QFileInfo(collection->databaseFilePath).absolutePath();
    // Memory mode → the collection folder
    if (collection->databaseMode == "Memory" && !collection->folder.isEmpty())
        return collection->folder;
    // Hosted mode (or anything unresolved) → user home folder
    return QStandardPaths::writableLocation(QStandardPaths::HomeLocation);
}
//----------------------------------------------------------------------
QString AppManager::getNewCollectionDefaultPath() const
{
    return getCollectionBrowsePath() + "/katalog.db";
}
//----------------------------------------------------------------------
void AppManager::refreshAllUI()
{
    // Re-validate the selected device against the (possibly new) connection FIRST,
    // before refreshDeviceList() emits deviceListRefreshed. Pickers that react to
    // that signal (e.g. the Create page Storage picker, whose default is derived
    // from selectedDevice via getDefaultStorageId()) must read a device that
    // actually exists in the current collection — otherwise they resolve against
    // the previous collection's selection and never recompute.
    if (selectedDevice && selectedDevice->ID > 0) {
        selectedDevice->loadDevice(m_connectionName);

        // If device no longer exists, reset to default
        if (selectedDevice->name.isEmpty()) {
            selectedDevice->ID = 1; // Physical Group
            selectedDevice->loadDevice(m_connectionName);
        }
    }

    // Refresh device list model (emits deviceListRefreshed → pickers re-resolve)
    refreshDeviceList();

    // Clear and refresh search results if search object exists
    refreshSearchResults();

    // Refresh statistics if needed
    refreshStatistics();

    // selectedDevice may have been reloaded/reset above without any other notice;
    // notify so device-dependent UI (Storage picker, selection highlight, the
    // Statistics device reminder, …) reflects the current collection's device.
    emit selectedDeviceChanged(selectedDevice ? selectedDevice->ID : 0);
    emit tagsChanged();
    emit uiRefreshCompleted();
}

void AppManager::refreshDeviceList()
{
    if (deviceListModel) {
        // Recompute device active states from the filesystem before reloading the list,
        // so the Selection page reflects what is actually mounted now (not stale values
        // carried over when switching/opening a collection). Mirrors K2's device refresh.
        collection->updateAllDeviceActive();
        // Record the mount table as seen by this check. Without it the retained
        // signature stays stale and the next activation checks network mounts
        // for nothing (DAS-O4).
        m_lastMountSignature = collection->mountSignature();
        reloadDeviceListModel();
    }
}
//----------------------------------------------------------------------
void AppManager::reloadDeviceListModel()
{
    if (!deviceListModel)
        return;
    deviceListModel->refreshData();
    // Before the signals, so the editor opened next finds a new device's parent
    m_allDevicesModel->loadFromConnection(m_connectionName);
    emit deviceListRefreshed();
    emit deviceListModelChanged();
    emit deviceListChanged();
}

void AppManager::refreshSearchResults()
{
    if (searchObject) {
        searchObject->resetSearchResults();
        emit searchResultsRefreshed();
    }
}

void AppManager::refreshStatistics()
{
    // Add any statistics refresh logic here if needed
    emit statisticsRefreshed();
}

bool AppManager::reconnectToDatabase()
{
    const QString conn = m_connectionName;

    QSqlError err = DatabaseManager::reconnect(conn, collection);
    if (err.type() != QSqlError::NoError) {
        lastDatabaseError = err.text();
        qWarning() << "AppManager::reconnectToDatabase failed:" << lastDatabaseError;
        return false;
    }

    QSqlError migErr = DatabaseManager::runMigrations(conn, collection);
    if (migErr.type() != QSqlError::NoError) {
        qWarning() << "AppManager::reconnectToDatabase: migrations failed (non-fatal):" << migErr.text();
    }

    if (collection->databaseMode == "File" && !collection->databaseFilePath.isEmpty())
        collection->folder = QFileInfo(collection->databaseFilePath).absolutePath();

    lastDatabaseError.clear();
    collection->setConnectionName(conn);
    collection->loadImageFolderPath();
    // The Settings field writes its text back when it loses focus: left on the
    // previous collection's folder, it would overwrite this collection's one.
    emit imageFolderPathChanged();
    collection->insertPhysicalStorageGroup();

    // Opening a different collection: reset the selection to the default root
    // (Physical Group, guaranteed to exist by insertPhysicalStorageGroup above).
    // Device IDs are not stable across collections, so keeping the previous
    // selection would silently point at a different/nonexistent device — and the
    // Create page's Storage picker would derive a wrong or invalid parent from it.
    // refreshAllUI() below reloads this device for the new connection and notifies.
    if (selectedDevice)
        selectedDevice->ID = 1;

    m_movedResultsSearchRun.clear();
    m_movedResultsOrigins.clear();   // same reason: keyed by device ID (SRS-F17)

    refreshAllUI();
    emit databaseModeChanged();
    // Notify of the collection change itself: the drawer header reads the current
    // collection name through this signal, and the rollback path above reconnects
    // without going through saveToRecentCollections().
    emit recentCollectionsChanged();
    return true;
}

QString AppManager::getSelectedDeviceName() const
{
    if (selectedDevice && !selectedDevice->name.isEmpty()) {
        return selectedDevice->name;
    }
    return tr("No device selected");
}

int AppManager::getSelectedDeviceId() const
{
    if (selectedDevice) {
        return selectedDevice->ID;
    }
    return -1;
}
//----------------------------------------------------------------------
QString AppManager::getSelectedDeviceType() const
{
    if (selectedDevice)
        return selectedDevice->type;
    return QString();
}
//----------------------------------------------------------------------
bool AppManager::getSelectedDeviceIsArchived() const
{
    return selectedDevice && selectedDevice->archived;
}
//----------------------------------------------------------------------
bool AppManager::getSelectedDeviceIsActive() const
{
    // Drives the Catalog icon: an active catalog shows a different disc than an
    // inactive one, the same rule the Selection cards use.
    if (selectedDevice)
        return selectedDevice->active;
    return false;
}
//----------------------------------------------------------------------
QString AppManager::getSelectedDevicePath() const
{
    if (selectedDevice)
        return selectedDevice->path;
    return QString();
}

QString AppManager::getHostName() const
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    return settings.value("Settings/databaseHostName").toString();
}
//----------------------------------------------------------------------
QString AppManager::getDatabaseName() const
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    return settings.value("Settings/databaseName").toString();
}
//----------------------------------------------------------------------
QString AppManager::getPhpMyAdminUrl() const
{
    // Base URL the Hosted "Edit" button opens; the database name is appended by
    // the caller. Editable + persisted so each machine can adjust host/port/path
    // (e.g. macOS MAMP uses :8888) without code changes.
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    return settings.value("Settings/PhpMyAdminUrl",
               "http://localhost/phpMyAdmin/index.php?route=/database/structure&db=").toString();
}
//----------------------------------------------------------------------
void AppManager::setPhpMyAdminUrl(const QString &url)
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    settings.setValue("Settings/PhpMyAdminUrl", url);
}
//----------------------------------------------------------------------
int AppManager::getDatabasePort() const
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    return settings.value("Settings/databasePort", 3306).toInt();
}
//----------------------------------------------------------------------
QString AppManager::getDatabaseUserName() const
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    return settings.value("Settings/databaseUserName").toString();
}
//----------------------------------------------------------------------
QString AppManager::getDatabasePassword() const
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    return settings.value("Settings/databasePassword").toString();
}
//----------------------------------------------------------------------
QVariantList AppManager::getLanguageList() const
{
    QVariantList result;
    const QStringList codes = Language::getSupportedLanguages();
    for (const QString &code : codes) {
        QVariantMap entry;
        entry["code"]        = code;
        entry["displayName"] = Language::getDisplayName(code);
        entry["flagPath"]    = Language::getFlagPath(code);
        result.append(entry);
    }
    return result;
}
//----------------------------------------------------------------------
QString AppManager::getCurrentLanguage() const
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    return settings.value("Settings/Language", "en_US").toString();
}
//----------------------------------------------------------------------
void AppManager::setLanguage(const QString &languageCode)
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    settings.setValue("Settings/Language", languageCode);
    settings.sync();
    emit languageChanged(languageCode);
}
//----------------------------------------------------------------------
void AppManager::openFile(const QString &filePath)
{
    QDesktopServices::openUrl(QUrl::fromLocalFile(filePath));
}
//----------------------------------------------------------------------
void AppManager::openFolder(const QString &folderPath)
{
    QDesktopServices::openUrl(QUrl::fromLocalFile(folderPath));
}
//----------------------------------------------------------------------
bool AppManager::probeDeviceActive(int deviceId)
{
    // No device behind this row, so there is nothing to probe and nothing to
    // refuse: a connected-directory search reads a live folder directly.
    if (deviceId <= 0)
        return true;

    // loadDevice() calls updateActiveState() internally — one QDir::exists() on
    // this one path, and an UPDATE only when the value actually changed
    // (DAS-C11). No other device is touched (DAS-F12).
    Device device;
    device.ID = deviceId;
    device.catalog->setConnectionName(m_connectionName);
    device.setConnectionName(m_connectionName);
    device.loadDevice(m_connectionName);
    // Search results: as in probeExploreDeviceActive (DAS-F14)
    if (device.type == QLatin1String("Catalog")
        && device.catalog->sourceType == Catalog::SOURCE_SEARCH_RESULTS)
        return true;
    return device.active;
}
//----------------------------------------------------------------------
bool AppManager::searchRowDeviceIsActive(int row)
{
    if (!m_searchSortModel || row < 0)
        return true;
    const int deviceId = searchRowDeviceId(row);
    if (deviceId < 0)
        return true;
    return probeDeviceActive(deviceId);
}
//----------------------------------------------------------------------
// The device a Search results row belongs to: 0 when it has none (a search run
// directly on a disk folder, or a catalog whose device no longer exists), -1
// when the row or the role cannot be resolved. Used by the active-status guard
// and by "Explore folder" (SpecSearchResults SRS-F7).
int AppManager::searchRowDeviceId(int row) const
{
    if (!m_searchSortModel || row < 0)
        return -1;

    // Resolve the role by name rather than by number, as selectionRowForDevice
    // does: Search::Roles is an implementation detail and inserting an
    // enumerator would silently shift any hardcoded Qt::UserRole + N.
    const QHash<int, QByteArray> roles = m_searchSortModel->roleNames();
    int deviceIdRole = -1;
    for (auto it = roles.constBegin(); it != roles.constEnd(); ++it) {
        if (it.value() == QByteArrayLiteral("deviceId")) {
            deviceIdRole = it.key();
            break;
        }
    }
    if (deviceIdRole < 0)
        return -1;

    // Read through the proxy so the sorted row maps to the right result.
    const QModelIndex idx = m_searchSortModel->index(row, 0);
    if (!idx.isValid())
        return -1;

    return m_searchSortModel->data(idx, deviceIdRole).toInt();
}
//----------------------------------------------------------------------
bool AppManager::probeExploreDeviceActive()
{
    if (!exploreDevice || exploreDevice->ID <= 0)
        return true;

    // Search results have no path to probe and may span several devices: the
    // caller's test of the file or folder itself decides (DAS-F14)
    if (exploreDevice->type == QLatin1String("Catalog")
        && exploreDevice->catalog->sourceType == Catalog::SOURCE_SEARCH_RESULTS)
        return true;

    // Already loaded, so re-probe in place rather than reloading the whole row.
    exploreDevice->updateActiveState(m_connectionName);
    return exploreDevice->active;
}
//----------------------------------------------------------------------
void AppManager::setBusyCursor(bool busy)
{
    if (busy == m_busyCursor)
        return;
    m_busyCursor = busy;
    if (busy)
        QGuiApplication::setOverrideCursor(Qt::WaitCursor);
    else
        QGuiApplication::restoreOverrideCursor();
}
//----------------------------------------------------------------------
int AppManager::startDeferralMs() const
{
    return kStartDeferralMs;
}
//----------------------------------------------------------------------
bool AppManager::pathExists(const QString &path) const
{
    return QFileInfo::exists(path);
}
//----------------------------------------------------------------------
int AppManager::selectionRowForDevice(int deviceId) const
{
    if (!m_deviceFilterModel || deviceId <= 0)
        return -1;

    // Resolve the role by name rather than by number: DeviceListModel's enum is
    // an implementation detail and inserting an enumerator would silently shift
    // any hardcoded Qt::UserRole + N (SpecSelection.md SEL-F6).
    const QHash<int, QByteArray> roles = m_deviceFilterModel->roleNames();
    int deviceIdRole = -1;
    for (auto it = roles.constBegin(); it != roles.constEnd(); ++it) {
        if (it.value() == QByteArrayLiteral("deviceId")) {
            deviceIdRole = it.key();
            break;
        }
    }
    if (deviceIdRole < 0)
        return -1;

    for (int row = 0, count = m_deviceFilterModel->rowCount(); row < count; ++row) {
        const QModelIndex idx = m_deviceFilterModel->index(row, 0);
        if (m_deviceFilterModel->data(idx, deviceIdRole).toInt() == deviceId)
            return row;
    }
    return -1;
}
//----------------------------------------------------------------------
void AppManager::copyToClipboard(const QString &text)
{
    QGuiApplication::clipboard()->setText(text);
}
//----------------------------------------------------------------------
QString AppManager::systemInformation()
{
    // Assembled for pasting into a public bug report (SpecAbout.md).
    //
    // Every field is named and read one at a time. Nothing here iterates the
    // settings or dumps a config object, so a value added elsewhere in the
    // application can never find its way into this block by accident (ABT-C2).
    //
    // Deliberately absent (ABT-C1): machine hostname, user name, every
    // filesystem path, the collection name, and the hosted database's host,
    // port, name, user and password — the password is stored in plain text in
    // the .ini, and this text is written to the clipboard to be pasted in
    // public.
    //
    // Not translated, by intent: the block is read by a maintainer triaging a
    // report, so English field names keep every report legible whatever the
    // reporter's UI language. Only the button and the confirmation notification
    // that produce it are translated.
    QStringList lines;

    lines << QStringLiteral("Katalog %1 (%2)")
                 .arg(QLatin1String(KATALOG_VERSION_STRING),
                      QLatin1String(KATALOG_RELEASE_DATE));
    lines << QStringLiteral("Qt %1 (built against %2)")
                 .arg(QLatin1String(qVersion()), QLatin1String(QT_VERSION_STR));
    lines << QStringLiteral("KDE Frameworks %1")
                 .arg(QLatin1String(KCOREADDONS_VERSION_STRING));
    lines << QStringLiteral("OS: %1").arg(QSysInfo::prettyProductName());
    lines << QStringLiteral("Kernel: %1 %2")
                 .arg(QSysInfo::kernelType(), QSysInfo::kernelVersion());
    lines << QStringLiteral("Architecture: %1").arg(QSysInfo::currentCpuArchitecture());
    lines << QStringLiteral("Display server: %1").arg(QGuiApplication::platformName());
    // Read by name, never by iterating the environment (ABT-C2).
    const QString desktop = qEnvironmentVariable("XDG_CURRENT_DESKTOP");
    lines << QStringLiteral("Desktop environment: %1")
                 .arg(desktop.isEmpty() ? QStringLiteral("unknown") : desktop);
    lines << QStringLiteral("Language: %1").arg(QLocale().name());
    lines << QStringLiteral("Database mode: %1 (schema %2)")
                 .arg(getDatabaseMode(), getDatabaseSchemaVersion());

    return lines.join(QLatin1Char('\n'));
}
//----------------------------------------------------------------------
int AppManager::getSearchTickedCount() const
{
    return m_searchSortModel ? m_searchSortModel->tickedCount() : 0;
}
//----------------------------------------------------------------------
int AppManager::getSearchHiddenTickedCount() const
{
    return m_searchSortModel ? m_searchSortModel->hiddenTickedCount() : 0;
}
//----------------------------------------------------------------------
void AppManager::toggleSearchResultTicked(int row)
{
    if (m_searchSortModel)
        m_searchSortModel->toggleTicked(row);
}
//----------------------------------------------------------------------
void AppManager::tickShownSearchResults()
{
    if (m_searchSortModel)
        m_searchSortModel->tickShown();
}
//----------------------------------------------------------------------
void AppManager::clearTickedSearchResults()
{
    if (m_searchSortModel)
        m_searchSortModel->clearTicked();
}
//----------------------------------------------------------------------
// The results a batch action runs on: the ticked ones, or all when none is ticked (SRS-F13).
QList<int> AppManager::batchResultRows() const
{
    if (getSearchTickedCount() > 0)
        return m_searchSortModel->tickedSourceRows();
    QList<int> rows(searchObject ? searchObject->fileNames.size() : 0);
    std::iota(rows.begin(), rows.end(), 0);
    return rows;
}
//----------------------------------------------------------------------
// Copies some results (ascending rows) into an empty search, with every list that
// Search::saveResultsToCatalog reads. A list may be shorter than the results: its missing
// values stay missing, as the rows are ascending.
static void copySearchResultRows(const Search *from, const QList<int> &rows, Search *to)
{
    const auto copy = [&](auto list) {
        const auto &source = from->*list;
        auto &target = to->*list;
        target.clear();
        for (int row : rows) {
            if (row >= source.size())
                break;
            target.append(source.at(row));
        }
    };
    copy(&Search::fileExtensions);
    copy(&Search::fileTypes);
    copy(&Search::mimeTypes);
    copy(&Search::mimeVerified);
    copy(&Search::typeMismatch);
    copy(&Search::imageWidths);
    copy(&Search::imageHeights);
    copy(&Search::imageOrientations);
    copy(&Search::videoDurations);
    copy(&Search::videoWidths);
    copy(&Search::videoHeights);
    copy(&Search::videoCodecs);
    copy(&Search::videoFramerates);
    copy(&Search::videoBitrates);
    copy(&Search::audioDurations);
    copy(&Search::audioArtists);
    copy(&Search::audioAlbums);
    copy(&Search::audioTitles);
    copy(&Search::audioGenres);
    copy(&Search::audioYears);
    copy(&Search::audioTrackNumbers);
    copy(&Search::audioBitrates);
    copy(&Search::audioSampleRates);
    copy(&Search::metadataExtendeds);
    copy(&Search::metadataExtractionDates);
    copy(&Search::checksumSha256s);
    copy(&Search::checksumExtractionDates);
    copy(&Search::fileNames);
    copy(&Search::fileSizes);
    copy(&Search::fileDateTimes);
    copy(&Search::filePaths);
    copy(&Search::fileCatalogs);

    to->filesFoundNumber    = to->fileNames.size();
    to->filesFoundTotalSize = std::accumulate(to->fileSizes.cbegin(), to->fileSizes.cend(), qint64(0));
}
//----------------------------------------------------------------------
QString AppManager::exportSearchResultsToCSV()
{
    if (!searchObject || searchObject->fileNames.isEmpty())
        return QString();

    // The per-mode folder every CSV export uses, as K2 and Backup do (SRS-F9)
    const QString dir = getCollectionBrowsePath();
    QString timestamp = QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss");
    QString filePath  = dir + "/katalog_search_" + timestamp + ".csv";

    QSaveFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
        return QString();

    QTextStream out(&file);
    out.setEncoding(QStringConverter::Utf8);

    // Header row
    out << "Name\tSize\tDate\tFolder\tCatalog\n";

    const QList<int> rows = batchResultRows();
    for (int i : rows) {
        out << searchObject->fileNames.value(i)     << "\t"
            << searchObject->fileSizes.value(i)     << "\t"
            << searchObject->fileDateTimes.value(i) << "\t"
            << searchObject->filePaths.value(i)     << "\t"
            << searchObject->fileCatalogs.value(i)  << "\n";
    }

    if (!file.commit())
        return QString();

    return filePath;
}
//----------------------------------------------------------------------
QString AppManager::exportSearchResultsAsCatalog()
{
    if (!searchObject || searchObject->fileNames.isEmpty())
        return QString();

    QString catalogName;
    createSearchResultsCatalog(QDateTime::currentDateTime().toString("yyyyMMdd-hhmmss"), &catalogName);

    // Refresh device list so the new catalog appears in Selection
    refreshDeviceList();
    return catalogName;
}
//----------------------------------------------------------------------
// The catalog of the ticked results, or of all when none is ticked, under the "Search Results" device (Export to
// Catalog, and the Results Copy source, SRS-C7). Returns its device ID.
int AppManager::createSearchResultsCatalog(const QString &timestamp, QString *catalogNameOut)
{
    const QString conn = m_connectionName;
    // Named from the translated device label, like every generated catalog (BKP-F37)
    const QString catalogName = tr("Search Results") + "_" + timestamp;

    // Virtual "Search Results" parent device, remembered by ID (SRS-F14)
    const int holderId = collection->getOrCreateHolderDevice(
        Collection::SEARCH_RESULTS_DEVICE_PARAMETER, tr("Search Results"));

    // Create the new Device + Catalog
    Device *newDevice = new Device();
    newDevice->generateDeviceID();
    newDevice->type     = "Catalog";
    newDevice->name     = catalogName;
    newDevice->groupID  = 1;
    newDevice->parentID = holderId;
    newDevice->path     = QStringLiteral("");   // several folders: the source type tells (SRS-C10)
    // Only the ticked results, when there are any (SRS-F13)
    const bool onlyTicked = getSearchTickedCount() > 0;
    SearchSync ticked;
    if (onlyTicked)
        copySearchResultRows(searchObject, batchResultRows(), &ticked);
    newDevice->totalFileCount = onlyTicked ? ticked.filesFoundNumber    : searchObject->filesFoundNumber;
    newDevice->totalFileSize  = onlyTicked ? ticked.filesFoundTotalSize : searchObject->filesFoundTotalSize;

    newDevice->catalog->generateID();
    newDevice->externalID        = newDevice->catalog->ID;
    newDevice->catalog->name     = catalogName;
    newDevice->catalog->setDateUpdated(QDateTime());
    newDevice->catalog->setDateLoaded(QDateTime().addMSecs(100));
    newDevice->catalog->fileType = searchObject->searchOnType
                                   ? searchObject->selectedFileType : "All";
    newDevice->insertDevice();
    newDevice->catalog->sourcePath   = newDevice->path;
    newDevice->catalog->sourceType   = Catalog::SOURCE_SEARCH_RESULTS;   // SRS-C10
    newDevice->catalog->appVersion   = currentVersion;
    newDevice->catalog->insertCatalog();

    (onlyTicked ? &ticked : static_cast<Search *>(searchObject))->saveResultsToCatalog(newDevice->catalog->ID, conn);

    // Memory mode: persist the new catalog (.idx and .folders.idx) and the device
    // table, as K2 does; these calls do nothing in File/Hosted mode (SRS-F15)
    newDevice->catalog->saveCatalogToFile(collection->databaseMode, collection->folder);
    newDevice->catalog->saveFoldersToFile(collection->databaseMode, collection->folder);
    collection->saveDeviceTableToFile();

    const int deviceId = newDevice->ID;
    if (catalogNameOut)
        *catalogNameOut = catalogName;
    delete newDevice;
    return deviceId;
}
//----------------------------------------------------------------------
// Copy files (SRS-F12, BKP-F32/F37/F42): the results catalog, an empty catalog of
// the chosen folder, both under the "Search Results" device, and a ResultsCopy link between
// them. Nothing is copied here; QML starts the run (BKP-F43). With move, a
// ResultsArchive link instead (Move files, SRS-F18, BKP-F46). flat and deleteWhenDone
// come from the options dialog (SRS-F19): flat is stored with the link (BKP-F38,
// BKP-C21); deleteWhenDone is kept for the first run only, in memory (BKP-F48).
// Returns the link ID, or -1 when nothing could be created.
int AppManager::createResultsCopyLink(const QString &targetFolder, bool move, bool flat,
                                      bool deleteWhenDone)
{
    // Not in folders-only results (SRS-F4, SRS-F12)
    if (!searchObject || searchObject->fileNames.isEmpty()
        || (searchObject->searchOnFolderCriteria && searchObject->showFoldersOnly))
        return -1;
    const QString folder = QDir::cleanPath(QDir::fromNativeSeparators(targetFolder));
    if (folder.isEmpty() || !QDir(folder).exists())
        return -1;

    const QString timestamp = QDateTime::currentDateTime().toString("yyyyMMdd-hhmmss");
    QString sourceName;
    const int sourceId = createSearchResultsCatalog(timestamp, &sourceName);

    // Target: an actual catalog whose root is the chosen folder, under the same
    // "Search Results" device as the results catalog (BKP-F37). It is filled by the
    // target refresh of the run.
    const int holderId = collection->getOrCreateHolderDevice(
        Collection::SEARCH_RESULTS_DEVICE_PARAMETER, tr("Search Results"));
    Device *target = new Device();
    target->generateDeviceID();
    target->type     = "Catalog";
    target->name     = (move ? tr("Results Archive") : tr("Results Backup")) + "_" + timestamp;
    target->groupID  = 1;
    target->parentID = holderId;
    target->path     = folder;
    target->catalog->generateID();
    target->externalID = target->catalog->ID;
    target->insertDevice();
    target->catalog->name             = target->name;
    target->catalog->filePath         = collection->folder + "/" + target->name + ".idx";
    target->catalog->sourcePath       = folder;
    target->catalog->fileType         = "All";
    target->catalog->includeSubDir    = true;
    target->catalog->includeHidden    = true;    // the copies are whatever was found, hidden or not
    target->catalog->includeSymblinks = false;
    target->catalog->isFullDevice     = false;
    target->catalog->includeMetadata  = Catalog::METADATA_NONE;
    target->catalog->includeChecksum  = Catalog::CHECKSUM_NONE;
    target->catalog->appVersion       = currentVersion;
    target->catalog->insertCatalog();
    target->catalog->saveCatalogToFile(collection->databaseMode, collection->folder);
    collection->saveDeviceTableToFile();
    const QString targetName = target->name;
    const int     targetId   = target->ID;
    delete target;

    // The link: Skip, Include empty off, strictCopy on, Catalog mode (BKP-F42, BKP-F32)
    BackupMappingManager manager(m_connectionName);
    // getAllMappingIds() lists Backup links only: list every type to find the new one.
    const MappingFilter allTypes(MappingFilter::None, -1, QStringLiteral("All"));
    const QList<int> before = manager.getFilteredMappingIds(allTypes);
    if (!manager.createMapping(sourceName + QStringLiteral(" -> ") + targetName,
                               move ? kResultsArchiveType : kResultsCopyType,
                               sourceId, targetId, true, QStringLiteral("Skip"), false, false,
                               flat)) {
        refreshDeviceList();
        return -1;
    }
    int mappingId = -1;
    for (int id : manager.getFilteredMappingIds(allTypes))
        if (!before.contains(id) && id > mappingId)
            mappingId = id;
    collection->saveMappingTableToFile();
    if (deleteWhenDone && mappingId >= 0)
        m_resultsAutoDeleteIds.insert(mappingId);
    // Remember where each result comes from, for the end of the move (SRS-F17)
    if (move) {
        QHash<QString, QList<int>> &origins = m_movedResultsOrigins[sourceId];
        origins.clear();
        m_movedResultsSearchRun[sourceId] = m_searchRun;
        const QList<int> rows = batchResultRows();
        for (int i : rows)
            origins[searchObject->filePaths.value(i) + "/" + searchObject->fileNames.value(i)]
                .append(searchObject->fileCatalogIDs.value(i));
    }

    refreshDeviceList();
    emit backupMappingsChanged();
    return mappingId;
}
//----------------------------------------------------------------------
void AppManager::removeFilesFromCatalogs(const QHash<int, QStringList> &pathsByCatalog, bool folders)
{
    if (pathsByCatalog.isEmpty())
        return;
    // Device rows of each catalog; archived catalogs are left unchanged (DAR-C9)
    QHash<int, QList<int>> deviceIds;
    for (const Device::DeviceTreeNode &n : Device::loadDeviceTree(m_connectionName))
        if (n.type == QLatin1String("Catalog") && !n.isArchived
            && pathsByCatalog.contains(n.externalId))
            deviceIds[n.externalId].append(n.id);
    if (deviceIds.isEmpty())
        return;

    for (auto it = deviceIds.cbegin(); it != deviceIds.cend(); ++it) {
        bool removed = false;
        for (int deviceId : it.value()) {
            Device device;
            device.ID = deviceId;
            device.loadDevice(m_connectionName);
            if (!removed) {   // once per catalog
                const QStringList paths = pathsByCatalog.value(it.key());
                bool ok = true;
                if (folders) {
                    for (const QString &path : paths)
                        ok = device.catalog->removeFolder(path, collection->databaseMode, collection->folder) && ok;
                } else {
                    ok = device.catalog->removeFiles(paths, collection->databaseMode, collection->folder);
                }
                if (!ok)
                    qWarning() << "AppManager::removeFilesFromCatalogs: catalog" << it.key()
                               << "was not fully updated";
                removed = true;
            }
            device.updateParentsNumbers();
        }
    }
    collection->saveDeviceTableToFile();
    if (selectedDevice && selectedDevice->ID > 0)
        selectedDevice->loadDevice(m_connectionName);   // its totals may have changed
    reloadDeviceListModel();
}
//----------------------------------------------------------------------
void AppManager::removeResultsFromCatalogs(const QList<int> &rows, const QSet<QString> &gonePaths)
{
    // Every row of a file that is gone: a file found in two catalogs leaves both
    QHash<int, QStringList> pathsByCatalog;
    for (int i : rows) {
        const QString path = searchObject->filePaths.value(i) + "/" + searchObject->fileNames.value(i);
        const int catalogId = searchObject->fileCatalogIDs.value(i);
        if (catalogId > 0 && gonePaths.contains(path))
            pathsByCatalog[catalogId].append(path);
    }
    removeFilesFromCatalogs(pathsByCatalog);

    QList<int> goneRows;
    for (int i : rows)
        if (gonePaths.contains(searchObject->filePaths.value(i) + "/" + searchObject->fileNames.value(i)))
            goneRows.append(i);
    removeSearchResultLines(goneRows);
}
//----------------------------------------------------------------------
void AppManager::removeSearchResult(const QString &fullPath, int catalogId)
{
    removeSearchResultLines([&](const QString &path, int id) {
        return id == catalogId && path == fullPath;
    });
}
//----------------------------------------------------------------------
void AppManager::removeSearchResultLines(const std::function<bool(const QString &, int)> &isGone)
{
    if (!searchObject)
        return;
    QList<int> rows;
    for (int i = 0; i < searchObject->fileNames.size(); ++i)
        if (isGone(searchObject->filePaths.value(i) + "/" + searchObject->fileNames.value(i),
                   searchObject->fileCatalogIDs.value(i)))
            rows.append(i);
    removeSearchResultLines(rows);
}
//----------------------------------------------------------------------
void AppManager::removeSearchResultLines(const QList<int> &rows)
{
    // Not while a search fills the results
    if (rows.isEmpty() || !searchObject || !m_searchSortModel || m_searchIsRunning)
        return;
    // Ticks are kept as rows: the ones that stay move up (SRS-F27)
    QList<int> ticked;
    for (int row : m_searchSortModel->tickedSourceRows()) {
        const auto it = std::lower_bound(rows.cbegin(), rows.cend(), row);
        if (it == rows.cend() || *it != row)
            ticked.append(row - int(it - rows.cbegin()));
    }
    emit searchResultsAboutToBeRemoved();
    searchObject->removeResults(rows);
    m_searchSortModel->setTickedSourceRows(ticked);
    emit searchCatalogsFoundChanged();
    emit searchResultsRemoved();
}
//----------------------------------------------------------------------
void AppManager::removeMovedFilesFromCatalogs(const BackupReport &report)
{
    const QHash<QString, QList<int>> origins = m_movedResultsOrigins.value(m_backupSourceDevice.ID);
    if (origins.isEmpty())
        return;
    QHash<int, QStringList> pathsByCatalog;
    QSet<QString> gone;
    const auto add = [&](const DifferenceFileEntry &e) {
        const QString path = e.folderPath + "/" + e.fileName;
        // Copied, but the original could not be deleted: still listed
        if (!origins.contains(path) || QFileInfo::exists(path))
            return;
        gone.insert(path);
        for (int catalogId : origins.value(path))
            if (catalogId > 0)
                pathsByCatalog[catalogId].append(path);
    };
    for (const DifferenceFileEntry &e : report.moved)    add(e);
    for (const DifferenceFileEntry &e : report.renamed)  add(e);
    for (const RenamedCopy &r : report.renamedCopies)    add(r.entry);
    removeFilesFromCatalogs(pathsByCatalog);
    // Only if the results on screen are still the ones that were moved (SRS-F31)
    if (m_movedResultsSearchRun.value(m_backupSourceDevice.ID, -1) == m_searchRun)
        removeSearchResultLines([&](const QString &path, int id) {
            return gone.contains(path) && origins.value(path).contains(id);
        });
}
//----------------------------------------------------------------------
int AppManager::batchMoveSearchResultsToTrash()
{
    if (!searchObject || searchObject->fileNames.isEmpty())
        return 0;
    // Folders-only results list folders: never trashed or deleted from here (SRS-F20)
    if (searchObject->searchOnFolderCriteria && searchObject->showFoldersOnly)
        return 0;
    int count = 0;
    const QList<int> rows = batchResultRows();
    QSet<QString> gonePaths;
    for (int i : rows) {
        QString path = searchObject->filePaths.value(i) + "/" + searchObject->fileNames.value(i);
        if (QFile::moveToTrash(path)) {
            ++count;
            gonePaths.insert(path);
        }
    }
    removeResultsFromCatalogs(rows, gonePaths);
    return count;
}
//----------------------------------------------------------------------
int AppManager::batchDeleteSearchResults()
{
    // The authoritative gate. The QML binding that greys the action out is only
    // its visual expression: a caller that forgot the binding would otherwise
    // delete files the user never permitted.
    if (!getAllowFileDeletion()) {
        qWarning() << "AppManager::batchDeleteSearchResults: refused, file deletion is not enabled";
        return 0;
    }
    if (!searchObject || searchObject->fileNames.isEmpty())
        return 0;
    // Folders-only results list folders: never trashed or deleted from here (SRS-F20)
    if (searchObject->searchOnFolderCriteria && searchObject->showFoldersOnly)
        return 0;
    int count = 0;
    const QList<int> rows = batchResultRows();
    QSet<QString> gonePaths;
    for (int i : rows) {
        QString path = searchObject->filePaths.value(i) + "/" + searchObject->fileNames.value(i);
        if (QFile::remove(path)) {
            ++count;
            gonePaths.insert(path);
        }
    }
    removeResultsFromCatalogs(rows, gonePaths);
    return count;
}
//----------------------------------------------------------------------
bool AppManager::canOpenWithApplication() const
{
    return !isFlatpak() || flatpakCanStartHostApplications();
}
//----------------------------------------------------------------------
bool AppManager::canPickApplicationFile() const
{
    return !isFlatpak();
}
//----------------------------------------------------------------------
QStringList AppManager::openWithApplications() const
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    return settings.value(kOpenWithApplicationsKey).toStringList();
}
//----------------------------------------------------------------------
void AppManager::removeOpenWithApplication(const QString &command)
{
    QStringList applications = openWithApplications();
    applications.removeAll(command);
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    if (applications.isEmpty())
        settings.remove(kOpenWithApplicationsKey);
    else
        settings.setValue(kOpenWithApplicationsKey, applications);
}
//----------------------------------------------------------------------
// The file results as distinct full paths; empty for folders-only results (SRS-F21).
static QStringList searchResultFilePaths(const Search *search, const QList<int> &rows)
{
    QStringList paths;
    if (!search || (search->searchOnFolderCriteria && search->showFoldersOnly))
        return paths;
    for (int i : rows)
        paths << search->filePaths.value(i) + "/" + search->fileNames.value(i);
    paths.removeDuplicates();   // the same file can be listed by two catalogs
    return paths;
}
//----------------------------------------------------------------------
QVariantMap AppManager::openWithFileCounts() const
{
    const QStringList paths = searchResultFilePaths(searchObject, batchResultRows());
    int available = 0;
    for (const QString &path : paths) {
        if (QFileInfo(path).isFile())
            ++available;
    }
    return { { "total", int(paths.size()) }, { "available", available } };
}
//----------------------------------------------------------------------
QString AppManager::openSearchResultsWith(const QString &command)
{
    const QString entry = command.trimmed();
    if (entry.isEmpty() || !canOpenWithApplication())
        return QStringLiteral("not-started");

    QStringList files;
    const QStringList paths = searchResultFilePaths(searchObject, batchResultRows());
    for (const QString &path : paths) {
        if (QFileInfo(path).isFile())
            files << path;
    }
    if (files.isEmpty())
        return QStringLiteral("no-files");

    // A program file is taken whole, as its path may hold spaces; anything else is a
    // command with optional arguments. No shell is involved (SRS-C9).
    QString program;
    QStringList arguments;
    if (QFileInfo::exists(entry)) {
        program = entry;
    } else {
        arguments = QProcess::splitCommand(entry);
        if (arguments.isEmpty())
            return QStringLiteral("not-started");
        program = arguments.takeFirst();
    }

#ifdef Q_OS_MACOS
    // An application bundle is a folder: macOS starts it through "open".
    if (program.endsWith(QLatin1String(".app"))) {
        if (!QFileInfo::exists(program))
            return QStringLiteral("not-started");
        arguments = QStringList{QStringLiteral("-a"), program};
        program = QStringLiteral("/usr/bin/open");
    }
#endif

    if (isFlatpak()) {
        // flatpak-spawn starts even when the host has no such program: check first.
        QProcess check;
        check.start(QStringLiteral("flatpak-spawn"),
                    {"--host", "sh", "-c", "command -v \"$1\"", "sh", program});
        if (!check.waitForFinished(5000) || check.exitStatus() != QProcess::NormalExit
            || check.exitCode() != 0)
            return QStringLiteral("not-started");
        arguments.prepend(program);
        arguments.prepend(QStringLiteral("--host"));
        program = QStringLiteral("flatpak-spawn");
    }

    arguments += files;
    const QProcessEnvironment env = externalApplicationEnvironment();
    if (!commandLineFits(program, arguments, env))
        return QStringLiteral("too-many");

    QProcess process;
    process.setProgram(program);
    process.setArguments(arguments);
    process.setProcessEnvironment(env);
    if (!process.startDetached())
        return QStringLiteral("not-started");

    // Remember it, most recent first (SRS-F22)
    QStringList applications = openWithApplications();
    applications.removeAll(entry);
    applications.prepend(entry);
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    settings.setValue(kOpenWithApplicationsKey, applications);
    return QString();
}
//----------------------------------------------------------------------
QVariantMap AppManager::batchVerifyChecksums()
{
    int total = 0, matched = 0, mismatched = 0, calculated = 0, errors = 0;

    if (searchObject) {
        const QSet<int> archivedIds = archivedCatalogIds();   // calculated, not saved (DAR-C9)
        const QList<int> rows = batchResultRows();
        for (int i : rows) {
            ++total;
            const QString &fileName  = searchObject->fileNames[i];
            const QString &folder    = searchObject->filePaths[i];
            const QString  filePath  = folder + "/" + fileName;
            const int      catalogId = searchObject->fileCatalogIDs.value(i, -1);
            const QString  stored    = searchObject->checksumSha256s.value(i);

            if (!QFileInfo::exists(filePath)) { ++errors; continue; }

            QString actual = FileChecksum::calculateChecksum(filePath, QCryptographicHash::Sha256);
            if (actual.isEmpty()) { ++errors; continue; }

            if (stored.isEmpty()) {
                if (catalogId > 0 && !archivedIds.contains(catalogId))
                    FileChecksum::updateFileChecksum(m_connectionName,
                                                    catalogId, fileName, folder, actual, "SHA256");
                ++calculated;
            } else {
                actual == stored ? ++matched : ++mismatched;
            }
        }
    }

    QVariantMap result;
    result["total"]      = total;
    result["matched"]    = matched;
    result["mismatched"] = mismatched;
    result["calculated"] = calculated;
    result["errors"]     = errors;
    return result;
}
//----------------------------------------------------------------------
QVariantMap AppManager::batchGetMetadata()
{
    int total = 0, updated = 0, skipped = 0, errors = 0;

    if (searchObject) {
        const QSet<int> archivedIds = archivedCatalogIds();   // read-only (DAR-C9)
        const QList<int> rows = batchResultRows();
        for (int i : rows) {
            ++total;
            const QString &fileName  = searchObject->fileNames[i];
            const QString &folder    = searchObject->filePaths[i];
            const QString  filePath  = folder + "/" + fileName;
            const int      catalogId = searchObject->fileCatalogIDs.value(i, -1);

            if (!QFileInfo::exists(filePath)) { ++errors; continue; }
            if (catalogId <= 0 || archivedIds.contains(catalogId)) { ++skipped; continue; }

            QVariantMap metadata = FileMetadata::extractMetadata(filePath, Catalog::METADATA_MEDIA_EXTENDED);
            if (metadata.isEmpty())           { ++skipped; continue; }

            if (FileMetadata::updateFileMetadata(m_connectionName,
                                                catalogId, fileName, folder, metadata))
                ++updated;
            else
                ++errors;
        }
    }

    QVariantMap result;
    result["total"]   = total;
    result["updated"] = updated;
    result["skipped"] = skipped;
    result["errors"]  = errors;
    return result;
}
//----------------------------------------------------------------------
bool AppManager::moveFileToTrash(const QString &fullPath, int catalogId)
{
    if (!QFile::moveToTrash(fullPath))
        return false;
    if (catalogId > 0)
        removeFilesFromCatalogs({ { catalogId, { fullPath } } });
    return true;
}
//----------------------------------------------------------------------
bool AppManager::moveFolderToTrash(const QString &folderPath, int catalogId)
{
    if (!QFile::moveToTrash(folderPath))
        return false;
    if (catalogId > 0)
        removeFilesFromCatalogs({ { catalogId, { folderPath } } }, true);
    return true;
}
//----------------------------------------------------------------------
bool AppManager::deleteSingleFile(const QString &fullPath, int catalogId)
{
    // The authoritative gate — see batchDeleteSearchResults(). Both Explore and
    // Search Results reach permanent deletion through here.
    if (!getAllowFileDeletion()) {
        qWarning() << "AppManager::deleteSingleFile: refused, file deletion is not enabled";
        return false;
    }
    if (!QFile::remove(fullPath))
        return false;
    if (catalogId > 0)
        removeFilesFromCatalogs({ { catalogId, { fullPath } } });
    return true;
}
//----------------------------------------------------------------------
bool AppManager::catalogIncludesExtendedMetadata(int catalogId)
{
    Catalog catalog;
    catalog.ID = catalogId;
    catalog.setConnectionName(m_connectionName);
    catalog.loadCatalog();
    return catalog.includeMetadata.contains("Extended");
}
//----------------------------------------------------------------------
// Any metadata setting other than none shows the Explore metadata columns,
// as K2's Explore file list does (SpecExplore EXP-F17).
bool AppManager::catalogIncludesMetadata(int catalogId)
{
    Catalog catalog;
    catalog.ID = catalogId;
    catalog.setConnectionName(m_connectionName);
    catalog.loadCatalog();
    return catalog.includeMetadata != Catalog::METADATA_NONE;
}
//----------------------------------------------------------------------
QString AppManager::getFileMetadataJson(int catalogId, const QString &fileName, const QString &folderPath)
{
    return Catalog::getFileMetadataJson(catalogId, fileName, folderPath, m_connectionName);
}
//----------------------------------------------------------------------
QVariantList AppManager::getFileMetadataParsedFields(int catalogId, const QString &fileName, const QString &folderPath)
{
    QString json = Catalog::getFileMetadataJson(catalogId, fileName, folderPath, m_connectionName);
    if (json.isEmpty())
        return {};

    QJsonParseError err;
    QJsonDocument doc = QJsonDocument::fromJson(json.toUtf8(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject())
        return {};

    const auto pairs = FileMetadata::parseExtendedMetadataFields(doc.object());
    QVariantList result;
    result.reserve(pairs.size());
    for (const auto &p : pairs) {
        QVariantMap row;
        row["label"] = p.first;
        row["value"] = p.second;
        result.append(row);
    }
    return result;
}
//----------------------------------------------------------------------
QString AppManager::calculateAndSaveChecksum(const QString &filePath, const QString &fileName, const QString &folderPath, int catalogId)
{
    if (!QFileInfo::exists(filePath))
        return QString();
    QString checksum = FileChecksum::calculateChecksum(filePath, QCryptographicHash::Sha256);
    // Shown but not saved for an archived catalog (DAR-C9)
    if (!checksum.isEmpty() && catalogId > 0 && !archivedCatalogIds().contains(catalogId))
        FileChecksum::updateFileChecksum(m_connectionName, catalogId, fileName, folderPath, checksum, "SHA256");
    return checksum;
}
//----------------------------------------------------------------------
QString AppManager::verifyFileChecksum(const QString &filePath, const QString &expectedChecksum)
{
    auto result = FileChecksum::verifyChecksum(filePath, expectedChecksum, QCryptographicHash::Sha256);
    if (!result.success)
        return "error:" + result.errorMessage;
    return result.match ? "match" : "mismatch:" + result.actualChecksum;
}
//----------------------------------------------------------------------
QString AppManager::calculateChecksumMd5(const QString &filePath)
{
    // Calculated on demand only, never stored (SpecCatalogChecksum CKS-C1)
    if (!QFileInfo::exists(filePath))
        return QString();
    return FileChecksum::calculateChecksum(filePath, QCryptographicHash::Md5);
}
//----------------------------------------------------------------------
QVariantList AppManager::getSearchHistory() const
{
    QVariantList result;
    // One lookup per distinct device rather than per row: a long history is
    // usually a handful of devices searched repeatedly.
    QHash<int, QString> deviceNameById;
    const QList<QVariantMap> rows = collection->loadSearchHistory();
    for (const QVariantMap &row : rows) {
        QStringList parts;

        // ── File name ──────────────────────────────────────────────────────
        if (row.value(QStringLiteral("text_checked")).toBool()) {
            QString phrase = row.value(QStringLiteral("text_phrase")).toString();
            QString criteria = row.value(QStringLiteral("text_criteria")).toString();
            if (!phrase.isEmpty()) {
                // A multi-term phrase holds its terms joined with '\n'. The
                // delegate is a single line, so quote each term and join them
                // with ", " — a newline must never reach it. A single-term
                // phrase renders exactly as it always has.
                QString item = quoteSearchTerms(phrase);
                // "with" and "in" hold internal constants; rows saved before
                // those constants hold the label itself, shown as stored. The
                // labels are the search form's, translated in its context.
                QStringList options;
                if      (criteria == Search::TEXT_CRITERIA_EXACT_PHRASE) criteria = QCoreApplication::translate("PageSearchForm", "Exact Phrase");
                else if (criteria == Search::TEXT_CRITERIA_BEGINS_WITH)  criteria = QCoreApplication::translate("PageSearchForm", "Begins With");
                else if (criteria == Search::TEXT_CRITERIA_ANY_WORD)     criteria = QCoreApplication::translate("PageSearchForm", "Any Word");
                else if (criteria == Search::TEXT_CRITERIA_REGEX)        criteria = QCoreApplication::translate("PageSearchForm", "Regex");
                else if (criteria == Search::TEXT_CRITERIA_ALL_WORDS)    criteria.clear();
                if (!criteria.isEmpty() && criteria != QLatin1String("All Words"))
                    options << criteria;
                QString searchIn = row.value(QStringLiteral("text_search_in")).toString();
                if      (searchIn == Search::SEARCH_IN_FILE_NAMES)        searchIn = QCoreApplication::translate("PageSearchForm", "File names only");
                else if (searchIn == Search::SEARCH_IN_FILES_AND_FOLDERS) searchIn = QCoreApplication::translate("PageSearchForm", "File names or Folder paths");
                else if (searchIn == Search::SEARCH_IN_FOLDER_PATH)       searchIn = QCoreApplication::translate("PageSearchForm", "Folder path only");
                if (!searchIn.isEmpty())
                    options << searchIn;
                if (!options.isEmpty())
                    item += QLatin1String(" (") + options.join(QLatin1String(", ")) + QLatin1Char(')');
                parts << item;
            }
            if (row.value(QStringLiteral("case_sensitive")).toBool())
                parts << tr("Case sensitive");
            QString exclude = row.value(QStringLiteral("text_exclude")).toString();
            if (!exclude.isEmpty())
                parts << tr("Exclude: %1").arg(quoteSearchTerms(exclude));
        }

        // ── File criteria ──────────────────────────────────────────────────
        if (row.value(QStringLiteral("file_criteria_checked")).toBool()) {
            if (row.value(QStringLiteral("file_type_checked")).toBool())
                parts << tr("Type: %1").arg(row.value(QStringLiteral("file_type")).toString());
            if (row.value(QStringLiteral("file_size_checked")).toBool())
                parts << tr("Size: %1 %2 – %3 %4")
                          .arg(row.value(QStringLiteral("file_size_min")).toString(), row.value(QStringLiteral("file_size_min_unit")).toString(),
                               row.value(QStringLiteral("file_size_max")).toString(), row.value(QStringLiteral("file_size_max_unit")).toString());
            if (row.value(QStringLiteral("date_modified_checked")).toBool())
                parts << tr("Date: %1 – %2")
                          .arg(row.value(QStringLiteral("date_modified_min")).toString(), row.value(QStringLiteral("date_modified_max")).toString());
        }

        // ── Metadata ───────────────────────────────────────────────────────
        if (row.value(QStringLiteral("metadata_checked")).toBool())
            parts << tr("Metadata");

        // ── Duplicates ─────────────────────────────────────────────────────
        if (row.value(QStringLiteral("duplicates_checked")).toBool()) {
            QStringList dup;
            if (row.value(QStringLiteral("duplicates_name")).toBool()) dup << tr("Name");
            if (row.value(QStringLiteral("duplicates_size")).toBool()) dup << tr("Size");
            if (row.value(QStringLiteral("duplicates_date_modified")).toBool()) dup << tr("Date");
            if (row.value(QStringLiteral("duplicates_checksum")).toBool()) dup << tr("Checksum");
            parts << tr("Duplicates: %1").arg(dup.isEmpty() ? QStringLiteral("–") : dup.join(QLatin1String(", ")));
        }

        // ── Differences ────────────────────────────────────────────────────
        if (row.value(QStringLiteral("differences_checked")).toBool())
            parts << tr("Differences");

        // ── Folder criteria ────────────────────────────────────────────────
        if (row.value(QStringLiteral("folder_criteria_checked")).toBool()) {
            if (row.value(QStringLiteral("show_folders")).toBool()) parts << tr("Folders only");
            if (row.value(QStringLiteral("tag_checked")).toBool()) {
                QString tag = row.value(QStringLiteral("tag")).toString();
                parts << (tag.isEmpty() ? tr("Tag") : tr("Tag: %1").arg(tag));
            }
        }

        // Device the search was run against (SpecSelection.md SEL-F2). Only the
        // stored id comes from the history row; the name is resolved through the
        // ordinary Device accessor rather than by joining the device table here
        // (SEL-C5). Empty means "all devices" — QML supplies the wording, so no
        // new translatable string is introduced (SEL-C4).
        QString deviceName;
        const QString storedIds = row.value(QStringLiteral("selected_device_ID_list")).toString();
        const int scopeId = storedIds.section(QLatin1Char(','), 0, 0).toInt();
        if (scopeId > 0) {
            auto cached = deviceNameById.constFind(scopeId);
            if (cached != deviceNameById.constEnd()) {
                deviceName = cached.value();
            } else {
                Device dev;
                dev.setConnectionName(m_connectionName);
                dev.ID = scopeId;
                dev.loadDevice(m_connectionName);
                deviceName = dev.name;
                deviceNameById.insert(scopeId, deviceName);
            }
        }

        QVariantMap entry;
        entry["dateTime"]   = row.value(QStringLiteral("date_time")).toString();
        entry["deviceName"] = deviceName;
        entry["summary"]    = parts.join(QLatin1String("  |  "));
        result.append(entry);
    }
    return result;
}
//----------------------------------------------------------------------
QVariantMap AppManager::restoreSearchHistory(const QString &dateTime)
{
    if (!searchObject)
        return {};
    searchObject->searchDateTime = dateTime;
    searchObject->loadSearchHistoryCriteria(m_connectionName);
    return searchObject->properties();
}
//----------------------------------------------------------------------
void AppManager::clearSearchHistory()
{
    collection->clearSearchHistory(m_connectionName);
}
//----------------------------------------------------------------------
void AppManager::keepLastSearchHistory(int count)
{
    collection->keepLastSearchHistory(count, m_connectionName);
}
//----------------------------------------------------------------------
QStringList AppManager::getTagNames() const
{
    collection->loadTagFileToTable();
    Tag tag;
    tag.loadFromDatabase(m_connectionName);
    QStringList result;
    for (const QString &name : tag.tagNames())
        if (!result.contains(name))
            result << name;
    result.sort();
    return result;
}
//----------------------------------------------------------------------
QVariantList AppManager::getTagEntries(const QString &filterName) const
{
    collection->loadTagFileToTable();
    Tag tagModel;
    tagModel.loadFromDatabase(m_connectionName, filterName);
    QVariantList result;
    for (int i = 0; i < tagModel.rowCount(); ++i) {
        QModelIndex idx = tagModel.index(i, 0);
        QVariantMap entry;
        entry[QStringLiteral("tagId")]  = tagModel.data(idx, Tag::IdRole);
        entry[QStringLiteral("name")]   = tagModel.data(idx, Tag::NameRole);
        entry[QStringLiteral("folder")] = tagModel.data(idx, Tag::FolderRole);
        result << entry;
    }
    return result;
}
//----------------------------------------------------------------------
bool AppManager::createTag(const QString &name, const QString &path)
{
    bool ok = collection->createTag(name, path, QString(), QDateTime::currentDateTime());
    if (ok) emit tagsChanged();
    return ok;
}
//----------------------------------------------------------------------
bool AppManager::deleteTag(int tagID)
{
    bool ok = collection->deleteTag(tagID);
    if (ok) emit tagsChanged();
    return ok;
}
//----------------------------------------------------------------------
QVariantMap AppManager::getStatisticsData(const QString &source, const QString &dataType, const QString &startDate) const
{
    collection->loadStatisticsDeviceFileToTable();

    QDateTime dt;
    if (!startDate.isEmpty())
        dt = QDateTime::fromString(startDate, "yyyy-MM-dd");

    StatChartData data = Statistics::getChartData(
        m_connectionName,
        selectedDevice->ID,
        selectedDevice->type,
        source,
        dataType,
        dt
    );

    auto toVarList = [](const QList<StatPoint> &pts) {
        QVariantList list;
        list.reserve(pts.size());
        for (const auto &p : pts) {
            QVariantMap m;
            m[QStringLiteral("x")] = p.msecsSinceEpoch;
            m[QStringLiteral("y")] = p.value;
            list << m;
        }
        return list;
    };

    QVariantMap result;
    result[QStringLiteral("series1")]     = toVarList(data.series1);
    result[QStringLiteral("series2")]     = toVarList(data.series2);
    result[QStringLiteral("series3")]     = toVarList(data.series3);
    result[QStringLiteral("loadSeries1")] = data.loadSeries1;
    result[QStringLiteral("loadSeries2")] = data.loadSeries2;
    result[QStringLiteral("loadSeries3")] = data.loadSeries3;
    result[QStringLiteral("maxValue")]    = data.maxValue;
    result[QStringLiteral("unitKey")]     = data.unitKey;
    result[QStringLiteral("deviceName")]  = selectedDevice->name;
    result[QStringLiteral("hasData")]     = !data.series1.isEmpty();
    return result;
}
//----------------------------------------------------------------------
QString AppManager::getStatisticsSetting(const QString &key) const
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    return settings.value("Statistics/" + key).toString();
}
//----------------------------------------------------------------------
void AppManager::setStatisticsSetting(const QString &key, const QVariant &value)
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    settings.setValue("Statistics/" + key, value);
    settings.sync();
}
//----------------------------------------------------------------------
// Persisted table column widths, in the collection settings file
// (SpecCardsAndTables CDT-F12 / CDT-C9). A missing, non-numeric or
// non-positive value reads as 0, meaning "use the built-in default"; 0 is never
// written, because a zero width is how K3 hides a column.
int AppManager::getColumnWidthSetting(const QString &key) const
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    bool ok = false;
    const int width = settings.value(key).toInt(&ok);
    return (ok && width > 0) ? width : 0;
}
//----------------------------------------------------------------------
void AppManager::setColumnWidthSetting(const QString &key, int width)
{
    if (width <= 0)
        return;
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    settings.setValue(key, width);
}
//----------------------------------------------------------------------
// K2's Explore splitter keys, shared so a division set in one version shows in
// the other (EXP-F34). Read and written as QSize, the form K2 uses (EXP-C27).
// Empty unless both are present, K2's restore rule.
QVariantList AppManager::getExploreSplitterWidths() const
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    const int tree  = settings.value("Explore/ExploreSplitterWidget1Size").toSize().width();
    const int files = settings.value("Explore/ExploreSplitterWidget2Size").toSize().width();
    if (tree <= 0 || files <= 0)
        return {};
    return { tree, files };
}
//----------------------------------------------------------------------
void AppManager::setExploreSplitterSizes(int treeWidth, int treeHeight, int filesWidth, int filesHeight)
{
    if (treeWidth <= 0 || filesWidth <= 0)
        return;
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    settings.setValue("Explore/ExploreSplitterWidget1Size", QSize(treeWidth, treeHeight));
    settings.setValue("Explore/ExploreSplitterWidget2Size", QSize(filesWidth, filesHeight));
}
//----------------------------------------------------------------------
bool AppManager::shouldShowAlphaWarning() const
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    return settings.value("Settings/ShowBetaVersion", true).toBool();
}

void AppManager::setAlphaWarningShown()
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    settings.setValue("Settings/ShowBetaVersion", false);
    settings.sync();
}
//----------------------------------------------------------------------
void AppManager::clearFirstRun()
{
    if (m_firstRun) {
        m_firstRun = false;
        emit firstRunChanged();
    }
}

void AppManager::selectDeviceById(int deviceId)
{
    if (!selectedDevice) {
        selectedDevice = new Device();
    }

    // Only emit signal if the device actually changes
    if (selectedDevice->ID != deviceId) {
        selectedDevice->ID = deviceId;
        if (selectedDevice->ID == 0) selectedDevice->type = "All";

        // Load the row first (single indexed query, synchronous) so that name/path/
        // type are populated before the signal fires. Emitting earlier left bindings
        // on selectedDeviceName/Path/Type reading the *previous* device's values with
        // no later notification, i.e. always one selection behind.
        selectedDevice->loadDevice(m_connectionName);

        QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
        settings.setValue("Selection/SelectedDeviceID", deviceId);

        emit selectedDeviceChanged(deviceId);
    }
}
//----------------------------------------------------------------------
QString AppManager::getDatabaseMode() const
{
    return collection->databaseMode;
}
//----------------------------------------------------------------------
QString AppManager::getCollectionFolder() const
{
    return collection->folder;
}
//----------------------------------------------------------------------
void AppManager::openCollectionMemory(const QString &folder)
{
    collection->folder = folder;

    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    settings.setValue("Settings/databaseMode",  "Memory");
    settings.setValue("LastCollectionFolder",   folder);
    settings.sync();

    if (reconnectToDatabase()) {
        saveToRecentCollections("Memory", folder, QFileInfo(folder).fileName());
        emit databaseConnectionChanged(true, tr("Memory collection opened: %1").arg(QFileInfo(folder).fileName()));
    } else {
        emit databaseConnectionChanged(false, tr("Failed to open Memory collection: %1").arg(lastDatabaseError));
    }
}
//----------------------------------------------------------------------
void AppManager::openCollectionHosted(const QString &hostName, const QString &dbName,
                                      int port, const QString &userName, const QString &password)
{
    // Backstop: never connect to, nor save, a public host (HST-C4, HST-C2)
    if (Database::validateHostname(hostName) == Database::PublicOrInvalid) {
        emit databaseConnectionChanged(false, tr("Invalid hostname."));
        return;
    }

    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    settings.setValue("Settings/databaseMode",    "Hosted");
    settings.setValue("Settings/databaseHostName", hostName);
    settings.setValue("Settings/databaseName",     dbName);
    settings.setValue("Settings/databasePort",     port);
    settings.setValue("Settings/databaseUserName", userName);
    settings.setValue("Settings/databasePassword", password);
    settings.sync();

    if (reconnectToDatabase()) {
        saveToRecentCollections("Hosted", hostName + "/" + dbName, hostName + "/" + dbName,
                                hostName, dbName, port, userName, password);
        emit databaseConnectionChanged(true, tr("Connected: %1/%2").arg(hostName).arg(dbName));
    } else {
        emit databaseConnectionChanged(false, tr("Hosted connection failed: %1").arg(lastDatabaseError));
    }
}
//----------------------------------------------------------------------
QString AppManager::hostedHostCheck(const QString &hostName) const
{
    switch (Database::validateHostname(hostName)) {
    case Database::Localhost:      return QStringLiteral("localhost");
    case Database::PrivateNetwork: return QStringLiteral("private");
    default:                       return QStringLiteral("invalid");
    }
}
//----------------------------------------------------------------------
QVariantList AppManager::getRecentCollections() const
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    int count = qMin(settings.value("Recent/count", 0).toInt(), maxRecentCollections);
    QVariantList result;
    for (int i = 0; i < count; ++i) {
        QVariantMap entry;
        entry["mode"]        = settings.value(QString("Recent/%1/mode").arg(i)).toString();
        entry["path"]        = settings.value(QString("Recent/%1/path").arg(i)).toString();
        QString storedIcon   = settings.value(QString("Recent/%1/iconName").arg(i)).toString();
        if      (storedIcon == "server-database") storedIcon = "network-server-database";
        else if (storedIcon == "network-server")  storedIcon = "network-workgroup";
        entry["iconName"]    = storedIcon;
        entry["hostName"]    = settings.value(QString("Recent/%1/hostName").arg(i)).toString();
        entry["dbName"]      = settings.value(QString("Recent/%1/dbName").arg(i)).toString();
        entry["port"]        = settings.value(QString("Recent/%1/port").arg(i), 3306).toInt();
        entry["userName"]    = settings.value(QString("Recent/%1/userName").arg(i)).toString();
        entry["password"]    = settings.value(QString("Recent/%1/password").arg(i)).toString();

        // Entries written before the name was computed reliably are stored blank;
        // deriving here rather than trusting the stored value means they recover
        // on their own, without the user reopening each collection to repair it.
        // The path is the last resort so a menu line is never empty.
        QString displayName = settings.value(QString("Recent/%1/displayName").arg(i)).toString();
        if (displayName.isEmpty())
            displayName = collectionDisplayName(entry["mode"].toString(), entry["path"].toString(),
                                                entry["hostName"].toString(), entry["dbName"].toString());
        if (displayName.isEmpty())
            displayName = entry["path"].toString();
        entry["displayName"] = displayName;

        result.append(entry);
    }
    return result;
}
//----------------------------------------------------------------------
QString AppManager::collectionDisplayName(const QString &mode, const QString &path,
                                         const QString &hostName, const QString &dbName)
{
    // QDir::dirName(), not QFileInfo::fileName(): the latter returns an empty
    // string for a path that ends with a separator, which is how a collection
    // folder arrives from some of the write paths. cleanPath() first, because
    // dirName() is empty in turn for a doubled separator; and an empty path is
    // returned as such, since QDir("").dirName() is "." rather than nothing.
    if (mode == "Memory") {
        if (path.isEmpty()) return QString();
        return QDir(QDir::cleanPath(path)).dirName();
    }
    if (mode == "File")   return QFileInfo(path).fileName();
    if (mode == "Hosted") return hostName + "/" + dbName;
    return QString();
}
//----------------------------------------------------------------------
QString AppManager::getCurrentCollectionDisplayName() const
{
    QString mode = getDatabaseMode();
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    // The collection fields are repopulated by Database::initialize() on every
    // connection, so they are current even when the settings file is not; the
    // persisted keys are the fallback for values never set this session.
    QString path, host, name;
    if (mode == "Memory") {
        path = collection->folder;
        if (path.isEmpty()) path = settings.value("LastCollectionFolder").toString();
    } else if (mode == "File") {
        path = collection->databaseFilePath;
        if (path.isEmpty()) path = settings.value("Settings/DatabaseFilePath").toString();
    } else if (mode == "Hosted") {
        host = collection->databaseHostName;
        name = collection->databaseName;
        if (host.isEmpty()) host = settings.value("Settings/databaseHostName").toString();
        if (name.isEmpty()) name = settings.value("Settings/databaseName").toString();
    }
    return collectionDisplayName(mode, path, host, name);
}
//----------------------------------------------------------------------
QString AppManager::getCurrentCollectionIconName() const
{
    QString mode = getDatabaseMode();
    if (mode == "Memory") return "folder";
    if (mode == "File")   return "network-server-database";
    return "network-workgroup";
}
//----------------------------------------------------------------------
void AppManager::openRecentCollection(const QVariantMap &entry)
{
    QString mode = entry["mode"].toString();
    if (mode == "Memory") {
        openCollectionMemory(entry["path"].toString());
    } else if (mode == "File") {
        setDatabaseFilePath(entry["path"].toString());
    } else if (mode == "Hosted") {
        openCollectionHosted(entry["hostName"].toString(),
                             entry["dbName"].toString(),
                             entry["port"].toInt(),
                             entry["userName"].toString(),
                             entry["password"].toString());
    }
}
//----------------------------------------------------------------------
void AppManager::saveToRecentCollections(const QString &mode, const QString &path,
                                         const QString &displayName,
                                         const QString &hostName, const QString &dbName,
                                         int port, const QString &userName, const QString &password)
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    int count = qMin(settings.value("Recent/count", 0).toInt(), maxRecentCollections);

    // Load existing entries
    QVariantList existing;
    for (int i = 0; i < count; ++i) {
        QVariantMap e;
        e["mode"]        = settings.value(QString("Recent/%1/mode").arg(i)).toString();
        e["path"]        = settings.value(QString("Recent/%1/path").arg(i)).toString();
        e["displayName"] = settings.value(QString("Recent/%1/displayName").arg(i)).toString();
        e["iconName"]    = settings.value(QString("Recent/%1/iconName").arg(i)).toString();
        e["hostName"]    = settings.value(QString("Recent/%1/hostName").arg(i)).toString();
        e["dbName"]      = settings.value(QString("Recent/%1/dbName").arg(i)).toString();
        e["port"]        = settings.value(QString("Recent/%1/port").arg(i), 3306).toInt();
        e["userName"]    = settings.value(QString("Recent/%1/userName").arg(i)).toString();
        e["password"]    = settings.value(QString("Recent/%1/password").arg(i)).toString();
        existing.append(e);
    }

    // Remove any existing entry with the same path (dedup)
    for (int i = existing.size() - 1; i >= 0; --i) {
        if (existing[i].toMap()["path"].toString() == path)
            existing.removeAt(i);
    }

    // Build and prepend new entry
    QString iconName = (mode == "Memory") ? "folder"
                     : (mode == "File")   ? "network-server-database"
                                          : "network-workgroup";
    // Computed here, not taken on trust: a caller passing an empty name must not
    // be able to freeze it into the settings file (SpecCollectionIdentity.md CID-C4).
    QString name = collectionDisplayName(mode, path, hostName, dbName);
    if (name.isEmpty())
        name = displayName.isEmpty() ? path : displayName;

    QVariantMap newEntry;
    newEntry["mode"]        = mode;
    newEntry["path"]        = path;
    newEntry["displayName"] = name;
    newEntry["iconName"]    = iconName;
    newEntry["hostName"]    = hostName;
    newEntry["dbName"]      = dbName;
    newEntry["port"]        = port;
    newEntry["userName"]    = userName;
    newEntry["password"]    = password;
    existing.prepend(newEntry);

    // Trim to the list size
    while (existing.size() > maxRecentCollections)
        existing.removeLast();

    // Persist
    settings.setValue("Recent/count", existing.size());
    for (int i = 0; i < existing.size(); ++i) {
        QVariantMap e = existing[i].toMap();
        settings.setValue(QString("Recent/%1/mode").arg(i),        e["mode"]);
        settings.setValue(QString("Recent/%1/path").arg(i),        e["path"]);
        settings.setValue(QString("Recent/%1/displayName").arg(i), e["displayName"]);
        settings.setValue(QString("Recent/%1/iconName").arg(i),    e["iconName"]);
        settings.setValue(QString("Recent/%1/hostName").arg(i),    e["hostName"]);
        settings.setValue(QString("Recent/%1/dbName").arg(i),      e["dbName"]);
        settings.setValue(QString("Recent/%1/port").arg(i),        e["port"]);
        settings.setValue(QString("Recent/%1/userName").arg(i),    e["userName"]);
        settings.setValue(QString("Recent/%1/password").arg(i),    e["password"]);
    }
    settings.sync();

    emit recentCollectionsChanged();
}
//----------------------------------------------------------------------
// Catalog creation
//----------------------------------------------------------------------
void AppManager::setupDeviceUpdateManager()
{
    if (!m_deviceUpdateManager) {
        m_deviceUpdateManager = new DeviceUpdateManager(this);
    }
    disconnect(m_deviceUpdateManager, nullptr, this, nullptr);

    if (!m_catalogProgressManager)
        m_catalogProgressManager = new CatalogProgressManager(this);
    // Reconnected on every setup, not only on creation: the devices variant of
    // this setup points the same progress manager at m_deviceUpdateStatusText,
    // so a creation started after an update would otherwise report its progress
    // into the devices status text and leave the create text stale.
    disconnect(m_catalogProgressManager, nullptr, this, nullptr);
    connect(m_catalogProgressManager, &CatalogProgressManager::statusMessageChanged,
            this, [this](const QString &message, int /*timeout*/) {
                m_catalogStatusText = message;
                emit catalogStatusTextChanged();
            });
    m_deviceUpdateManager->setCatalogProgressManager(m_catalogProgressManager);
    m_deviceUpdateManager->setConnectionName(m_connectionName);

    connect(m_deviceUpdateManager, &DeviceUpdateManager::operationCompleted,
            this, &AppManager::onCatalogCreationCompleted);
    connect(m_deviceUpdateManager, &DeviceUpdateManager::operationError,
            this, &AppManager::onCatalogCreationError);
    connect(m_deviceUpdateManager, &DeviceUpdateManager::operationCancelled,
            this, &AppManager::onCatalogCreationCancelled);
}
//----------------------------------------------------------------------
QString AppManager::createCatalog(const QString &name, const QString &path,
                                   int storageId,
                                   const QString &fileType, bool includeSubDir,
                                   bool includeHidden, bool includeSymlinks,
                                   bool isFullDevice,
                                   const QString &includeMetadata,
                                   const QString &includeChecksum,
                                   const QStringList &perCatalogExcludes)
{
    // A search is a blocking call on this same thread that keeps the UI alive by
    // pumping the event loop, so Create stays reachable while one runs. Starting
    // here would nest inside the search's call stack on the same database
    // connection. The UI also disables the action; this is the guard that matters.
    if (m_searchIsRunning || m_exploreLoadIsRunning)   // OPQ-F20 for the Explore load
        return tr("A device operation is already running.");

    // Validation
    if (name.trimmed().isEmpty())
        return tr("Provide a name for this new catalog.");
    if (path.trimmed().isEmpty())
        return tr("Provide a path for this new catalog.");
    if (storageId <= 0 || deviceIsArchived(storageId))   // DAR-F34
        return tr("Select a Storage for this new catalog.\n(Selection panel on the left and dropdown list)");
    QDir sourceDir(path);
    if (!sourceDir.exists())
        return tr("The source folder does not exist.");

    // Duplicate name check
    Device *newDevice = new Device();
    newDevice->generateDeviceID();
    newDevice->type = "Catalog";
    newDevice->name = name.trimmed();
    if (newDevice->verifyDeviceNameExists()) {
        delete newDevice;
        return tr("There is already a catalog with this name:\n%1\n\nChoose a different name and try again.").arg(name.trimmed());
    }

    // Populate device and catalog
    newDevice->parentID = storageId;
    newDevice->catalog->generateID();
    newDevice->externalID = newDevice->catalog->ID;
    newDevice->groupID    = 0;
    newDevice->path       = path;
    newDevice->insertDevice();

    // Parent Storage, for its path below
    Device parentDevice;
    parentDevice.ID = storageId;
    parentDevice.loadDevice(m_connectionName);

    newDevice->catalog->name             = newDevice->name;
    newDevice->catalog->filePath         = collection->folder + "/" + newDevice->name + ".idx";
    newDevice->catalog->sourcePath       = path;
    newDevice->catalog->fileType         = fileType;
    newDevice->catalog->includeSubDir    = includeSubDir;
    newDevice->catalog->includeHidden    = includeHidden;
    newDevice->catalog->includeSymblinks = includeSymlinks;
    newDevice->catalog->isFullDevice     = isFullDevice;
    newDevice->catalog->includeMetadata  = includeMetadata;
    newDevice->catalog->includeChecksum  = includeChecksum;
    newDevice->catalog->appVersion       = currentVersion;
    newDevice->catalog->insertCatalog();

    // Per-catalog exclude folders. Collections made before exclusions were deleted
    // with their catalog may hold leftovers under this ID: clear them first.
    const QStringList leftovers = newDevice->catalog->getExcludeFolders();
    for (const QString &folder : leftovers)
        newDevice->catalog->removeExcludeFolder(folder);
    for (const QString &folder : perCatalogExcludes)
        newDevice->catalog->addExcludeFolder(folder);
    collection->saveCatalogFilterTableToFile();

    // Update parent Storage path if it was empty
    if (parentDevice.path.isEmpty()) {
        parentDevice.path = path;
        parentDevice.saveDevice();
        collection->saveStorageTableToFile();
    }

    // Check for a concurrent operation BEFORE touching the manager: rewiring its
    // handlers now would hand the operation already running to the wrong set,
    // and its completion would be reported as this creation's.
    if (m_catalogIsCreating
        || m_deviceUpdateIsRunning
        || (m_deviceUpdateManager && m_deviceUpdateManager->operationRunning())) {
        // Busy: queue the scan instead of refusing. The device and catalog rows
        // above are already written, so the entry only needs the device id — and
        // the catalog is visible immediately, waiting to be filled. The handlers
        // are wired when the entry actually starts, in startNextDeviceUpdate().
        const int     queuedId   = newDevice->ID;
        const QString queuedName = newDevice->name;
        delete newDevice;
        enqueueOperation(queuedId, true, queuedName);
        emit deviceListChanged();
        refreshDeviceList();
        return QString();
    }

    setupDeviceUpdateManager();
    m_creatingDevice = newDevice;
    m_catalogIsCreating = true;
    m_catalogCreateStartTime = QDateTime::currentDateTime();
    m_catalogStatusText = StatusBarMessageBuilder().setOperation(tr("Create")).setStatus(tr("In Progress")).build();
    emit catalogIsCreatingChanged();
    emit catalogStatusTextChanged();

    // The scan runs synchronously on the GUI thread (CatalogJobStoppable pumps
    // the event loop by hand), so calling it here would block before Qt Quick
    // ever paints the activity panel — on a small catalog the panel would be
    // shown for zero frames and its indicator never seen. One turn of the event
    // loop first guarantees the panel is on screen, with the indicator running,
    // before the scan takes the thread. The busy flags above are set
    // synchronously, so the concurrency guard still closes at request time.
    Device *deviceToScan = newDevice;
    QTimer::singleShot(kStartDeferralMs, this, [this, deviceToScan]() {
        m_deviceUpdateManager->updateDeviceHierarchy(deviceToScan,
                                                     collection->databaseMode,
                                                     collection->folder,
                                                     "create");
    });
    return QString();
}
//----------------------------------------------------------------------
void AppManager::stopCatalogCreation()
{
    if (m_deviceUpdateManager && m_deviceUpdateManager->operationRunning())
        m_deviceUpdateManager->requestHardStop();
}
//----------------------------------------------------------------------
bool AppManager::isDirectoryEmpty(const QString &path) const
{
    QDir dir(path);
    return dir.exists() && dir.entryInfoList(QDir::NoDotAndDotDot | QDir::AllEntries).isEmpty();
}
//----------------------------------------------------------------------
void AppManager::onCatalogCreationCompleted(const QList<qint64> &results)
{
    collection->saveDeviceTableToFile();
    collection->saveStatiticsTableToFile();

    m_catalogIsCreating = false;
    emit catalogIsCreatingChanged();
    // Status bar message is built and emitted by CatalogProgressManager
    // via statusMessageChanged → m_catalogStatusText, matching the spec:
    // CREATE | Completed | Catalog 1 of 1 | <name> | Indexed: N of N (100%)

    refreshDeviceList();

    // End of creation as in K2 (OPQ-F16..F18): the new catalog becomes the
    // selection, then the creation report is shown on the Devices page
    QVariantMap report;
    if (m_creatingDevice) {
        selectDeviceById(m_creatingDevice->ID);
        report = buildUpdateReport(m_creatingDevice->ID, results);
        if (!report.isEmpty())
            report[QStringLiteral("created")] = true;
    }
    emit catalogCreationCompleted(true, QString());
    if (!report.isEmpty())
        m_finishedReports.append(report);
    m_creatingDevice = nullptr;

    finishRunningOperation();
}
//----------------------------------------------------------------------
void AppManager::onCatalogCreationError(const QString &error)
{
    if (m_creatingDevice) {
        m_creatingDevice->deleteDevice(false);
        collection->saveCatalogFilterTableToFile();
        m_creatingDevice = nullptr;
    }
    m_catalogIsCreating = false;
    m_catalogStatusText.clear();
    emit catalogIsCreatingChanged();
    emit catalogStatusTextChanged();
    refreshDeviceList();
    emit catalogCreationCompleted(false, error);

    // A failure does not abandon what is queued behind it (OPQ-F9).
    finishRunningOperation();
}
//----------------------------------------------------------------------
void AppManager::onCatalogCreationCancelled()
{
    // A stop during the metadata/checksum phase happens after the file list is
    // committed. The catalog is complete as an index and is kept; only the
    // optional scan is unfinished, and the next update finishes it. Deleting the
    // device here would throw away a catalog the user just spent minutes building.
    const bool keptCatalog = m_deviceUpdateManager && m_deviceUpdateManager->lastCatalogCommitted();
    const QString incompleteMessage = m_deviceUpdateManager
                                      ? m_deviceUpdateManager->lastScanIncompleteMessage()
                                      : QString();

    if (!keptCatalog && m_creatingDevice) {
        m_creatingDevice->deleteDevice(false);
        collection->saveCatalogFilterTableToFile();
    }
    m_creatingDevice = nullptr;

    m_catalogIsCreating = false;
    m_catalogStatusText.clear();
    emit catalogIsCreatingChanged();
    emit catalogStatusTextChanged();
    refreshDeviceList();

    if (keptCatalog)
        emit catalogCreationCompleted(true, incompleteMessage);
    else
        emit catalogCreationCompleted(false, tr("Catalog creation was stopped."));

    // Stopping this creation does not abandon what is queued behind it (OPQ-F7):
    // carry on with the next entry.
    finishRunningOperation();
}
//----------------------------------------------------------------------
// Storage pre-selection for Create page (used by DeviceTreeComboBox storageOnly mode)
//----------------------------------------------------------------------
int AppManager::getDefaultStorageId() const
{
    const QString type = selectedDevice->type;
    if (type == "Storage")
        return selectedDevice->archived ? 0 : selectedDevice->ID;   // DAR-F34
    if (type == "Catalog")
        return deviceIsArchived(selectedDevice->parentID) ? 0 : selectedDevice->parentID;
    if (type == "Virtual")
        return Device::getFirstStorageDescendantId(selectedDevice->ID, m_connectionName);
    return 0;
}

// Device delete
//----------------------------------------------------------------------
QVariantMap AppManager::checkDeviceDeleteAllowed(int deviceId) const
{
    const QString conn = m_connectionName;
    Device dev;
    dev.ID = deviceId;
    dev.loadDevice(conn);
    dev.verifyHasSubDevice(conn);

    QVariantMap result;
    if (dev.hasSubDevice) {
        result["allowed"]      = false;
        result["errorMessage"] = subDevicesRefusal(deviceId);
    } else {
        result["allowed"]      = true;
        result["errorMessage"] = QString();
    }
    return result;
}
//----------------------------------------------------------------------
QString AppManager::subDevicesRefusal(int deviceId) const
{
    QString message = tr("The selected device cannot be deleted as long as it has sub-devices.");
    // Hidden sub-devices would leave the refusal unexplained (DAR-F30)
    if (!getShowArchived()) {
        for (const Device::DeviceTreeNode &n : Device::loadDeviceTree(m_connectionName, deviceId)) {
            if (n.id != deviceId && n.isArchived) {
                message += QLatin1Char(' ')
                    + tr("Some of them are archived. Turn on <b>Show archived</b> to see them.");
                break;
            }
        }
    }
    return message;
}
//----------------------------------------------------------------------
bool AppManager::deviceIsArchived(int deviceId) const
{
    Device dev;
    dev.ID = deviceId;
    dev.loadDevice(m_connectionName);
    return dev.archived;
}
//----------------------------------------------------------------------
bool AppManager::canToggleArchived(int deviceId) const
{
    // Katalog needs these two; the holder is found by ID, so a rename holds (DAR-F36)
    if (deviceId <= 1 || deviceId == collection->getHolderDeviceId(
                             QString::fromLatin1(Collection::SEARCH_RESULTS_DEVICE_PARAMETER)))
        return false;

    Device dev;
    dev.ID = deviceId;
    dev.loadDevice(m_connectionName);
    if (!dev.archived) {   // nothing current in it (DAR-F16, DAR-F17)
        for (const auto &row : std::as_const(dev.deviceListTable))
            if (!row.archived)
                return false;
        return true;
    }

    // Not inside an archived device, wherever it is placed (DAR-F32, DAR-F35)
    const QList<Device::DeviceTreeNode> nodes = Device::loadDeviceTree(m_connectionName);
    QSet<int> archivedIds;
    for (const Device::DeviceTreeNode &n : nodes)
        if (n.isArchived)
            archivedIds.insert(n.id);
    for (const Device::DeviceTreeNode &n : nodes) {
        const bool sameDevice = n.id == deviceId
            || (dev.type != QLatin1String("Virtual") && n.type == dev.type && n.externalId == dev.externalID);
        if (sameDevice && archivedIds.contains(n.parentId))
            return false;
    }
    return true;
}
//----------------------------------------------------------------------
QSet<int> AppManager::archivedCatalogIds() const
{
    QSet<int> ids;
    for (const Device::DeviceTreeNode &n : Device::loadDeviceTree(m_connectionName))
        if (n.isArchived && n.type == QLatin1String("Catalog"))
            ids.insert(n.externalId);
    return ids;
}
//----------------------------------------------------------------------
bool AppManager::mappingUsesArchivedDevice(int mappingId) const
{
    BackupMappingManager manager(m_connectionName);
    const MappingInfo m = manager.getMappingById(mappingId);
    return m.mappingId >= 0 && (deviceIsArchived(m.sourceDeviceId) || deviceIsArchived(m.targetDeviceId));
}
//----------------------------------------------------------------------
bool AppManager::setDeviceArchived(int deviceId, bool archived)
{
    // Not while something reads or writes the catalogs (DAR-F23)
    if (exportIsBlocked() || m_exploreLoadIsRunning || m_importIsRunning
        || (m_deviceUpdateManager && m_deviceUpdateManager->operationRunning())
        || m_backupJob || m_backupPreviewRunning || m_catalogUpdateForBackupRunning
        || !m_postBackupUpdateQueue.isEmpty() || !m_pendingBackupMappings.isEmpty()) {
        qWarning() << "AppManager::setDeviceArchived: refused, an operation is running";
        return false;
    }

    if (!canToggleArchived(deviceId))
        return false;

    Device dev;
    dev.ID = deviceId;
    dev.loadDevice(m_connectionName);
    if (!dev.setArchived(archived))
        return false;
    collection->saveDeviceTableToFile();

    // Reloaded even when another device was archived: the selected one holds the
    // list of its sub-devices, which the next search reads (DAR-F5, DAR-F19)
    if (selectedDevice && selectedDevice->ID > 0)
        selectedDevice->loadDevice(m_connectionName);
    refreshDeviceList();
    emit selectedDeviceChanged(selectedDevice ? selectedDevice->ID : 0);
    emit backupMappingsChanged();
    return true;
}
//----------------------------------------------------------------------
int AppManager::countBackupLinksForDevice(int deviceId) const
{
    return countBackupLinks(deviceId, false);   // hidden links are deleted too (DAR-F21)
}
//----------------------------------------------------------------------
int AppManager::countBackupLinksHiddenByArchive(int deviceId) const
{
    return countBackupLinks(deviceId, true);
}
//----------------------------------------------------------------------
int AppManager::countBackupLinks(int deviceId, bool hideArchived) const
{
    // The device itself, and for a catalog its virtual assignment rows, which
    // Device::deleteDevice() removes together with their links (BKP-F44).
    Device dev;
    dev.ID = deviceId;
    dev.loadDevice(m_connectionName);
    QSet<int> ids { deviceId };
    if (dev.type == QLatin1String("Catalog")) {
        for (const Device::DeviceTreeNode &n : Device::loadDeviceTree(m_connectionName, 0))
            if (n.type == QLatin1String("Catalog") && n.externalId == dev.externalID)
                ids.insert(n.id);
    }

    BackupMappingManager manager(m_connectionName);
    MappingFilter filter(MappingFilter::None, -1, QStringLiteral("All"));
    filter.hideArchived = hideArchived;
    int count = 0;
    for (const MappingInfo &m : manager.getFilteredMappings(filter))
        if (ids.contains(m.sourceDeviceId) || ids.contains(m.targetDeviceId))
            ++count;
    return count;
}
//----------------------------------------------------------------------
QString AppManager::deleteDevice(int deviceId)
{
    const QString conn = m_connectionName;
    Device dev;
    dev.ID = deviceId;
    dev.loadDevice(conn);

    Device::DeleteOperationResult res = dev.deleteDevice(false);

    switch (res.result) {
    case Device::DeleteHasSubDevices:
        return subDevicesRefusal(deviceId);
    case Device::DeleteError:
        return res.errorMessage;
    case Device::DeleteCancelled:
        return tr("Deletion cancelled.");
    case Device::DeleteSuccess:
        break;
    }

    // Update parent numbers (mirrors K2 deleteDeviceItem)
    if (dev.parentID > 0) {
        Device parent;
        parent.ID = dev.parentID;
        parent.loadDevice(conn);
        parent.updateNumbersFromChildren();
        parent.updateParentsNumbers();
    }

    // Persist to files (links using the device were deleted with it, BKP-F44)
    collection->saveDeviceTableToFile();
    collection->saveCatalogFilterTableToFile();
    collection->saveStorageTableToFile();
    collection->saveMappingTableToFile();
    emit backupMappingsChanged();

    // In Memory mode, move the catalog index files to trash
    if (dev.type == "Catalog") {
        Collection::DeleteCatalogResult fileResult = collection->deleteCatalogFile(&dev);
        if (fileResult == Collection::DeleteFailedToMoveToTrash) {
            return tr("Deletion failed");
        }
    }

    emit deviceListChanged();
    refreshAllUI();
    return QString();
}

// Devices page operations
//----------------------------------------------------------------------
QVariantList AppManager::getDeviceList(const QString &viewFilter, int scopeDeviceId) const
{
    const QString conn = m_connectionName;

    // Re-probe the filesystem before reading device_active, so opening the
    // Devices page or switching its type filter reflects what is mounted now.
    // K2 does the same inside its device-tree model loaders; without it this
    // path would display whatever was cached at the last device operation.
    // The Selection list follows a changed status (SEL-C16). Its model alone:
    // deviceListChanged would make the Devices page call this again.
    if (collection->updateAllDeviceActive() && deviceListModel)
        deviceListModel->refreshData();
    // Record the mount table as seen by this check, for the same reason as in
    // refreshDeviceList().
    m_lastMountSignature = collection->mountSignature();

    const QList<Device::DeviceTreeNode> nodes = Device::loadDeviceTree(conn, scopeDeviceId);

    // Build id → type map so each node can resolve its parent's type without a second query.
    // The name map serves the Catalogs table's "Parent storage" column the same way.
    QHash<int, QString> typeById;
    QHash<int, QString> nameById;
    typeById.reserve(nodes.size());
    nameById.reserve(nodes.size());
    for (const Device::DeviceTreeNode &n : nodes) {
        typeById.insert(n.id, n.type);
        nameById.insert(n.id, n.name);
    }

    // The Table display mode needs the Storage and Catalog detail columns
    // (SpecDevicesPage DVP-F3). They are read here, for the list views that show
    // them, rather than when the user switches to Table: toggling the display
    // mode must not reload the list, because a reload would re-probe the active
    // status and break DAS-O4 / DVP-C2. Both loads are plain database reads on
    // existing core methods - no filesystem access, and no SQL in qt_quick
    // (DVP-C4).
    const bool wantStorageDetail = (viewFilter == QLatin1String("Storage"));
    const bool wantCatalogDetail = (viewFilter == QLatin1String("Catalogs"));

    // Catalogs under the Search Results holder are generated (results and Results
    // Backup targets): deleted, never unassigned (SRS-F16). Read by ID, so a rename holds.
    const int searchResultsHolderId = collection->getHolderDeviceId(
        QString::fromLatin1(Collection::SEARCH_RESULTS_DEVICE_PARAMETER));

    QVariantList result;
    result.reserve(nodes.size());

    for (const Device::DeviceTreeNode &n : nodes) {
        // Apply type filter — "All" (or any unrecognised value) passes everything through.
        if (viewFilter == QLatin1String("Catalogs") && n.type != QLatin1String("Catalog"))
            continue;
        if (viewFilter == QLatin1String("Storage") && n.type != QLatin1String("Storage"))
            continue;

        QVariantMap item;
        item[QStringLiteral("deviceId")]      = n.id;
        item[QStringLiteral("parentId")]      = n.parentId;
        item[QStringLiteral("name")]          = n.name;
        item[QStringLiteral("type")]          = n.type;
        item[QStringLiteral("path")]          = n.path;
        item[QStringLiteral("totalFileSize")] = n.totalFileSize;
        item[QStringLiteral("fileCount")]     = n.totalFileCount;
        item[QStringLiteral("totalSpace")]    = n.totalSpace;
        item[QStringLiteral("freeSpace")]     = n.freeSpace;
        item[QStringLiteral("active")]        = n.isActive;
        item[QStringLiteral("archived")]      = n.isArchived;   // the page hides them (DAR-F4)
        item[QStringLiteral("dateUpdated")]   = n.dateUpdated;
        item[QStringLiteral("level")]         = n.level;
        item[QStringLiteral("parentType")]    = typeById.value(n.parentId);
        item[QStringLiteral("groupId")]       = n.groupId;
        item[QStringLiteral("externalId")]    = n.externalId;
        item[QStringLiteral("comment")]       = n.comment;
        const bool isSearchResults = (n.catalogSourceType == Catalog::SOURCE_SEARCH_RESULTS);
        item[QStringLiteral("searchResults")] = isSearchResults;
        if (isSearchResults)   // no path of its own: display text only (SRS-C10)
            item[QStringLiteral("path")]      = tr("Search Results");
        item[QStringLiteral("generated")]     = isSearchResults
            || (searchResultsHolderId > 0 && n.parentId == searchResultsHolderId);
        // Used space is not stored; K2 derives it the same way
        // (mainwindow_tab_device_pr.cpp:1519).
        item[QStringLiteral("usedSpace")]     = n.totalSpace - n.freeSpace;

        if (n.type == QLatin1String("Storage")) {
            Storage storage;
            storage.ID = n.externalId;
            storage.setConnectionName(conn);
            storage.loadStorage(conn);

            item[QStringLiteral("storagePictureFile")] = existingStoragePicture(storage, collection->imageFolderPath);

            if (wantStorageDetail) {
                // The number the user wrote on the disk; device_external_id stays the
                // internal key and is not shown (STI-F10).
                item[QStringLiteral("storageUserId")]       = storage.userID;
                item[QStringLiteral("storageType")]         = storage.type;
                item[QStringLiteral("storageLabel")]        = storage.label;
                item[QStringLiteral("storageFileSystem")]   = storage.fileSystem;
                item[QStringLiteral("storageBrand")]        = storage.brand;
                item[QStringLiteral("storageModel")]        = storage.model;
                item[QStringLiteral("storageSerialNumber")] = storage.serialNumber;
                item[QStringLiteral("storageBuildDate")]    = storage.buildDate;
                item[QStringLiteral("storageComment1")]     = storage.comment1;
                item[QStringLiteral("storageComment2")]     = storage.comment2;
                item[QStringLiteral("storageComment3")]     = storage.comment3;
            }
        }

        if (wantCatalogDetail && n.type == QLatin1String("Catalog")) {
            Catalog catalog;
            catalog.ID = n.externalId;
            catalog.setConnectionName(conn);
            catalog.loadCatalog();
            item[QStringLiteral("catalogFileType")]       = catalog.fileType;
            item[QStringLiteral("catalogIncludeHidden")]  = catalog.includeHidden;
            // A pre-metadata catalog stores the literal "false"; the device
            // loader normalises it the same way (device.cpp:130).
            item[QStringLiteral("catalogIncludeMetadata")] =
                (catalog.includeMetadata == QLatin1String("false"))
                    ? Catalog::METADATA_NONE : catalog.includeMetadata;
            item[QStringLiteral("catalogIncludeChecksum")] = catalog.includeChecksum;
            item[QStringLiteral("catalogParentStorage")]   = nameById.value(n.parentId);
            item[QStringLiteral("catalogAppVersion")]      = catalog.appVersion;
            item[QStringLiteral("catalogFilePath")]        = catalog.filePath;
            item[QStringLiteral("catalogDateLoaded")]      =
                catalog.dateLoaded.isValid()
                    ? catalog.dateLoaded.toString(QStringLiteral("yyyy-MM-dd hh:mm:ss"))
                    : QString();
        }

        result.append(item);
    }
    return result;
}
//----------------------------------------------------------------------
int AppManager::addDeviceVirtual(int parentId)
{
    const QString conn = m_connectionName;
    Device parent;
    parent.ID = parentId;
    parent.loadDevice(conn);
    if (parentId > 0 && parent.archived)   // read-only (DAR-F37)
        return 0;

    Device *newDevice = new Device();
    newDevice->generateDeviceID();
    newDevice->type     = QStringLiteral("Virtual");
    newDevice->name     = tr("Virtual") + "_" + QString::number(newDevice->ID);
    newDevice->parentID = parentId;
    newDevice->groupID  = (parentId == 0) ? 1 : parent.groupID;
    newDevice->externalID = 0;
    newDevice->insertDevice();

    collection->saveDeviceTableToFile();
    emit deviceListChanged();
    refreshDeviceList();

    int id = newDevice->ID;
    delete newDevice;
    return id;
}
//----------------------------------------------------------------------
int AppManager::addDeviceStorage(int parentId)
{
    // No parent given (Devices toolbar): use the selected device when it is a
    // Virtual device of the Physical group, else the Physical Group itself.
    // A storage is never created at the root (DVP-F41).
    if (parentId <= 0) {
        parentId = 1;
        if (selectedDevice && selectedDevice->ID > 0) {
            Device selected;
            selected.ID = selectedDevice->ID;
            selected.loadDevice(m_connectionName);
            if (selected.type == QLatin1String("Virtual") && selected.groupID == 0
                && !selected.archived)
                parentId = selected.ID;
        }
    }

    if (deviceIsArchived(parentId))   // read-only (DAR-F37)
        return 0;

    Device *newDevice = new Device();
    newDevice->generateDeviceID();
    newDevice->type     = QStringLiteral("Storage");
    newDevice->parentID = parentId;
    newDevice->groupID  = 0;
    newDevice->storage->generateID();
    newDevice->name     = tr("Storage") + "_" + QString::number(newDevice->storage->userID);
    newDevice->externalID = newDevice->storage->ID;
    newDevice->insertDevice();
    newDevice->storage->insertStorage();

    collection->saveDeviceTableToFile();
    collection->saveStorageTableToFile();
    emit deviceListChanged();
    refreshDeviceList();

    int id = newDevice->ID;
    delete newDevice;
    return id;
}
//----------------------------------------------------------------------
void AppManager::setupDeviceUpdateManagerForDevices()
{
    if (!m_deviceUpdateManager)
        m_deviceUpdateManager = new DeviceUpdateManager(this);
    disconnect(m_deviceUpdateManager, nullptr, this, nullptr);

    if (!m_catalogProgressManager) {
        m_catalogProgressManager = new CatalogProgressManager(this);
    }
    disconnect(m_catalogProgressManager, nullptr, this, nullptr);
    connect(m_catalogProgressManager, &CatalogProgressManager::statusMessageChanged,
            this, [this](const QString &msg, int) {
                m_deviceUpdateStatusText = msg;
                emit deviceUpdateStatusChanged();
            });
    m_deviceUpdateManager->setCatalogProgressManager(m_catalogProgressManager);
    m_deviceUpdateManager->setConnectionName(m_connectionName);

    connect(m_deviceUpdateManager, &DeviceUpdateManager::operationCompleted,
            this, &AppManager::onDevicePageUpdateCompleted);
    connect(m_deviceUpdateManager, &DeviceUpdateManager::operationError,
            this, [this](const QString &err) {
                m_deviceUpdateStatusText = tr("Error: %1").arg(err);
                emit deviceUpdateStatusChanged();
                // A failure does not abandon the rest of the queue (OPQ-F9).
                // The running flag is cleared by startNextDeviceUpdate() once the
                // queue is found empty, so the panel does not blink out between
                // two entries.
                finishRunningOperation();
            });
    connect(m_deviceUpdateManager, &DeviceUpdateManager::operationCancelled,
            this, [this]() {
                // Stop ends the running operation only; the queue carries on
                // (OPQ-F7). Emptying the queue is the separate Clear action.
                m_isBatchUpdate = false;
                m_deviceUpdateStatusText.clear();
                emit deviceUpdateStatusChanged();
                emit deviceListChanged();
                finishRunningOperation();
            });
}
//----------------------------------------------------------------------
void AppManager::onDevicePageUpdateCompleted(const QList<qint64> &results)
{
    collection->saveDeviceTableToFile();
    collection->saveStatiticsTableToFile();
    emit deviceListChanged();
    refreshDeviceList();

    // A path-root replacement reports in the activity panel and opens no dialog
    // (DSR-F8): its message is already on screen, built by core. Releasing the
    // entry here is what lets the queue carry on (DSR-C7).
    if (m_runningOperation.isReplaceRoot) {
        finishRunningOperation();
        return;
    }

    // Built now, while the figures are those of this operation, and shown when
    // nothing is waiting any more (OPQ-F10). The "All Active" batch ends with a
    // single operationCompleted and has one aggregate report.
    const QVariantMap report = m_isBatchUpdate ? buildBatchUpdateReport(results)
                                               : buildUpdateReport(m_currentUpdateDeviceId, results);
    if (!report.isEmpty())
        m_finishedReports.append(report);
    m_isBatchUpdate = false;
    finishRunningOperation();
}
//----------------------------------------------------------------------
void AppManager::showFinishedReports()
{
    if (m_finishedReports.isEmpty())
        return;
    const QVariantList reports = m_finishedReports;
    m_finishedReports.clear();
    emit deviceUpdateReportsReady(reports);
}
//----------------------------------------------------------------------
QVariantList AppManager::getOperationQueue() const
{
    // The running entry first, then the waiting ones in run order.
    QVariantList out;
    if (m_hasRunningOperation) {
        QVariantMap e;
        e["deviceId"]   = m_runningOperation.deviceId;
        e["deviceName"] = m_runningOperation.deviceName;
        e["isCreate"]   = m_runningOperation.isCreate;
        e["running"]    = true;
        out.append(e);
    }
    for (const QueuedOperation &op : m_pendingDeviceUpdates) {
        QVariantMap e;
        e["deviceId"]   = op.deviceId;
        e["deviceName"] = op.deviceName;
        e["isCreate"]   = op.isCreate;
        e["running"]    = false;
        out.append(e);
    }
    return out;
}
//----------------------------------------------------------------------
void AppManager::emitQueueChanged()
{
    emit operationQueueChanged();
}
//----------------------------------------------------------------------
bool AppManager::isDeviceQueuedOrRunning(int deviceId) const
{
    if (m_hasRunningOperation && m_runningOperation.deviceId == deviceId)
        return true;
    for (const QueuedOperation &op : m_pendingDeviceUpdates)
        if (op.deviceId == deviceId)
            return true;
    return false;
}
//----------------------------------------------------------------------
void AppManager::enqueueOperation(int deviceId, bool isCreate, const QString &deviceName)
{
    // A device can appear once: re-requesting one already queued or running
    // leaves the queue untouched rather than doubling the work.
    if (isDeviceQueuedOrRunning(deviceId))
        return;

    QueuedOperation op;
    op.deviceId   = deviceId;
    op.isCreate   = isCreate;
    op.deviceName = deviceName;
    m_pendingDeviceUpdates.append(op);
    emitQueueChanged();
}
//----------------------------------------------------------------------
void AppManager::enqueueReplaceRoot(int deviceId, const QString &deviceName,
                                    const QString &previousPath, const QString &newPath)
{
    if (isDeviceQueuedOrRunning(deviceId))
        return;

    QueuedOperation op;
    op.deviceId      = deviceId;
    op.deviceName    = deviceName;
    op.isReplaceRoot = true;
    op.previousPath  = previousPath;
    op.newPath       = newPath;
    m_pendingDeviceUpdates.append(op);
    emitQueueChanged();
}
//----------------------------------------------------------------------
void AppManager::removeQueuedOperation(int index)
{
    if (index < 0 || index >= m_pendingDeviceUpdates.size())
        return;

    const QueuedOperation op = m_pendingDeviceUpdates.takeAt(index);

    // A queued creation already has its device and catalog rows in the database
    // (they are written before the operation is queued). Dropping the entry must
    // remove them too, or an empty catalog is left behind.
    if (op.isCreate) {
        Device dev;
        dev.ID = op.deviceId;
        dev.loadDevice(m_connectionName);
        dev.deleteDevice(false);
        collection->saveCatalogFilterTableToFile();
        emit deviceListChanged();
        refreshDeviceList();
    }
    emitQueueChanged();
}
//----------------------------------------------------------------------
void AppManager::clearOperationQueue()
{
    while (!m_pendingDeviceUpdates.isEmpty())
        removeQueuedOperation(0);
}
//----------------------------------------------------------------------
void AppManager::finishRunningOperation()
{
    // The single ending for every way an operation can finish — completed,
    // stopped or failed. The running entry is released and the queue carries on
    // (OPQ-F7, OPQ-F9).
    m_hasRunningOperation = false;
    emitQueueChanged();
    if (m_pendingDeviceUpdates.isEmpty())
        showFinishedReports();
    scheduleNextOperation();
}
//----------------------------------------------------------------------
void AppManager::scheduleNextOperation()
{
    // The next entry must never start from inside a DeviceUpdateManager signal
    // handler, because core is not finished with the previous operation when
    // that signal arrives: CatalogManager::onJobResult() runs cleanupJob() as
    // soon as the handlers return, and onCatalogOperationCompleted() arms
    // cleanupOperation() on a short timer of its own. A job started before
    // those run gets the previous operation's teardown applied to it — deleted
    // job, manager reset to idle — and dies silently, or keeps running with no
    // owner. So: wait past core's own deferred cleanup, then confirm the
    // manager really is idle before starting anything (OPQ-C4).
    if (m_nextOperationScheduled)
        return;
    m_nextOperationScheduled = true;
    QTimer::singleShot(operationChainDelayMs, this, [this]() {
        m_nextOperationScheduled = false;
        if (!m_pendingDeviceUpdates.isEmpty()
            && m_deviceUpdateManager && m_deviceUpdateManager->operationRunning()) {
            // Still winding down — come back rather than start on top of it.
            scheduleNextOperation();
            return;
        }
        startNextDeviceUpdate();
    });
}
//----------------------------------------------------------------------
void AppManager::startNextDeviceUpdate()
{
    if (m_pendingDeviceUpdates.isEmpty()) {
        m_deviceUpdateIsRunning = false;
        m_isBatchUpdate         = false;
        m_operationsStarted     = 0;
        m_hasRunningOperation   = false;
        emitQueueChanged();
        emit deviceUpdateStateChanged();
        // The last waiting entries may have been removed or skipped after the
        // previous operation ended (OPQ-F10)
        showFinishedReports();
        // Status text lingers for 5 seconds then clears (K2 behaviour)
        QTimer::singleShot(5000, this, [this]() {
            m_deviceUpdateStatusText.clear();
            emit deviceUpdateStatusChanged();
        });
        setupDeviceUpdateManager();
        return;
    }
    const QueuedOperation next = m_pendingDeviceUpdates.takeFirst();
    if (deviceIsArchived(next.deviceId)) {   // read-only (DAR-C9)
        startNextDeviceUpdate();
        return;
    }
    m_runningOperation    = next;
    m_hasRunningOperation = true;
    m_operationsStarted++;
    emitQueueChanged();

    // Claim the running flag here rather than relying on whoever queued the work:
    // this function is the only place an entry actually starts, so it owns the
    // state. Without this, a path that cleared the flag before the queue advanced
    // (a cancellation, an error) would leave a job running with the UI believing
    // nothing is happening — no progress, no Stop button, no panel.
    m_deviceUpdateIsRunning = true;
    emit deviceUpdateStateChanged();

    // The aggregate batch never starts here; one that failed leaves its flag set
    m_isBatchUpdate         = false;
    m_currentUpdateDeviceId = next.deviceId;
    Device *dev = new Device();
    dev->ID = next.deviceId;
    dev->loadDevice(m_connectionName);

    if (next.isReplaceRoot) {
        // Same handler set as a device update: it ends in
        // onDevicePageUpdateCompleted(), which releases the entry and lets the
        // queue carry on. The completion message is built in core and arrives
        // through CatalogProgressManager (DSR-F7, DSR-C5).
        setupDeviceUpdateManagerForDevices();
        m_deviceUpdateStatusText = StatusBarMessageBuilder()
                                       .setOperation(tr("Update"))
                                       .setStatus(tr("In Progress"))
                                       .setDeviceContext(m_operationsStarted,
                                                         m_operationsStarted + m_pendingDeviceUpdates.size(),
                                                         dev->name)
                                       .build();
        emit deviceUpdateStatusChanged();
        // Deferred so the panel paints before the work starts (OPQ-F11). The
        // replacement is near-instant, so without this it would never be seen.
        QTimer::singleShot(kStartDeferralMs, this, [this, dev, next]() {
            m_deviceUpdateManager->replaceStorageRoot(dev, next.previousPath, next.newPath,
                                                      collection->databaseMode, collection->folder);
        });
        return;
    }

    if (next.isCreate) {
        // Queued creation: the device and catalog rows already exist, so this
        // only runs the scan. The create-specific handlers need m_creatingDevice.
        // The handler set is wired per entry, here rather than by the caller: a
        // creation has to end in onCatalogCreationCompleted(), or m_catalogIsCreating
        // is never cleared and the activity panel stays busy for good.
        setupDeviceUpdateManager();
        m_creatingDevice         = dev;
        m_catalogIsCreating      = true;
        m_catalogCreateStartTime = QDateTime::currentDateTime();
        m_catalogStatusText      = StatusBarMessageBuilder().setOperation(tr("Create"))
                                                            .setStatus(tr("In Progress")).build();
        emit catalogIsCreatingChanged();
        emit catalogStatusTextChanged();
        // Deferred so the panel paints first (OPQ-F11). This function is not only
        // the queue's continuation — it is also where a single request from an
        // idle application starts, so the panel is not already on screen.
        QTimer::singleShot(kStartDeferralMs, this, [this, dev]() {
            m_deviceUpdateManager->updateDeviceHierarchy(dev, collection->databaseMode, collection->folder, "create");
        });
        return;
    }

    setupDeviceUpdateManagerForDevices();

    // Say what is starting straight away. Only the create branch above did this,
    // so an update showed an empty activity panel until the catalog job emitted
    // its first progress line — seconds, on a large catalog, during which the
    // panel said nothing at all. Both strings already exist.
    m_deviceUpdateStatusText = StatusBarMessageBuilder()
                                   .setOperation(tr("Update"))
                                   .setStatus(tr("In Progress"))
                                   .setDeviceContext(m_operationsStarted,
                                                     m_operationsStarted + m_pendingDeviceUpdates.size(),
                                                     dev->name)
                                   .build();
    emit deviceUpdateStatusChanged();

    // Deferred so the panel paints first (OPQ-F11) — this is the path a single
    // update from an idle application takes, not just the queue's continuation.
    // The batch context goes with it: it must still be set AFTER
    // updateDeviceHierarchy (which internally calls cleanupOperation →
    // clearBatchContext), so the context survives into the catalog job's
    // progress signals. Leaving it here would set it before the deferred call
    // and the call would then clear it.
    QTimer::singleShot(kStartDeferralMs, this, [this, dev]() {
        m_deviceUpdateManager->updateDeviceHierarchy(dev, collection->databaseMode, collection->folder, "update");
        // Counted from the queue as it stands rather than from a total fixed when the
        // batch was requested: the queue can grow while it drains, and "3 of 5" has
        // to become "3 of 6" when it does.
        const int knownTotal = m_operationsStarted + m_pendingDeviceUpdates.size();
        if (knownTotal > 1 && m_catalogProgressManager)
            m_catalogProgressManager->setBatchContext(m_operationsStarted, knownTotal);
    });
}
//----------------------------------------------------------------------
QVariantMap AppManager::buildUpdateReport(int deviceId, const QList<qint64> &results)
{
    if (results.isEmpty() || results[0] != 1)
        return {};

    const QString conn = m_connectionName;
    Device dev;
    dev.ID = deviceId;
    dev.loadDevice(conn);

    QVariantMap r;
    r[QStringLiteral("deviceName")] = dev.name;
    r[QStringLiteral("deviceType")] = dev.type;
    r[QStringLiteral("devicePath")] = dev.path;

    if (dev.type == QStringLiteral("Catalog")) {
        if (results.size() > 4) {
            r[QStringLiteral("fileCount")]  = results[1];
            r[QStringLiteral("filesAdded")] = results[2];
            r[QStringLiteral("totalSize")]  = results[3];
            r[QStringLiteral("sizeAdded")]  = results[4];
        }
        bool storageUpdated = (results.size() > 7 && results[7] == 1);
        r[QStringLiteral("storageUpdated")] = storageUpdated;
        if (storageUpdated && results.size() > 13) {
            Device parent;
            parent.ID = dev.parentID;
            parent.loadDevice(conn);
            r[QStringLiteral("storageName")]       = parent.name;
            r[QStringLiteral("storagePath")]       = parent.path;
            r[QStringLiteral("storageUsed")]       = results[8];
            r[QStringLiteral("storageUsedAdded")]  = results[9];
            r[QStringLiteral("storageFree")]       = results[10];
            r[QStringLiteral("storageFreeAdded")]  = results[11];
            r[QStringLiteral("storageTotal")]      = results[12];
            r[QStringLiteral("storageTotalAdded")] = results[13];
        }
    } else if (dev.type == QStringLiteral("Storage")) {
        // Combined result of the storage's catalogs (OPQ-F21)
        if (results.size() > 6) {
            r[QStringLiteral("fileCount")]       = results[1];
            r[QStringLiteral("filesAdded")]      = results[2];
            r[QStringLiteral("totalSize")]       = results[3];
            r[QStringLiteral("sizeAdded")]       = results[4];
            r[QStringLiteral("catalogsUpdated")] = results[5];
            r[QStringLiteral("catalogsSkipped")] = results[6];
        }
        bool storageUpdated = (results.size() > 7 && results[7] == 1);
        r[QStringLiteral("storageUpdated")] = storageUpdated;
        if (results.size() > 13) {
            r[QStringLiteral("storageUsed")]       = results[8];
            r[QStringLiteral("storageUsedAdded")]  = results[9];
            r[QStringLiteral("storageFree")]       = results[10];
            r[QStringLiteral("storageFreeAdded")]  = results[11];
            r[QStringLiteral("storageTotal")]      = results[12];
            r[QStringLiteral("storageTotalAdded")] = results[13];
        }
    } else if (dev.type == QStringLiteral("Virtual")) {
        if (results.size() > 4) {
            r[QStringLiteral("fileCount")]       = results[1];
            r[QStringLiteral("filesAdded")]      = results[2];
            r[QStringLiteral("totalSize")]       = results[3];
            r[QStringLiteral("sizeAdded")]       = results[4];
        }
        if (results.size() > 6) {
            r[QStringLiteral("catalogsUpdated")] = results[5];
            r[QStringLiteral("catalogsSkipped")] = results[6];
        }
        bool storageUpdated = (results.size() > 7 && results[7] == 1);
        r[QStringLiteral("storageUpdated")] = storageUpdated;
        if (storageUpdated && results.size() > 13) {
            r[QStringLiteral("storageUsed")]       = results[8];
            r[QStringLiteral("storageUsedAdded")]  = results[9];
            r[QStringLiteral("storageFree")]       = results[10];
            r[QStringLiteral("storageFreeAdded")]  = results[11];
            r[QStringLiteral("storageTotal")]      = results[12];
            r[QStringLiteral("storageTotalAdded")] = results[13];
        }
    }
    return r;
}
//----------------------------------------------------------------------
QVariantMap AppManager::buildBatchUpdateReport(const QList<qint64> &results)
{
    if (results.isEmpty() || results[0] != 1)
        return {};

    QVariantMap r;
    r[QStringLiteral("deviceType")] = QStringLiteral("list");
    if (results.size() > 4) {
        r[QStringLiteral("fileCount")]       = results[1];
        r[QStringLiteral("filesAdded")]      = results[2];
        r[QStringLiteral("totalSize")]       = results[3];
        r[QStringLiteral("sizeAdded")]       = results[4];
    }
    if (results.size() > 6) {
        r[QStringLiteral("catalogsUpdated")] = results[5];
        r[QStringLiteral("catalogsSkipped")] = results[6];
    }
    bool storageUpdated = (results.size() > 7 && results[7] == 1);
    r[QStringLiteral("storageUpdated")] = storageUpdated;
    if (storageUpdated && results.size() > 13) {
        r[QStringLiteral("storageUsed")]       = results[8];
        r[QStringLiteral("storageUsedAdded")]  = results[9];
        r[QStringLiteral("storageFree")]       = results[10];
        r[QStringLiteral("storageFreeAdded")]  = results[11];
        r[QStringLiteral("storageTotal")]      = results[12];
        r[QStringLiteral("storageTotalAdded")] = results[13];
    }
    return r;
}
//----------------------------------------------------------------------
void AppManager::updateDevice(int deviceId)
{
    // Refused, not queued, while a search runs: nothing drains the queue when a
    // search ends, so a queued entry would be stranded. Queuing across operation
    // types is a separate decision that has not been taken.
    if (m_searchIsRunning || m_exploreLoadIsRunning) {   // OPQ-F20 for the Explore load
        qWarning() << "AppManager::updateDevice: refused, a search or an Explore load is running";
        return;
    }

    Device dev;
    dev.ID = deviceId;
    dev.loadDevice(m_connectionName);
    if (dev.archived)   // read-only (DAR-C9)
        return;

    // Already busy: queue it instead of dropping the request silently.
    if (m_deviceUpdateIsRunning || (m_deviceUpdateManager && m_deviceUpdateManager->operationRunning())) {
        enqueueOperation(deviceId, false, dev.name);
        return;
    }

    enqueueOperation(deviceId, false, dev.name);
    startNextDeviceUpdate();
}
//----------------------------------------------------------------------
void AppManager::updateAllActiveDevices(bool showEachReport)
{
    const QString conn = m_connectionName;

    // Scope: catalogs under the currently selected device (same as what the Catalogs
    // list view displays). 0 = no selection = all catalogs in the collection.
    int scopeId = selectedDevice ? selectedDevice->ID : 0;
    QList<Device *> activeCatalogs = Device::getActiveCatalogList(conn, scopeId);
    activeCatalogs.removeIf([](Device *d) {   // DAR-F8
        if (!d->archived)
            return false;
        delete d;
        return true;
    });

    if (activeCatalogs.isEmpty())
        return;

    if (m_deviceUpdateIsRunning
        || (m_deviceUpdateManager && m_deviceUpdateManager->operationRunning())) {
        // Busy: append every active catalog as its own entry rather than drop the
        // request (OPQ-F1, OPQ-F4). The aggregate form cannot be queued — it runs
        // the whole set as a single hierarchy — so work queued this way always
        // reports per catalog.
        for (Device *d : activeCatalogs)
            enqueueOperation(d->ID, false, d->name);
        qDeleteAll(activeCatalogs);
        return;
    }

    m_currentUpdateDeviceId = -1;

    if (showEachReport) {
        // One entry per catalog, so each has its own report (OPQ-F10).
        // Appends: anything already waiting keeps its place (OPQ-F4).
        m_isBatchUpdate = false;
        for (Device *d : activeCatalogs)
            enqueueOperation(d->ID, false, d->name);
        qDeleteAll(activeCatalogs);

        startNextDeviceUpdate();
    } else {
        // Run all as a single hierarchy; show one aggregate report at the end
        m_isBatchUpdate         = true;
        m_deviceUpdateIsRunning = true;
        emit deviceUpdateStateChanged();

        setupDeviceUpdateManagerForDevices();

        Device *dummy = m_deviceUpdateManager->createDummyDeviceFromList(activeCatalogs);
        // Deferred one event-loop turn so the activity panel paints before the
        // scan blocks the GUI thread — same reason as in createCatalog().
        QTimer::singleShot(kStartDeferralMs, this, [this, dummy]() {
            m_deviceUpdateManager->updateDeviceHierarchy(dummy, collection->databaseMode, collection->folder, "update");
        });
        // activeCatalogs intentionally not deleted here — createDummyDeviceFromList copies Device
        // values but the copies share raw catalog*/storage* pointers with the originals.
        // Deleting the originals would create dangling pointers in dummy->subDevices (same pattern as K2).
    }
}
//----------------------------------------------------------------------
void AppManager::stopDeviceUpdate()
{
    if (m_deviceUpdateManager && m_deviceUpdateManager->operationRunning()) {
        // The queue is left intact: the cancellation handler starts the next
        // entry. Use Clear to empty the queue.
        m_deviceUpdateManager->requestHardStop();
    }
}
//----------------------------------------------------------------------
void AppManager::gentleStopDeviceUpdate()
{
    if (m_deviceUpdateManager && m_deviceUpdateManager->operationRunning())
        m_deviceUpdateManager->requestGentleStop();
}
//----------------------------------------------------------------------
QString AppManager::assignCatalogToDevice(int catalogDeviceId, int virtualDeviceId)
{
    const QString conn = m_connectionName;

    Device catalogDev;
    catalogDev.ID = catalogDeviceId;
    catalogDev.loadDevice(conn);
    if (catalogDev.type != QStringLiteral("Catalog"))
        return tr("The selected device is not a catalog.");
    if (catalogDev.archived || deviceIsArchived(virtualDeviceId))   // read-only (DAR-C9, DAR-F37)
        return tr("Failed to assign catalog to device.");

    Device virtualDev;
    virtualDev.ID = virtualDeviceId;
    virtualDev.loadDevice(conn);

    if (Device::isCatalogAssigned(catalogDev.externalID, virtualDeviceId, conn))
        return tr("The catalog is already assigned to this Virtual device.");

    if (!Device::assignCatalogToDevice(&catalogDev, &virtualDev, conn))
        return tr("Failed to assign catalog to device.");

    collection->saveDeviceTableToFile();
    emit deviceListChanged();
    return QString();
}
//----------------------------------------------------------------------
void AppManager::launchFilelight(int deviceId)
{
    Device dev;
    dev.ID = deviceId;
    dev.loadDevice(m_connectionName);
    QString path = (dev.type == QStringLiteral("Catalog") && dev.catalog)
                   ? dev.catalog->sourcePath : dev.path;
    if (!path.isEmpty())
        QProcess::startDetached(QStringLiteral("filelight"), {path});
}
//----------------------------------------------------------------------
QVariantMap AppManager::recordDevicesSnapshot()
{
    const QString conn = m_connectionName;

    // In Memory mode the statistics_device table is empty until loaded from
    // file; without this the "previous" totals below read an empty table and
    // every delta equals the full total. No-op in File/Hosted mode. Mirrors
    // K2's recordAllDeviceStats().
    collection->loadStatisticsDeviceFileToTable();

    auto prevCat = Statistics::latestSnapshotTotals(conn, "Catalog");
    auto prevSto = Statistics::latestSnapshotTotals(conn, "Storage");

    collection->recordDevicesSnapshot(QDateTime::currentDateTime());

    auto newCat = Statistics::latestSnapshotTotals(conn, "Catalog");
    auto newSto = Statistics::latestSnapshotTotals(conn, "Storage");

    QVariantMap result;
    result["newCatalogFileCount"]  = newCat.value(0, 0);
    result["newCatalogFileSize"]   = newCat.value(1, 0);
    result["deltaCatalogFileCount"]= newCat.value(0, 0) - prevCat.value(0, 0);
    result["deltaCatalogFileSize"] = newCat.value(1, 0) - prevCat.value(1, 0);
    result["newStorageFreeSpace"]  = newSto.value(2, 0);
    result["newStorageTotalSpace"] = newSto.value(3, 0);
    result["deltaStorageFree"]     = newSto.value(2, 0) - prevSto.value(2, 0);
    result["deltaStorageTotal"]    = newSto.value(3, 0) - prevSto.value(3, 0);
    return result;
}
//----------------------------------------------------------------------
void AppManager::startSplit(std::function<bool()> split)
{
    // Claimed at once, so that no update starts before the split does. Left alone
    // when another operation already holds it.
    const bool claimed = !m_deviceUpdateIsRunning;
    m_deviceUpdateIsRunning = true;
    setBusyCursor(true);

    // Deferred so the dialog closes and the window repaints before the split
    // blocks this thread (SpecDevicesSplit.md, Progress)
    QTimer::singleShot(kStartDeferralMs, this, [this, split, claimed]() {
        const bool done = split();
        if (done) {
            collection->saveDeviceTableToFile();
            collection->saveCatalogFilterTableToFile();   // the original is deleted
            emit deviceListChanged();
            refreshDeviceList();
        }
        if (claimed)
            m_deviceUpdateIsRunning = false;

        // The page lists the new catalogs on this signal: the cursor is released after it
        emit splitCompleted(done, done ? QString() : tr("Split failed: no catalogs were created."));
        setBusyCursor(false);

        // An update requested meanwhile was queued: start it now
        if (claimed && !m_pendingDeviceUpdates.isEmpty())
            scheduleNextOperation();
    });
}
//----------------------------------------------------------------------
void AppManager::splitCatalogBySubDirectory(int deviceId)
{
    startSplit([this, deviceId]() {
        Device dev;
        dev.ID = deviceId;
        dev.loadDevice(m_connectionName);
        if (dev.archived)   // read-only (DAR-C9)
            return false;

        if (collection->databaseMode == "Memory")
            dev.catalog->loadFoldersToTable();

        return collection->executeSplitBySubDirectory(&dev);
    });
}
//----------------------------------------------------------------------
void AppManager::splitCatalogByFileType(int deviceId, bool verifyFirst)
{
    Device *dev = new Device();
    dev->ID = deviceId;
    dev->loadDevice(m_connectionName);
    if (dev->archived) {   // read-only (DAR-C9)
        delete dev;
        emit splitCompleted(false, tr("Split failed: no catalogs were created."));
        return;
    }

    auto performSplit = [this, dev]() {
        startSplit([this, dev]() {
            const bool done = collection->executeSplitByFileType(dev);
            delete dev;
            return done;
        });
    };

    if (!verifyFirst) {
        performSplit();
        return;
    }

    // Verify MIME types first, then split (MIV-F6)
    runMimeVerification(dev, [this, dev, performSplit](int mismatchCount, const QString &, const QString &error) {
        if (mismatchCount < 0) {
            // The split result dialog is plain text
            emit splitCompleted(false, tr("MIME verification failed:<br/>%1").arg(error).replace(QStringLiteral("<br/>"), QStringLiteral("\n")));
            delete dev;
            return;
        }
        performSplit();
    });
}
//----------------------------------------------------------------------
void AppManager::verifyMimeTypes(int deviceId)
{
    Device *dev = new Device();
    dev->ID = deviceId;
    dev->loadDevice(m_connectionName);
    if (dev->type != QLatin1String("Catalog") || !dev->active || !dev->catalog || dev->archived) {
        delete dev;
        return;
    }
    runMimeVerification(dev, [this, dev](int mismatchCount, const QString &reportPath, const QString &error) {
        delete dev;
        emit mimeVerificationFinished(mismatchCount, reportPath, error);
    });
}
//----------------------------------------------------------------------
void AppManager::runMimeVerification(Device *dev,
                                     std::function<void(int, const QString &, const QString &)> onDone)
{
    // Refused while another device operation or a search runs (MIV-F2)
    if (m_deviceUpdateIsRunning || m_catalogIsCreating || m_searchIsRunning) {
        onDone(-1, QString(), tr("A device operation is already running."));
        return;
    }

    m_deviceUpdateIsRunning  = true;
    m_deviceUpdateStatusText = StatusBarMessageBuilder()
                                   .setOperation(tr("Verify MIME types"))
                                   .setStatus(tr("In Progress"))
                                   .setCatalogName(dev->name)
                                   .build();
    emit deviceUpdateStateChanged();
    emit deviceUpdateStatusChanged();

    // Deferred one event-loop turn so the activity panel paints before the scan
    // blocks the GUI thread — same reason as in createCatalog().
    QTimer::singleShot(kStartDeferralMs, this, [this, dev, onDone]() {
        // Memory mode: the job reads and updates the file table (MIV-F5)
        if (collection->databaseMode == "Memory") {
            QMutex mutex;
            bool stop = false;
            dev->catalog->loadCatalogFileListToTable(mutex, stop);
        }

        CatalogJobStoppable *job = new CatalogJobStoppable(this);
        // The report goes to the browse folder: Hosted mode has no collection folder
        job->configureOperation(dev, CatalogJobStoppable::VerifyMimeTypes,
                                collection->databaseMode, getCollectionBrowsePath(), m_connectionName);

        auto finish = [this, job, onDone](int mismatchCount, const QString &reportPath, const QString &error) {
            job->deleteLater();
            m_deviceUpdateIsRunning = false;
            m_deviceUpdateStatusText.clear();
            emit deviceUpdateStateChanged();
            emit deviceUpdateStatusChanged();
            onDone(mismatchCount, reportPath, error);
        };
        connect(job, &CatalogJobStoppable::catalogProgress, this,
                [this, dev](qint64 processed, qint64 total, const QString &) {
                    m_deviceUpdateStatusText = StatusBarMessageBuilder()
                                                   .setOperation(tr("Verify MIME types"))
                                                   .setStatus(tr("In Progress"))
                                                   .setCatalogName(dev->name)
                                                   .setProcess(tr("Evaluated"), processed, total)
                                                   .build();
                    emit deviceUpdateStatusChanged();
                });
        connect(job, &CatalogJobStoppable::mimeVerificationCompleted, this,
                [this, dev, finish](int mismatchCount, const QString &reportPath) {
                    // Memory mode: keep the verified types in the .idx (MIV-F5)
                    dev->catalog->saveCatalogToFile(collection->databaseMode, collection->folder);
                    finish(mismatchCount, reportPath, QString());
                });
        connect(job, &CatalogJobStoppable::catalogOperationError, this,
                [finish](const QString &error) { finish(-1, QString(), error); });

        job->processCatalog();
    });
}
//----------------------------------------------------------------------
QVariantMap AppManager::verifyDeviceChecksums(int deviceId)
{
    Device dev;
    dev.ID = deviceId;
    dev.loadDevice(m_connectionName);

    if (!dev.catalog) return QVariantMap{{ "error", tr("Device has no catalog.") }};

    if (collection->databaseMode == "Memory") {
        bool stop = false;
        QMutex mutex;
        dev.catalog->loadCatalogFileListToTable(mutex, stop);
    }

    int total = FileChecksum::countFilesWithChecksum(m_connectionName, dev.externalID);
    if (total == 0)
        return QVariantMap{{ "noChecksums", true }, { "verified", 0 }, { "mismatches", 0 }, { "missing", 0 }};

    bool continueFlag = true;
    auto shouldContinue = [&]() { return continueFlag; };
    auto progressCb = [this](int current, int total, const QString &) {
        m_deviceUpdateStatusText = tr("Verifying checksums: %1 / %2").arg(current).arg(total);
        emit deviceUpdateStatusChanged();
        QCoreApplication::processEvents();
    };

    auto res = FileChecksum::verifyCatalogChecksums(
        m_connectionName,
        dev.externalID, dev.catalog->sourcePath,
        shouldContinue, progressCb);

    m_deviceUpdateStatusText.clear();
    emit deviceUpdateStatusChanged();

    QVariantMap result;
    result["noChecksums"] = false;
    result["total"]       = total;
    result["verified"]    = res.verified;
    result["mismatches"]  = res.mismatches;
    result["missing"]     = res.missing;
    QStringList mm; for (const auto &f : res.mismatchedFiles) mm << f;
    QStringList ms; for (const auto &f : res.missingFiles)    ms << f;
    result["mismatchedFiles"] = mm;
    result["missingFiles"]    = ms;
    return result;
}
//----------------------------------------------------------------------
void AppManager::duplicateDevice(int deviceId, const QString &deviceName)
{
    // One operation at a time (DDU-F11)
    if (exportIsBlocked() || m_exploreLoadIsRunning
        || (m_deviceUpdateManager && m_deviceUpdateManager->operationRunning())) {
        emit duplicateCompleted(tr("A device operation is already running."));
        return;
    }

    if (deviceIsArchived(deviceId)) {   // read-only (DAR-C9)
        emit duplicateCompleted(tr("Failed to duplicate device."));
        return;
    }

    // Claimed at once, so that nothing else starts before the copy does
    m_deviceUpdateIsRunning  = true;
    m_deviceUpdateStatusText = StatusBarMessageBuilder()
                                   .setStatus(tr("In Progress"))
                                   .setCatalogName(deviceName)
                                   .build();
    setBusyCursor(true);
    emit deviceUpdateStateChanged();
    emit deviceUpdateStatusChanged();

    // Deferred so the busy state paints before the copy blocks this thread (DDU-F15)
    QTimer::singleShot(kStartDeferralMs, this, [this, deviceId]() {
        const bool copied = collection->duplicateDevice(deviceId) > 0;

        m_deviceUpdateIsRunning = false;
        m_deviceUpdateStatusText.clear();
        setBusyCursor(false);
        emit deviceUpdateStateChanged();
        emit deviceUpdateStatusChanged();
        if (copied)
            refreshDeviceList();
        emit duplicateCompleted(copied ? QString() : tr("Failed to duplicate device."));

        // An update requested meanwhile was queued: start it now
        if (!m_pendingDeviceUpdates.isEmpty())
            scheduleNextOperation();
    });
}
//----------------------------------------------------------------------
QString AppManager::unassignDevice(int deviceId, int parentId)
{
    const QString conn = m_connectionName;
    if (deviceIsArchived(deviceId) || !Device::unassignFromDevice(deviceId, parentId, conn))
        return tr("Failed to unassign device.");
    if (collection->databaseMode == "Memory")
        collection->saveDeviceTableToFile();
    emit deviceListChanged();
    refreshDeviceList();
    return QString();
}
//----------------------------------------------------------------------
QString AppManager::importFromVVV(const QString &path)
{
    QFile sourceFile(path);

    if (!sourceFile.open(QIODevice::ReadOnly))
        return tr("Could not open file.");

    QTextStream ts(&sourceFile);
    QString line = ts.readLine();
    if (!line.startsWith("Volume")) {
        sourceFile.close();
        return tr("File format not recognized (expected VVV CSV).");
    }

    QString dt = "_" + QDateTime::currentDateTime().toString("yy-MM-dd hh-mm-ss");
    QSet<QString> uniqueNames;
    while (!ts.atEnd()) {
        line = ts.readLine();
        if (line.isEmpty()) continue;
        QStringList f = line.split('\t');
        if (f.count() == 7) {
            QString n = QString(f[0]).remove('"').replace('/', '_') + dt;
            uniqueNames.insert(n);
        }
    }
    sourceFile.close();

    if (uniqueNames.isEmpty())
        return tr("No catalog data found in file.");

    // Create virtual device to host imported catalogs
    Device importVirtual;
    importVirtual.generateDeviceID();
    importVirtual.type     = "Virtual";
    importVirtual.name     = "imports from VVV" + dt;
    importVirtual.parentID = 0;
    importVirtual.groupID  = 1;
    importVirtual.path     = "/import";
    importVirtual.dateTimeUpdated = QDateTime::currentDateTime();
    importVirtual.insertDevice();
    collection->saveDeviceTableToFile();

    QMap<QString, Device*>  nameToDev;

    for (const QString &catName : uniqueNames) {
        Device *d = new Device();
        d->generateDeviceID();
        // Catalog names are unique among devices (STI-C18): a clash gets " (2)",
        // " (3)"… as Collection Import does.
        d->name     = catName;
        for (int suffix = 2; d->verifyDeviceNameExists(); ++suffix)
            d->name = QString("%1 (%2)").arg(catName).arg(suffix);
        d->type     = "Catalog";
        d->parentID = importVirtual.ID;
        d->groupID  = 1;
        d->path     = "/import";
        d->catalog->generateID();
        d->externalID = d->catalog->ID;
        d->dateTimeUpdated = QDateTime::currentDateTime();
        d->insertDevice();
        d->catalog->name        = d->name;
        d->catalog->filePath    = collection->folder + "/" + d->name + ".idx";
        d->catalog->sourcePath  = "/import";
        d->catalog->includeHidden     = 1;
        d->catalog->includeSymblinks  = 0;
        d->catalog->isFullDevice      = 0;
        d->catalog->includeMetadata   = Catalog::METADATA_NONE;
        d->catalog->appVersion        = currentVersion;
        d->catalog->insertCatalog();
        nameToDev[catName] = d;
    }

    // Second pass: group the file lines by catalog. No clearing of the
    // file/folder tables: in File and Hosted mode they hold every catalog.
    struct CatalogFiles { QList<QString> names, folders, dates; QList<qint64> sizes; };
    QMap<QString, CatalogFiles> filesByCatalog;

    if (!sourceFile.open(QIODevice::ReadOnly))
        return tr("Could not open file: %1").arg(path);
    ts.setDevice(&sourceFile);
    ts.readLine(); // skip header
    while (!ts.atEnd()) {
        line = ts.readLine();
        if (line.isEmpty()) continue;
        QStringList f = line.split('\t');
        if (f.count() != 7) continue;
        QString catName = QString(f[0]).remove('"').replace('/', '_') + dt;
        if (!nameToDev.contains(catName)) continue;
        CatalogFiles &files = filesByCatalog[catName];
        files.names   << QString(f[2]).remove('"');
        files.folders << "/import" + QString(f[1]).remove('"');
        files.sizes   << f[3].toLongLong();
        files.dates   << f[5];
    }
    sourceFile.close();

    // Insert, count, and write the Memory-mode .idx files (core)
    for (auto it = nameToDev.begin(); it != nameToDev.end(); ++it) {
        Device *d = it.value();
        const CatalogFiles files = filesByCatalog.value(it.key());
        d->catalog->insertFileList(files.names, files.folders, files.sizes, files.dates, "/import");
        d->catalog->updateFileCount();
        d->catalog->updateTotalFileSize();
        d->totalFileCount = d->catalog->fileCount;
        d->totalFileSize  = d->catalog->totalFileSize;
        d->saveDevice();
        d->catalog->saveCatalogToFile(collection->databaseMode, collection->folder);
        d->catalog->saveFoldersToFile(collection->databaseMode, collection->folder);
    }

    qDeleteAll(nameToDev);
    importVirtual.updateNumbersFromChildren();
    collection->saveDeviceTableToFile();
    if (collection->databaseMode == "Memory")
        collection->loadCatalogFilesToTable();

    refreshAllUI();
    return QString();
}
//----------------------------------------------------------------------

// Device edit
//----------------------------------------------------------------------
QVariantMap AppManager::getDeviceDetails(int deviceId) const
{
    const QString conn = m_connectionName;
    Device dev;
    dev.ID = deviceId;
    dev.loadDevice(conn);

    QVariantMap r;
    r["type"]     = dev.type;
    r["name"]     = dev.name;
    r["parentId"] = dev.parentID;
    r["path"]     = dev.path;
    r["deviceId"] = dev.ID;
    r["groupId"]  = dev.groupID;
    r["comment"]  = dev.comment;

    if (dev.type == "Catalog") {
        r["fileType"]        = dev.catalog->fileType;
        r["includeSubDir"]   = dev.catalog->includeSubDir;
        r["includeHidden"]   = dev.catalog->includeHidden;
        r["includeMetadata"] = dev.catalog->includeMetadata;
        r["includeChecksum"] = dev.catalog->includeChecksum;
        r["isFullDevice"]    = dev.catalog->isFullDevice;
        r["searchResults"]   = (dev.catalog->sourceType == Catalog::SOURCE_SEARCH_RESULTS);
        // Shown in place of the path these catalogs do not have, never saved (SRS-C10)
        r["searchResultsText"] = tr("Search Results");
        r["excludeFolders"]  = dev.catalog->getExcludeFolders();
    } else if (dev.type == "Storage") {
        // The user's number (STI-F10); device_external_id is the internal key and
        // is not shown or editable.
        r["storageExtId"]         = dev.storage->userID;
        r["storageType"]          = dev.storage->type;
        r["storageLabel"]         = dev.storage->label;
        r["storageFileSystem"]    = dev.storage->fileSystem;
        r["totalSpace"]           = (qlonglong)dev.totalSpace;
        r["freeSpace"]            = (qlonglong)dev.freeSpace;
        r["storageBrand"]         = dev.storage->brand;
        r["storageModel"]         = dev.storage->model;
        r["storageSerialNumber"]  = dev.storage->serialNumber;
        r["storageBuildDate"]     = dev.storage->buildDate;
        r["storageComment1"]      = dev.storage->comment1;
        r["storageComment2"]      = dev.storage->comment2;
        r["storageComment3"]      = dev.storage->comment3;
        r["storagePicturePath"]   = dev.storage->picturePath;
    }
    return r;
}
//----------------------------------------------------------------------
QString AppManager::saveDeviceBasicFields(int deviceId, const QString &name, int parentId, const QString &path, const QString &comment)
{
    const QString conn = m_connectionName;
    Device dev;
    dev.ID = deviceId;
    dev.loadDevice(conn);
    if (dev.archived) {   // read-only (DAR-C9); the page is closed when its device is archived
        qWarning() << "AppManager: archived device not changed:" << deviceId;
        return {};
    }

    // Remember the parent the device had before this edit, so a re-parent can
    // refresh the chain it was moved away from (see end of method).
    const int previousParentId = dev.parentID;
    const QString previousName = dev.name;

    // Device id 1 is the reserved " Physical Group" root: its parent is fixed at
    // root (which keeps it in the Physical group, id 0). Force it here so no UI
    // path — including a stale parent picker — can ever re-parent it.
    if (deviceId == 1)
        parentId = 0;

    // Name uniqueness for Catalog
    if (dev.type == "Catalog" && name != dev.name) {
        Device check;
        check.name = name;
        if (check.verifyDeviceNameExists())
            return tr("There is already a catalog with this name: %1\nChoose a different name.").arg(name);
    }

    dev.name = name;
    // loadDevice() above populated the comment, so the full-row UPDATE in
    // saveDevice() cannot blank it (SpecDeviceComment.md DCM-C2).
    dev.comment = comment;
    dev.path = Catalog::normalizeSourcePath(path);
    dev.catalog->sourcePath = dev.path;

    // Parent + groupId cascade
    Device newParent;
    newParent.ID = parentId;
    if (parentId > 0)
        newParent.loadDevice(conn);

    if (dev.type == "Catalog" && dev.groupID == 0 && parentId > 0
        && newParent.type != "Storage") {
        return tr("A Catalog in the Physical group can only be set under a Storage device.");
    }

    // At root (parentId 0) keep the device's current group. K2 forced group 1
    // here ("root == Virtual"), but the seeded " Physical Group" (device id 1)
    // is a group-0 device that lives at root — forcing 1 would cascade-flip the
    // whole physical hierarchy into the Virtual group. Combined with the
    // same-group parent filter, the group can now never change on edit.
    int newGroupId = (parentId == 0) ? dev.groupID : newParent.groupID;
    if (dev.groupID != newGroupId) {
        dev.loadDevice(conn); // reload to get deviceIDList
        Device sub;
        for (int id : dev.deviceIDList) {
            sub.ID = id;
            sub.loadDevice(conn);
            sub.groupID = newGroupId;
            sub.saveDevice();
        }
    }

    dev.parentID = parentId;
    dev.groupID  = newGroupId;
    dev.saveDevice();

    // A catalog's synced copies of its name (SpecStorageIdentity.md STI-F14)
    if (name != previousName)
        dev.writeNameCopies(collection->databaseMode);

    // On a re-parent, recompute the file count / size / space of the parent the
    // device left and the parent it joined, then propagate up to their Virtual
    // ancestors — otherwise Storage and upper Virtual devices keep stale totals.
    // Mirrors K2 saveDeviceForm, which updates both the previous and new parent
    // chains (updateNumbersFromChildren + updateParentsNumbers on each).
    if (previousParentId != parentId) {
        if (previousParentId > 0) {
            Device oldParent;
            oldParent.ID = previousParentId;
            oldParent.loadDevice(conn);
            oldParent.updateNumbersFromChildren();
            oldParent.updateParentsNumbers();
        }
        if (parentId > 0) {
            Device newParentChain;
            newParentChain.ID = parentId;
            newParentChain.loadDevice(conn);
            newParentChain.updateNumbersFromChildren();
            newParentChain.updateParentsNumbers();
        }
    }

    collection->saveDeviceTableToFile();
    return {};
}
//----------------------------------------------------------------------
QVariantMap AppManager::checkCatalogOptionChanges(int deviceId, const QString &fileType, bool includeSubDir,
                                                   bool includeHidden,
                                                   const QString &includeMetadata, const QString &includeChecksum,
                                                   bool isFullDevice) const
{
    const QString conn = m_connectionName;
    Device prev;
    prev.ID = deviceId;
    prev.loadDevice(conn);

    QStringList changedFields;
    bool rescanNeeded = false;

    if (fileType != prev.catalog->fileType) {
        changedFields << tr("File type: %1 → %2").arg(prev.catalog->fileType, fileType);
        rescanNeeded = true;
    }
    if (includeSubDir != prev.catalog->includeSubDir) {
        changedFields << tr("Include subfolders: %1 → %2")
                             .arg(prev.catalog->includeSubDir ? tr("yes") : tr("no"),
                                  includeSubDir               ? tr("yes") : tr("no"));
        rescanNeeded = true;
    }
    if (includeHidden != prev.catalog->includeHidden) {
        changedFields << tr("Include hidden: %1 → %2")
                             .arg(prev.catalog->includeHidden ? tr("All") : tr("None"),
                                  includeHidden              ? tr("All") : tr("None"));
        rescanNeeded = true;
    }
    if (includeMetadata != prev.catalog->includeMetadata) {
        changedFields << tr("Include metadata: %1 → %2").arg(prev.catalog->includeMetadata, includeMetadata);
        rescanNeeded = true;
    }
    if (includeChecksum != prev.catalog->includeChecksum) {
        changedFields << tr("Include checksum: %1 → %2").arg(prev.catalog->includeChecksum, includeChecksum);
        bool toNone = (prev.catalog->includeChecksum != Catalog::CHECKSUM_NONE
                       && includeChecksum == Catalog::CHECKSUM_NONE);
        if (!toNone) rescanNeeded = true;
    }
    if (isFullDevice != prev.catalog->isFullDevice) {
        changedFields << tr("Is full device: %1 → %2")
                             .arg(prev.catalog->isFullDevice ? tr("yes") : tr("no"),
                                  isFullDevice               ? tr("yes") : tr("no"));
        rescanNeeded = true;
    }

    QVariantMap result;
    result["needsConfirmation"] = !changedFields.isEmpty();
    result["message"]           = changedFields.join('\n');
    result["rescanNeeded"]      = rescanNeeded;
    return result;
}
//----------------------------------------------------------------------
QString AppManager::saveCatalogOptions(int deviceId, const QString &fileType, bool includeSubDir,
                                        bool includeHidden,
                                        const QString &includeMetadata, const QString &includeChecksum,
                                        bool isFullDevice)
{
    const QString conn = m_connectionName;
    Device dev;
    dev.ID = deviceId;
    dev.loadDevice(conn);
    if (dev.archived) {   // read-only (DAR-C9); the page is closed when its device is archived
        qWarning() << "AppManager: archived device not changed:" << deviceId;
        return {};
    }

    const QString prevMetadata = dev.catalog->includeMetadata;

    dev.catalog->fileType        = fileType;
    dev.catalog->includeSubDir   = includeSubDir;
    dev.catalog->includeHidden   = includeHidden;
    dev.catalog->includeMetadata = includeMetadata;
    dev.catalog->includeChecksum = includeChecksum;
    dev.catalog->isFullDevice    = isFullDevice;

    dev.catalog->saveCatalog();
    dev.catalog->updateCatalogFileHeaders(collection->databaseMode);
    dev.catalog->renameCatalogFile(dev.name);

    if (prevMetadata != includeMetadata)
        dev.catalog->handleMetadataTransition(prevMetadata, includeMetadata);

    return {};
}
//----------------------------------------------------------------------
QString AppManager::saveStorageDetails(int deviceId, const QVariantMap &fields)
{
    const QString conn = m_connectionName;
    Device dev;
    dev.ID = deviceId;
    dev.loadDevice(conn);
    if (dev.archived) {   // read-only (DAR-C9); the page is closed when its device is archived
        qWarning() << "AppManager: archived device not changed:" << deviceId;
        return {};
    }

    // The form edits the user's number, never device_external_id / storage_id
    // (STI-C1, STI-C6). The previous code reassigned dev.externalID here and then
    // matched the UPDATE below on the already-new value, so on an ID change the
    // whole statement matched nothing: every storage field was silently discarded
    // while dev.saveDevice() had already re-pointed the device row — an orphan.
    const int newUserId = fields.value("storageExtId", dev.storage->userID).toInt();
    // A duplicate warns and the save proceeds (STI-F5); the number is the user's
    // label for a disk, not a key.
    const bool userIdIsDuplicate =
        (newUserId != dev.storage->userID)
        && Device::storageUserIDExists(newUserId, dev.externalID, conn);

    dev.totalSpace = fields.value("totalSpace", (qlonglong)dev.totalSpace).toLongLong();
    dev.freeSpace  = fields.value("freeSpace",  (qlonglong)dev.freeSpace).toLongLong();
    dev.saveDevice();

    dev.storage->type         = fields.value("storageType",         dev.storage->type).toString();
    dev.storage->label        = fields.value("storageLabel",        dev.storage->label).toString();
    dev.storage->fileSystem   = fields.value("storageFileSystem",   dev.storage->fileSystem).toString();
    dev.storage->brand        = fields.value("storageBrand",        dev.storage->brand).toString();
    dev.storage->model        = fields.value("storageModel",        dev.storage->model).toString();
    dev.storage->serialNumber = fields.value("storageSerialNumber", dev.storage->serialNumber).toString();
    dev.storage->buildDate    = fields.value("storageBuildDate",    dev.storage->buildDate).toString();
    dev.storage->comment1     = fields.value("storageComment1",     dev.storage->comment1).toString();
    dev.storage->comment2     = fields.value("storageComment2",     dev.storage->comment2).toString();
    dev.storage->comment3     = fields.value("storageComment3",     dev.storage->comment3).toString();
    dev.storage->picturePath  = fields.value("storagePicturePath",  dev.storage->picturePath).toString();

    dev.storage->totalSpace = dev.totalSpace;
    dev.storage->freeSpace  = dev.freeSpace;
    dev.storage->userID     = newUserId;
    const QString error = dev.storage->saveStorage();
    if (!error.isEmpty())
        return error;

    collection->saveStorageTableToFile();

    if (userIdIsDuplicate)
        emit storageUserIdDuplicate();
    return {};
}
//----------------------------------------------------------------------
void AppManager::triggerDeviceRescan(int deviceId)
{
    // Delegate rather than drive the manager directly. Calling
    // updateDeviceHierarchy() here set no running flag, so the activity panel
    // never showed the work and nothing reported its progress or completion;
    // it also bypassed the queue, so a rescan could start on top of another
    // operation. updateDevice() is the one entry point that does all of that.
    updateDevice(deviceId);
}
//----------------------------------------------------------------------
void AppManager::triggerStoragePathReplace(int deviceId, const QString &previousPath, const QString &newPath)
{
    // Requested through the queue, exactly like a device update (DSR-C6): driving
    // DeviceUpdateManager directly set no running flag, so the replacement was
    // invisible in the activity panel and could start on top of another operation.
    // Refused rather than queued while a search runs, for the reason updateDevice()
    // gives: nothing drains the queue when a search ends.
    if (m_searchIsRunning) {
        qWarning() << "AppManager::triggerStoragePathReplace: refused, a search is running";
        return;
    }

    Device dev;
    dev.ID = deviceId;
    dev.loadDevice(m_connectionName);

    if (m_deviceUpdateIsRunning || (m_deviceUpdateManager && m_deviceUpdateManager->operationRunning())) {
        enqueueReplaceRoot(deviceId, dev.name, previousPath, newPath);
        return;
    }

    m_isBatchUpdate = false;
    // The replacement has no report of its own: onDevicePageUpdateCompleted()
    // returns before building one (DSR-F8).
    enqueueReplaceRoot(deviceId, dev.name, previousPath, newPath);
    startNextDeviceUpdate();
}
//----------------------------------------------------------------------
QStringList AppManager::getDeviceExcludeFolders(int deviceId) const
{
    Device dev;
    dev.ID = deviceId;
    dev.loadDevice(m_connectionName);
    if (dev.type != "Catalog") return {};
    return dev.catalog->getExcludeFolders();
}
//----------------------------------------------------------------------
bool AppManager::addDeviceExcludeFolder(int deviceId, const QString &path)
{
    Device dev;
    dev.ID = deviceId;
    dev.loadDevice(m_connectionName);
    if (dev.type != "Catalog" || dev.archived) return false;
    bool ok = dev.catalog->addExcludeFolder(path.trimmed());
    if (ok) collection->saveCatalogFilterTableToFile();
    return ok;
}
//----------------------------------------------------------------------
bool AppManager::removeDeviceExcludeFolder(int deviceId, const QString &path)
{
    Device dev;
    dev.ID = deviceId;
    dev.loadDevice(m_connectionName);
    if (dev.type != "Catalog" || dev.archived) return false;
    bool ok = dev.catalog->removeExcludeFolder(path);
    if (ok) collection->saveCatalogFilterTableToFile();
    return ok;
}

// Explore page
//----------------------------------------------------------------------
QVariantMap AppManager::exploreOpenCatalog(int deviceId)
{
    QVariantMap result;
    result[QStringLiteral("deviceId")] = deviceId;

    // A load is running: this request arrived through its pumped event loop.
    // It must not nest; it replaces any earlier pending one and stops the
    // running load, then runs once that load has returned (EXP-F31, EXP-C23).
    if (m_exploreLoadIsRunning) {
        if (deviceId != m_exploreLoadingId) {
            m_explorePendingId = deviceId;
            QMutexLocker locker(&m_exploreMutex);
            m_exploreStopRequested = true;
        }
        result[QStringLiteral("deferred")] = true;
        return result;
    }

    // One operation at a time (EXP-F32, OPQ-F20)
    if (m_catalogIsCreating || m_deviceUpdateIsRunning || m_searchIsRunning
        || (m_deviceUpdateManager && m_deviceUpdateManager->operationRunning())) {
        result[QStringLiteral("refused")] = true;
        result[QStringLiteral("message")] = tr("A device operation is already running.");
        return result;
    }

    // Read into a separate device: Explore keeps reading the catalog it shows
    // until the new one is fully loaded (EXP-C24).
    const QString conn = m_connectionName;
    Device candidate;
    candidate.catalog->setConnectionName(conn);
    candidate.setConnectionName(conn);
    candidate.ID = deviceId;
    candidate.loadDevice(conn);

    if (candidate.type != QLatin1String("Catalog")) {
        result[QStringLiteral("success")] = false;
        result[QStringLiteral("message")] = tr("Selected device is not a catalog");
        return result;
    }

    // Memory mode with files to load: reported, stoppable, and started after
    // the panel has reached the screen (EXP-F28, OPQ-F11, OPQ-C13). Core's
    // own test decides whether there is anything to load (EXP-C22, EXP-F29).
    if (collection->databaseMode == QLatin1String("Memory")
        && candidate.catalog->dateLoaded < candidate.catalog->dateUpdated) {
        m_exploreLoadIsRunning = true;
        m_exploreLoadingId     = deviceId;
        m_exploreStopRequested = false;
        m_exploreStatusText = StatusBarMessageBuilder()
                                  .setOperation(tr("Explore"))
                                  .setStatus(tr("In Progress"))
                                  .setDeviceContext(1, 1, candidate.name)
                                  .build();
        emit exploreLoadStateChanged();
        emit exploreStatusTextChanged();
        QTimer::singleShot(kStartDeferralMs, this, [this, deviceId]() { runExploreLoad(deviceId); });
        result[QStringLiteral("loading")] = true;
        return result;
    }

    return finishExploreOpen(deviceId);
}
//----------------------------------------------------------------------
void AppManager::runExploreLoad(int deviceId)
{
    const QString conn = m_connectionName;
    Device candidate;
    candidate.catalog->setConnectionName(conn);
    candidate.setConnectionName(conn);
    candidate.ID = deviceId;
    candidate.loadDevice(conn);

    // Progress keeps the window alive and the Stop reachable: the load runs
    // on this thread, as Search's Memory-mode load does (EXP-C22).
    int loaded = 0, total = 0;
    const QString name = candidate.name;
    auto build = [this, &name](const QString &status, int n, int of) {
        StatusBarMessageBuilder builder;
        builder.setOperation(tr("Explore")).setStatus(status).setDeviceContext(1, 1, name);
        if (of > 0)
            builder.setProcess(tr("Loaded"), n, of);
        return builder.build();
    };
    const QMetaObject::Connection progress = connect(candidate.catalog, &Catalog::loadProgress, this,
        [&](int filesLoaded, int totalFiles) {
            loaded = filesLoaded;
            total  = totalFiles;
            m_exploreStatusText = build(tr("In Progress"), loaded, total);
            emit exploreStatusTextChanged();
            QCoreApplication::processEvents();
        }, Qt::DirectConnection);

    candidate.catalog->loadFoldersToTable();
    QCoreApplication::processEvents();
    if (!m_exploreStopRequested)
        candidate.catalog->loadCatalogFileListToTable(m_exploreMutex, m_exploreStopRequested);
    disconnect(progress);

    const bool stopped = m_exploreStopRequested;
    m_exploreLoadIsRunning = false;
    m_exploreLoadingId     = -1;
    m_exploreStopRequested = false;

    QVariantMap info;
    info[QStringLiteral("deviceId")] = deviceId;
    if (stopped) {
        // Interrupted by a newer open: no final line, the next load follows
        // at once (EXP-F31). Stopped by the user: Cancelled (EXP-F30).
        m_exploreStatusText = (m_explorePendingId >= 0) ? QString()
                                                        : build(tr("Cancelled"), loaded, total);
        info[QStringLiteral("stopped")] = true;
    } else {
        m_exploreStatusText = build(tr("Completed"), total, total);
        info = finishExploreOpen(deviceId);
    }
    emit exploreStatusTextChanged();
    emit exploreLoadStateChanged();
    emit exploreCatalogOpened(info);

    if (m_explorePendingId >= 0) {
        const int next = m_explorePendingId;
        m_explorePendingId = -1;
        emit exploreOpenPending(next);
    }
}
//----------------------------------------------------------------------
void AppManager::stopExploreLoad()
{
    QMutexLocker locker(&m_exploreMutex);
    if (m_exploreLoadIsRunning)
        m_exploreStopRequested = true;
}
//----------------------------------------------------------------------
// Switches Explore to the catalog, once nothing is left to load (EXP-C24).
QVariantMap AppManager::finishExploreOpen(int deviceId)
{
    QVariantMap result;
    const QString conn = m_connectionName;

    exploreDevice->catalog->setConnectionName(conn);
    exploreDevice->setConnectionName(conn);
    exploreDevice->ID = deviceId;
    exploreDevice->loadDevice(conn);

    if (collection->databaseMode == QLatin1String("Memory"))
        exploreDevice->catalog->loadFoldersToTable();   // no-op when already in memory

    int folderCount = Catalog::getExploreFolderCount(conn, exploreDevice->externalID);

    result[QStringLiteral("deviceId")]    = deviceId;
    result[QStringLiteral("success")]     = true;
    result[QStringLiteral("name")]        = exploreDevice->name;
    result[QStringLiteral("path")]        = exploreDevice->path;
    result[QStringLiteral("externalId")]  = exploreDevice->externalID;
    result[QStringLiteral("folderCount")] = folderCount;
    return result;
}
//----------------------------------------------------------------------
QVariantList AppManager::getExploreFolders()
{
    QVariantList result;
    if (exploreDevice->externalID == 0) return result;

    const QString conn = m_connectionName;
    const QString catalogPath = exploreDevice->path;
    int pos = catalogPath.lastIndexOf(QLatin1Char('/'));
    // A path with no separator (the empty one of a search-results catalog) gets an
    // empty, non-null root, as K2 ExploreTreeModel: a null QString binds as SQL
    // NULL and REPLACE(folder_path, NULL, '') returns NULL, emptying the tree
    const QString pathRoot = (pos >= 0) ? catalogPath.left(pos) : QStringLiteral("");

    QList<FolderNode*> nodes = FolderTreeLoader::loadExploreTree(conn, exploreDevice->externalID, pathRoot);

    // Siblings in K2's tree order, which is also the file list's: the query's
    // binary ORDER BY put "_dir" after "Zeta" (EXP-F33, as K2 ExploreTreeView).
    const bool caseSensitive = m_fileSortCaseSensitive;
    auto nameLess = [caseSensitive](const FolderNode *a, const FolderNode *b) {
        return caseSensitive ? a->name < b->name
                             : QString::compare(a->name, b->name, Qt::CaseInsensitive) < 0;
    };

    std::function<void(QList<FolderNode*>, int)> flatten;
    flatten = [&](QList<FolderNode*> list, int level) {
        std::stable_sort(list.begin(), list.end(), nameLess);
        for (FolderNode *node : list) {
            QVariantMap item;
            item[QStringLiteral("name")]      = node->name;
            item[QStringLiteral("fullPath")]  = node->fullPath;
            item[QStringLiteral("level")]     = level;
            item[QStringLiteral("fileCount")] = node->fileCount;
            result.append(item);
            if (!node->children.isEmpty())
                flatten(node->children, level + 1);
        }
    };
    flatten(nodes, 0);
    qDeleteAll(nodes);

    return result;
}
//----------------------------------------------------------------------
QVariantList AppManager::getExploreEntries(const QString &folderPath, bool showFolders, bool showSubFolders)
{
    QVariantList result;
    if (exploreDevice->externalID == 0) return result;

    const QString conn = m_connectionName;
    const QList<Catalog::ExploreFileEntry> entries = Catalog::getExploreEntries(
        conn, exploreDevice->externalID, folderPath, showFolders, showSubFolders);

    for (const Catalog::ExploreFileEntry &e : entries) {
        QVariantMap item;
        item[QStringLiteral("name")]                 = e.name;
        item[QStringLiteral("size")]                 = e.size;
        item[QStringLiteral("dateUpdated")]          = e.dateUpdated;
        item[QStringLiteral("folderPath")]           = e.folderPath;
        item[QStringLiteral("fullPath")]             = e.fullPath;
        item[QStringLiteral("entryType")]            = e.entryType;
        item[QStringLiteral("fileType")]             = e.fileType;
        item[QStringLiteral("mimeType")]             = e.mimeType;
        item[QStringLiteral("videoDurationSeconds")] = e.videoDurationSeconds;
        item[QStringLiteral("audioArtist")]          = e.audioArtist;
        item[QStringLiteral("audioAlbum")]           = e.audioAlbum;
        item[QStringLiteral("audioTitle")]           = e.audioTitle;
        item[QStringLiteral("checksumSha256")]       = e.checksumSha256;
        result.append(item);
    }
    return result;
}
//----------------------------------------------------------------------
void AppManager::loadExploreEntries(const QString &folderPath, bool showFolders, bool showSubFolders)
{
    if (!m_exploreFilesModel) return;
    if (exploreDevice->externalID == 0) {
        m_exploreFilesModel->clear();
        return;
    }
    const QList<Catalog::ExploreFileEntry> entries = Catalog::getExploreEntries(
        m_connectionName, exploreDevice->externalID, folderPath, showFolders, showSubFolders);
    m_exploreFilesModel->populate(entries);
}
//----------------------------------------------------------------------
void AppManager::exploreRemoveRow(int proxyRow)
{
    if (!m_exploreSortModel || !m_exploreFilesModel) return;
    QModelIndex proxyIdx  = m_exploreSortModel->index(proxyRow, 0);
    QModelIndex sourceIdx = m_exploreSortModel->mapToSource(proxyIdx);
    if (sourceIdx.isValid())
        m_exploreFilesModel->removeEntry(sourceIdx.row());
}
//----------------------------------------------------------------------
void AppManager::sortSearch(int column, int order)
{
    if (!m_searchSortModel) return;
    m_searchSortModel->sort(column, order);
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    settings.setValue("Search/lastSearchSortSection", column);
    settings.setValue("Search/lastSearchSortOrder",   order);
}
//----------------------------------------------------------------------
void AppManager::sortExplore(int column, int order)
{
    if (!m_exploreSortModel) return;
    m_exploreSortModel->sort(column, order);
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    settings.setValue("Explore/lastExploreSortSection", column);
    settings.setValue("Explore/lastExploreSortOrder",   order);
}
//----------------------------------------------------------------------
int AppManager::getSearchSortColumn() const
{
    return m_searchSortModel ? m_searchSortModel->sortColumn() : -1;
}
int AppManager::getSearchSortOrder() const
{
    return m_searchSortModel ? (int)m_searchSortModel->sortOrder() : 0;
}
int AppManager::getExploreSortColumn() const
{
    return m_exploreSortModel ? m_exploreSortModel->sortColumn() : -1;
}
int AppManager::getExploreSortOrder() const
{
    return m_exploreSortModel ? (int)m_exploreSortModel->sortOrder() : 0;
}
//----------------------------------------------------------------------
QString AppManager::exploreGetChecksum(const QString &fileName, const QString &folderPath)
{
    if (exploreDevice->externalID == 0) return QString();
    return exploreDevice->catalog->getFileChecksum(fileName, folderPath);
}
//----------------------------------------------------------------------
QVariantMap AppManager::getExploreFolderStats(const QString &folderPath)
{
    QVariantMap result;
    result["fileCount"] = 0;
    result["totalSize"] = 0LL;
    if (exploreDevice->externalID == 0) return result;
    const QString conn = exploreDevice->catalog->connectionName();
    Catalog::ExploreFolderStats stats = Catalog::getExploreFolderStats(conn, exploreDevice->externalID, folderPath);
    result["fileCount"] = stats.fileCount;
    result["totalSize"] = stats.totalSize;
    return result;
}
//----------------------------------------------------------------------

// Storage helpers
//----------------------------------------------------------------------
QStringList AppManager::getStoragePictureList() const
{
    QStringList result;
    result << QString();  // empty = no picture
    QDir dir(collection->imageFolderPath);
    if (dir.exists()) {
        const QStringList filters = {"*.png","*.jpg","*.jpeg","*.bmp","*.gif","*.webp"};
        result << dir.entryList(filters, QDir::Files, QDir::Name);
    }
    return result;
}
//----------------------------------------------------------------------
QString AppManager::getStorageImageFolderPath() const
{
    return collection->imageFolderPath;
}
//----------------------------------------------------------------------
QString AppManager::getImageFolderPath() const
{
    return collection->imageFolderPath;
}
//----------------------------------------------------------------------
void AppManager::setImageFolderPath(const QString &path)
{
    if (collection->imageFolderPath == path)
        return;
    collection->imageFolderPath = path;
    collection->saveImageFolderPath();
    emit imageFolderPathChanged();
}

// Collection import
//----------------------------------------------------------------------
QStringList AppManager::getImportSourcePaths() const
{
    return collection->getImportSourcePaths();
}
//----------------------------------------------------------------------
QVariantList AppManager::runQualityChecks() const
{
    QVariantList result;
    const QList<QualityCheckResult> checks = collection->runQualityChecks();
    for (const QualityCheckResult &check : checks) {
        QVariantList rows;
        for (const QStringList &row : check.rows)
            rows << QVariant(row);
        result << QVariantMap{ { "check", check.checkNumber },
                               { "rows",  rows },
                               { "error", check.error } };
    }
    return result;
}
//----------------------------------------------------------------------
void AppManager::openImportSource(const QString &path)
{
    if (!m_importer)
        m_importer = new CollectionImporter(collection, this);

    QSqlError err = m_importer->openSource(path);
    if (err.type() != QSqlError::NoError) {
        qWarning() << "AppManager::openImportSource error:" << err.text();
        m_importStatusText = tr("Error: could not open collection");
        emit importStatusTextChanged();
        m_importSourceDeviceModel->clear();
        emit importSourceChanged();
        return;
    }

    // Strict abort, as K2 (SpecCollection.md): the source must first be opened,
    // and so migrated, by this version.
    if (!m_importer->checkSchemaCompatibility()) {
        qWarning() << "AppManager::openImportSource: schema mismatch:" << m_importer->lastError();
        m_importStatusText = tr("Schema version mismatch. Import cancelled. (%1)").arg(m_importer->lastError());
        emit importStatusTextChanged();
        m_importer->close();
        m_importSourceDeviceModel->clear();
        emit importSourceChanged();
        return;
    }

    m_importSourceDeviceModel->loadFromConnection(m_importer->sourceConnectionName());

    m_importStatusText = QString();
    emit importStatusTextChanged();
    emit importSourceChanged();
}
//----------------------------------------------------------------------
QString AppManager::importDevice(int srcDeviceId)
{
    if (!m_importer || !m_importer->isSourceOpen())
        return tr("No source collection is open.");

    m_importIsRunning  = true;
    m_importReportText.clear();
    emit importReportTextChanged();
    m_importStatusText = StatusBarMessageBuilder()
                             .setOperation(tr("Collection Import"))
                             .setStatus(tr("In Progress"))
                             .build();
    emit importIsRunningChanged();
    emit importStatusTextChanged();

    QMetaObject::Connection progressConn = connect(
        m_importer, &CollectionImporter::fileImportProgress,
        this, [this](int catalogIndex, int totalCatalogs, const QString &catalogName,
                     qint64 done, qint64 total) {
            m_importStatusText = StatusBarMessageBuilder()
                                     .setOperation(tr("Collection Import"))
                                     .setStatus(tr("In Progress"))
                                     .setDeviceContext(catalogIndex, totalCatalogs, catalogName)
                                     .setProcess(tr("Files"), done, total)
                                     .build();
            emit importStatusTextChanged();
            QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
        },
        Qt::DirectConnection);

    bool ok;
    if (srcDeviceId == 0)
        ok = (m_importer->importAllDevices() >= 0);
    else
        ok = m_importer->importDevice(srcDeviceId);

    disconnect(progressConn);
    m_importIsRunning = false;
    emit importIsRunningChanged();

    if (!ok) {
        m_importStatusText = StatusBarMessageBuilder()
                                 .setOperation(tr("Collection Import"))
                                 .setStatus(tr("Error"))
                                 .setCurrentItem(m_importer->lastError())
                                 .build();
        emit importStatusTextChanged();
        return m_importer->lastError();
    }

    // Persist to CSV files in Memory mode
    if (collection->databaseMode == "Memory") {
        collection->saveDeviceTableToFile();
        collection->saveMappingTableToFile();
        collection->saveCatalogFilterTableToFile();
        collection->saveStorageTableToFile();
        collection->saveTagTableToFile();
        collection->saveStatiticsTableToFile();
    }

    m_importStatusText = StatusBarMessageBuilder()
                             .setOperation(tr("Collection Import"))
                             .setStatus(tr("Completed"))
                             .build();
    emit importStatusTextChanged();

    refreshAllUI();
    emit importSourceChanged();
    return QString();
}
//----------------------------------------------------------------------
// Collection export (SpecCollectionExport.md)
//----------------------------------------------------------------------
bool AppManager::exportIsBlocked() const
{
    return m_exportIsRunning || m_searchIsRunning || m_catalogIsCreating || m_deviceUpdateIsRunning;
}
//----------------------------------------------------------------------
void AppManager::setExportStatus(const QString &text)
{
    m_exportStatusText = text;
    emit exportStateChanged();
    // All events, user input included, so the Cancel button stays clickable (CEX-F10)
    QCoreApplication::processEvents();
}
//----------------------------------------------------------------------
void AppManager::finishExport(const QString &status, const QString &reason)
{
    m_exportIsRunning = false;
    StatusBarMessageBuilder builder;
    builder.setOperation(tr("Export")).setStatus(status);
    if (!reason.isEmpty())
        builder.setCurrentItem(reason);
    m_exportStatusText = builder.build();
    emit exportStateChanged();
}
//----------------------------------------------------------------------
void AppManager::exportToSQLiteFile(const QString &filePath)
{
    const bool isMemory = (collection->databaseMode == "Memory");
    const bool isHosted = (collection->databaseMode == "Hosted");
    if ((!isMemory && !isHosted) || filePath.isEmpty() || exportIsBlocked())
        return;

    m_exportIsRunning       = true;
    m_exportCancelRequested = false;
    setExportStatus(StatusBarMessageBuilder()
                        .setOperation(tr("Export"))
                        .setStatus(tr("In Progress"))
                        .build());

    // An existing target goes to the trash; if that fails it is left untouched (CEX-F8)
    QFile existingFile(filePath);
    if (existingFile.exists() && !existingFile.moveToTrash()) {
        finishExport(tr("Error"));
        return;
    }

    if (isMemory) {
        // Folders first: the file-list load only records folders holding files,
        // after which loadFoldersToTable() skips the catalog (CEX-F5)
        QList<Device::DeviceTreeNode> catalogNodes;
        for (const Device::DeviceTreeNode &node : Device::loadDeviceTree(m_connectionName))
            if (node.type == QLatin1String("Catalog"))
                catalogNodes.append(node);

        for (int i = 0; i < catalogNodes.size(); ++i) {
            if (m_exportCancelRequested) {
                finishExport(tr("Cancelled"));
                return;
            }
            Device catalogDevice;
            catalogDevice.ID = catalogNodes.at(i).id;
            catalogDevice.loadDevice(m_connectionName);
            catalogDevice.catalog->loadFoldersToTable();
            setExportStatus(StatusBarMessageBuilder()
                                .setOperation(tr("Export"))
                                .setStatus(tr("In Progress"))
                                .setProcess(tr("Loaded"), i + 1, catalogNodes.size())
                                .setCurrentItem(catalogNodes.at(i).name)
                                .build());
        }

        const bool loaded = collection->loadAllCatalogFiles(
            [this](int filesLoaded, int totalFiles, const QString &deviceName) -> bool {
                setExportStatus(StatusBarMessageBuilder()
                                    .setOperation(tr("Export"))
                                    .setStatus(tr("In Progress"))
                                    .setProcess(tr("Loaded"), filesLoaded, totalFiles)
                                    .setCurrentItem(deviceName)
                                    .build());
                return !m_exportCancelRequested;
            });
        if (!loaded) {
            finishExport(tr("Cancelled"));
            return;
        }
    }

    // On cancel, the core removes its partial target file itself
    const bool ok = collection->exportToSQLiteFile(filePath,
        [this](int, int, const QString &tableName) -> bool {
            setExportStatus(StatusBarMessageBuilder()
                                .setOperation(tr("Export"))
                                .setStatus(tr("In Progress"))
                                .setCurrentItem(tableName)
                                .build());
            return !m_exportCancelRequested;
        });

    if (!ok) {
        finishExport(m_exportCancelRequested ? tr("Cancelled") : tr("Error"));
        return;
    }
    finishExport(tr("Completed"));
    emit exportCompleted(filePath);
}
//----------------------------------------------------------------------
void AppManager::exportToMemoryMode(const QString &folderPath)
{
    const bool isFile   = (collection->databaseMode == "File");
    const bool isHosted = (collection->databaseMode == "Hosted");
    if ((!isFile && !isHosted) || folderPath.isEmpty() || exportIsBlocked())
        return;

    // The folder must be empty, so a cancel only ever removes this run's files (CEX-F13, CEX-C5)
    const QDir exportDir(folderPath);
    const QDir::Filters allEntries = QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System;
    if (!exportDir.exists()) {
        finishExport(tr("Error"));
        return;
    }
    if (!exportDir.isEmpty(allEntries)) {
        finishExport(tr("Error"), tr("The export folder must be empty."));
        return;
    }

    m_exportIsRunning       = true;
    m_exportCancelRequested = false;
    setExportStatus(StatusBarMessageBuilder()
                        .setOperation(tr("Export"))
                        .setStatus(tr("In Progress"))
                        .build());

    collection->exportAllToMemoryMode(folderPath);

    const bool completed = collection->exportAllCatalogFiles(folderPath,
        [this](int, int, const QString &catalogName) -> bool {
            setExportStatus(StatusBarMessageBuilder()
                                .setOperation(tr("Export"))
                                .setStatus(tr("In Progress"))
                                .setCurrentItem(catalogName)
                                .build());
            return !m_exportCancelRequested;
        });

    if (!completed) {
        if (m_exportCancelRequested) {
            // The folder was empty at start: every file in it was written by this run
            for (const QString &fileName : exportDir.entryList(QDir::Files | QDir::Hidden | QDir::System))
                QFile::remove(exportDir.filePath(fileName));
            finishExport(tr("Cancelled"));
        } else {
            finishExport(tr("Error"));
        }
        return;
    }
    finishExport(tr("Completed"));
    emit exportCompleted(folderPath);
}
//----------------------------------------------------------------------
QString AppManager::updateAllImportsFromSource(const QString &path)
{
    if (!m_importer)
        m_importer = new CollectionImporter(collection, this);

    m_importIsRunning  = true;
    m_importReportText.clear();
    emit importReportTextChanged();
    m_importStatusText = StatusBarMessageBuilder()
                             .setOperation(tr("Collection Update"))
                             .setStatus(tr("In Progress"))
                             .build();
    emit importIsRunningChanged();
    emit importStatusTextChanged();
    QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);

    bool ok = m_importer->updateAllImportsFromSource(path);

    m_importIsRunning = false;
    emit importIsRunningChanged();

    if (!ok) {
        m_importStatusText = StatusBarMessageBuilder()
                                 .setOperation(tr("Collection Update"))
                                 .setStatus(tr("Error"))
                                 .setCurrentItem(m_importer->lastError())
                                 .build();
        emit importStatusTextChanged();
        return m_importer->lastError();
    }

    // Persist to CSV files in Memory mode
    if (collection->databaseMode == "Memory") {
        collection->saveDeviceTableToFile();
        collection->saveMappingTableToFile();
        collection->saveCatalogFilterTableToFile();
        collection->saveStorageTableToFile();
        collection->saveTagTableToFile();
        collection->saveStatiticsTableToFile();
    }

    m_importStatusText = StatusBarMessageBuilder()
                             .setOperation(tr("Collection Update"))
                             .setStatus(tr("Completed"))
                             .build();
    emit importStatusTextChanged();

    // Build the change report (file-count and size deltas) from the importer's
    // aggregate stats. Reuses existing translatable labels (Catalogs / Files / Size);
    // arrows, dots, signs and numbers are non-translatable.
    const CollectionImporter::ImportUpdateStats st = m_importer->lastUpdateStats();
    if (st.catalogsUpdated > 0) {
        QLocale loc;
        const qint64 dFiles = st.filesAfter - st.filesBefore;
        const qint64 dSize  = st.sizeAfter  - st.sizeBefore;
        const QString dFilesStr = (dFiles >= 0 ? QStringLiteral("+") : QStringLiteral("-"))
                                  + loc.toString(qAbs(dFiles));
        const QString dSizeStr  = (dSize  >= 0 ? QStringLiteral("+") : QStringLiteral("-"))
                                  + loc.formattedDataSize(qAbs(dSize));
        m_importReportText =
              tr("Catalogs") + ": " + loc.toString(st.catalogsUpdated)
            + "   ·   " + tr("Files") + ": " + loc.toString(st.filesBefore)
                + " → " + loc.toString(st.filesAfter) + " (" + dFilesStr + ")"
            + "   ·   " + tr("Size")  + ": " + loc.formattedDataSize(st.sizeBefore)
                + " → " + loc.formattedDataSize(st.sizeAfter) + " (" + dSizeStr + ")";
        emit importReportTextChanged();
    }

    refreshAllUI();
    return QString();
}
//----------------------------------------------------------------------
QString AppManager::formatDataSize(qlonglong bytes) const
{
    if (bytes <= 0) return QString();
    return QLocale().formattedDataSize(bytes);
}
//----------------------------------------------------------------------
QString AppManager::formatDataSizeDelta(qlonglong bytes) const
{
    return QLocale().formattedDataSize(bytes);
}
//----------------------------------------------------------------------
QVariantMap AppManager::refreshStorageFromDisk(int deviceId)
{
    QVariantMap r;
    const QString conn = m_connectionName;
    Device dev;
    dev.ID = deviceId;
    dev.loadDevice(conn);

    if (dev.type != "Storage") {
        r["error"] = tr("Not a Storage device.");
        return r;
    }

    Storage::UpdateResult sr = dev.storage->updateStorageInfo();

    if (sr.errorCode == Storage::ErrorNoPath
     || sr.errorCode == Storage::ErrorEmptyDirectory
     || sr.errorCode == Storage::ErrorCannotGetValues) {
        r["error"] = sr.errorMessage;
        return r;
    }

    collection->saveDeviceTableToFile();
    refreshDeviceList();

    r["error"]        = QString();
    r["totalSpace"]   = (qlonglong)dev.storage->totalSpace;
    r["freeSpace"]    = (qlonglong)dev.storage->freeSpace;
    r["storageType"]  = dev.storage->type;
    r["storageLabel"] = dev.storage->label;
    r["fileSystem"]   = dev.storage->fileSystem;
    return r;
}

//----------------------------------------------------------------------
QString AppManager::pathToFileUrl(const QString &path) const
{
    return QUrl::fromLocalFile(path).toString();
}
//----------------------------------------------------------------------
QString AppManager::pathFromFileUrl(const QString &url) const
{
    return QUrl(url).toLocalFile();
}
//----------------------------------------------------------------------
QString AppManager::normalizeSourcePath(const QString &path) const
{
    return Catalog::normalizeSourcePath(path.trimmed());
}

// Exclude directories (collection-level)
//----------------------------------------------------------------------
QStringList AppManager::getExcludeDirectories() const
{
    return collection->getExcludeDirectories();
}
//----------------------------------------------------------------------
bool AppManager::addExcludeDirectory(const QString &path)
{
    if (path.trimmed().isEmpty()) return false;
    bool ok = collection->addExcludeDirectory(path.trimmed());
    if (ok) emit excludeDirectoriesChanged();
    return ok;
}
//----------------------------------------------------------------------
void AppManager::removeExcludeDirectory(const QString &path)
{
    collection->removeExcludeDirectory(path);
    emit excludeDirectoriesChanged();
}

//----------------------------------------------------------------------
// Backup
//----------------------------------------------------------------------

static MappingFilter buildMappingFilter(const QString &filterType, int deviceId, const QString &mappingType)
{
    MappingFilter filter;
    filter.mappingType = mappingType;
    if (filterType == QLatin1String("Source") && deviceId > 0)
        filter = MappingFilter(MappingFilter::SourceDevice, deviceId, mappingType);
    else if (filterType == QLatin1String("Target") && deviceId > 0)
        filter = MappingFilter(MappingFilter::TargetDevice, deviceId, mappingType);
    filter.hideArchived = true;   // DAR-F11
    return filter;
}

QVariantList AppManager::getBackupMappings(const QString &filterType, int deviceId, const QString &mappingType) const
{
    BackupMappingManager manager(m_connectionName);
    const MappingFilter filter = buildMappingFilter(filterType, deviceId, mappingType);
    const QList<MappingInfo> mappings = manager.getFilteredMappings(filter);

    // Refresh device_active for every referenced device so the active indicator
    // reflects whether the path currently exists on disk.
    QHash<int, bool> activeByDeviceId;
    for (const MappingInfo &m : mappings) {
        for (int pass = 0; pass < 2; ++pass) {
            int devId    = (pass == 0) ? m.sourceDeviceId : m.targetDeviceId;
            QString path = (pass == 0) ? m.sourcePath     : m.targetPath;
            if (!activeByDeviceId.contains(devId)) {
                Device d;
                d.ID   = devId;
                d.path = path;
                d.updateActiveState(m_connectionName);
                activeByDeviceId[devId] = d.active;
            }
        }
    }

    QVariantList result;
    result.reserve(mappings.size());
    for (const MappingInfo &m : mappings) {
        QVariantMap map;
        map[QStringLiteral("mappingId")]          = m.mappingId;
        map[QStringLiteral("mappingName")]         = m.mappingName;
        map[QStringLiteral("mappingType")]         = m.mappingType;
        map[QStringLiteral("sourceDeviceId")]      = m.sourceDeviceId;
        map[QStringLiteral("targetDeviceId")]      = m.targetDeviceId;
        map[QStringLiteral("sourceName")]          = m.sourceName;
        map[QStringLiteral("sourcePath")]          = m.sourcePath;
        map[QStringLiteral("sourceSize")]          = m.sourceSize;
        map[QStringLiteral("sourceSizeStr")]       = QLocale().formattedDataSize(m.sourceSize);
        map[QStringLiteral("sourceFileCount")]     = m.sourceFileCount;
        // A Results Copy source spans several devices: availability is per file (BKP-F35)
        map[QStringLiteral("sourceActive")]        = isResultsLinkType(m.mappingType)
                                                     || activeByDeviceId.value(m.sourceDeviceId, false);
        map[QStringLiteral("sourceDateUpdated")]   = m.sourceDateUpdated;
        map[QStringLiteral("targetName")]          = m.targetName;
        map[QStringLiteral("targetPath")]          = m.targetPath;
        map[QStringLiteral("targetSize")]          = m.targetSize;
        map[QStringLiteral("targetSizeStr")]       = QLocale().formattedDataSize(m.targetSize);
        map[QStringLiteral("targetFileCount")]     = m.targetFileCount;
        map[QStringLiteral("targetActive")]        = activeByDeviceId.value(m.targetDeviceId, false);
        map[QStringLiteral("targetDateUpdated")]   = m.targetDateUpdated;
        map[QStringLiteral("sizeDiff")]            = m.sourceSize - m.targetSize;
        map[QStringLiteral("sizeDiffStr")]         = QLocale().formattedDataSize(qAbs(m.sourceSize - m.targetSize));
        map[QStringLiteral("fileCountDiff")]       = m.sourceFileCount - m.targetFileCount;
        map[QStringLiteral("strictCopy")]          = m.strictCopy;
        map[QStringLiteral("conflictMode")]        = conflictModeToString(m.conflictMode);
        map[QStringLiteral("sourceDrive")]         = m.sourceDrive;
        map[QStringLiteral("includeEmptyDirs")]    = m.includeEmptyDirs;
        map[QStringLiteral("flat")]                = m.flat;
        map[QStringLiteral("lastBackupDate")]      = m.lastBackupDate;
        map[QStringLiteral("lastBackupSize")]      = m.lastBackupSize;
        map[QStringLiteral("lastBackupSizeStr")]   = QLocale().formattedDataSize(m.lastBackupSize);
        result.append(map);
    }
    return result;
}
//----------------------------------------------------------------------
QVariantMap AppManager::getBackupTotals(const QString &filterType, int deviceId, const QString &mappingType) const
{
    BackupMappingManager manager(m_connectionName);
    const MappingFilter filter  = buildMappingFilter(filterType, deviceId, mappingType);
    const MappingTotals  totals = manager.calculateTotals(filter);

    const qint64 deviceSize  = selectedDevice->totalFileSize;
    const qint64 mapped      = totals.totalSourceSize;
    const float  coveragePct = (deviceSize > 0)
        ? static_cast<float>(mapped) / static_cast<float>(deviceSize) * 100.0f
        : 0.0f;

    QVariantMap result;
    result[QStringLiteral("totalMappings")]         = totals.totalMappings;
    result[QStringLiteral("totalSourceSizeStr")]    = QLocale().formattedDataSize(totals.totalSourceSize);
    result[QStringLiteral("totalTargetSizeStr")]    = QLocale().formattedDataSize(totals.totalTargetSize);
    result[QStringLiteral("totalSizeDiffStr")]      = QLocale().formattedDataSize(qAbs(totals.totalSizeDifference));
    result[QStringLiteral("totalSourceFileCount")]  = totals.totalSourceFileCount;
    result[QStringLiteral("totalTargetFileCount")]  = totals.totalTargetFileCount;
    result[QStringLiteral("totalFileCountDiff")]    = totals.totalFileCountDifference;
    result[QStringLiteral("deviceName")]            = selectedDevice->name;
    result[QStringLiteral("deviceSizeStr")]         = QLocale().formattedDataSize(deviceSize);
    result[QStringLiteral("coveragePct")]           = QString::number(static_cast<double>(coveragePct), 'f', 1);
    return result;
}
//----------------------------------------------------------------------
QString AppManager::createBackupMapping(const QString &name, const QString &type,
    int sourceId, int targetId, bool strictCopy,
    const QString &conflictMode, bool sourceDrive, bool includeEmptyDirs, bool flat)
{
    if (name.trimmed().isEmpty())
        return tr("Provide a link name.");
    if (sourceId <= 0)
        return tr("Select a source catalog first.");
    if (targetId <= 0)
        return tr("Select a target catalog first.");
    if (sourceId == targetId)
        return tr("Select a different source or target (a device shall not be mapped to itself).");

    if (deviceIsArchived(sourceId) || deviceIsArchived(targetId))   // DAR-F13
        return tr("Failed to create link.");

    BackupMappingManager manager(m_connectionName);
    if (!manager.createMapping(name.trimmed(), type, sourceId, targetId, strictCopy, conflictMode, sourceDrive, includeEmptyDirs, flat))
        return tr("Failed to create link.");

    collection->saveMappingTableToFile();
    emit backupMappingsChanged();
    return QString();
}
//----------------------------------------------------------------------
QString AppManager::duplicateBackupMapping(int mappingId)
{
    // SpecBackup.md BKP-F22 / BKP-C13: adapter-only, no core code. The copy is
    // read with getMappingById() and written with the existing createMapping().
    BackupMappingManager manager(m_connectionName);
    const MappingInfo source = manager.getMappingById(mappingId);
    if (source.mappingId < 0)
        return tr("Failed to create link.");

    // The name is the original followed by a datetime stamp in the shape
    // BKP-F5 already uses. No literal word is added, so the generated name
    // carries no translatable text. Link names are not unique: two duplicates
    // made in the same second share a name, which is accepted, not an error.
    const QString newName = source.mappingName + QLatin1Char('_')
        + QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss"));

    // Every setting is copied. Run history is not: the duplicate starts with no
    // last-run date and no last-run size (BKP-F10), exactly as a new link does.
    if (!manager.createMapping(newName, source.mappingType,
                               source.sourceDeviceId, source.targetDeviceId,
                               source.strictCopy, conflictModeToString(source.conflictMode),
                               source.sourceDrive, source.includeEmptyDirs,
                               source.flat))
        return tr("Failed to create link.");

    // The two links share their catalogs: the original is no longer deleted when done,
    // whether its first run is still to come or its deletion awaits the end of a
    // sequence (BKP-F48)
    m_resultsAutoDeleteIds.remove(mappingId);
    m_resultsLinksToDelete.removeAll(mappingId);

    collection->saveMappingTableToFile();
    emit backupMappingsChanged();
    return QString();
}
//----------------------------------------------------------------------
QString AppManager::updateBackupMapping(int mappingId, const QString &name, const QString &type,
    int sourceId, int targetId, bool strictCopy,
    const QString &conflictMode, bool sourceDrive, bool includeEmptyDirs, bool flat)
{
    if (name.trimmed().isEmpty())
        return tr("Provide a link name.");
    if (sourceId <= 0)
        return tr("Select a source catalog first.");
    if (targetId <= 0)
        return tr("Select a target catalog first.");
    if (sourceId == targetId)
        return tr("Select a different source or target (a device shall not be mapped to itself).");

    BackupMappingManager manager(m_connectionName);
    if (!manager.updateMapping(mappingId, name.trimmed(), type, sourceId, targetId, strictCopy, conflictMode, sourceDrive, includeEmptyDirs, flat))
        return tr("Failed to update link.");

    // An edited link is no longer deleted when done (BKP-F24, BKP-F48)
    m_resultsAutoDeleteIds.remove(mappingId);
    m_resultsLinksToDelete.removeAll(mappingId);

    collection->saveMappingTableToFile();
    emit backupMappingsChanged();
    return QString();
}
//----------------------------------------------------------------------
bool AppManager::deleteBackupMapping(int mappingId)
{
    BackupMappingManager manager(m_connectionName);
    if (!manager.deleteMapping(mappingId))
        return false;
    collection->saveMappingTableToFile();
    emit backupMappingsChanged();
    return true;
}
//----------------------------------------------------------------------
bool AppManager::invertBackupMapping(int mappingId)
{
    BackupMappingManager manager(m_connectionName);
    if (!manager.invertMapping(mappingId))
        return false;
    collection->saveMappingTableToFile();
    emit backupMappingsChanged();
    return true;
}
//----------------------------------------------------------------------
// compareForBackup moved to core (CatalogDifferenceEngine::compareForBackup) per
// BKP-C4/BKP-C8 so the UI layer no longer holds compare/orchestration logic.
//----------------------------------------------------------------------
// startBackupPreview: entry point from QML. Runs the pre-preview catalog update (if
// enabled) on the Backup page, then the compare — both keep the UI responsive — and
// emits backupPreviewReady so the Backup Preview page opens only when the report is
// ready (BKP-F14/BKP-F16).
void AppManager::startBackupPreview(int mappingId)
{
    if (m_backupPreviewRunning || m_catalogUpdateForBackupRunning)
        return;
    m_exportAfterPreview = false;
    beginBackupPreview(mappingId);
}
//----------------------------------------------------------------------
void AppManager::exportBackupLinkToCsv(int mappingId)
{
    if (m_backupPreviewRunning || m_catalogUpdateForBackupRunning)
        return;
    m_exportAfterPreview = true;
    beginBackupPreview(mappingId);
}
//----------------------------------------------------------------------
void AppManager::beginBackupPreview(int mappingId)
{
    if (mappingUsesArchivedDevice(mappingId)) {   // hidden link (DAR-F11)
        m_exportAfterPreview = false;
        return;
    }
    if (updateBeforeBackup() || isResultsCopyMapping(mappingId)) {
        m_previewAfterUpdateMappingId = mappingId;
        prepareCatalogsForMapping(mappingId);   // threaded update; chains to runPreviewCompare on completion
        return;
    }
    runPreviewCompare(mappingId);
}
//----------------------------------------------------------------------
void AppManager::stopBackupPreview()
{
    if (m_backupPreviewRunning)
        m_previewStopRequested = true;
}
//----------------------------------------------------------------------
void AppManager::runPreviewCompare(int mappingId)
{
    if (m_backupPreviewModel) m_backupPreviewModel->clear();

    // Enter the running state so the Backup page shows compare progress + a Stop button.
    m_backupPreviewRunning    = true;
    m_previewStopRequested    = false;
    m_backupPreviewStatusText = StatusBarMessageBuilder()
                                    .setOperation(tr("Search"))
                                    .setStatus(tr("In Progress"))
                                    .build();
    emit backupPreviewRunningChanged();
    emit backupPreviewStatusChanged();
    QCoreApplication::processEvents();  // paint the running state before the compare starts

    QVariantMap result;
    result[QStringLiteral("hasData")] = false;
    result[QStringLiteral("error")]   = QString();
    m_lastPreviewSummary = result;

    // Clears the running state and notifies QML. success/cancelled decide whether the
    // Backup Preview page opens (BKP-F14/BKP-F16).
    auto finish = [&](bool success, bool cancelled) {
        m_backupPreviewRunning = false;
        m_backupPreviewStatusText.clear();
        emit backupPreviewRunningChanged();
        emit backupPreviewStatusChanged();
        if (m_exportAfterPreview && success) {
            // Export of this link's preview: report the file, no Preview page
            m_exportAfterPreview = false;
            const QString exported = exportLastBackupPreviewToCsv();
            if (QFileInfo(exported).isAbsolute())
                emit backupCsvExported(exported);   // shown as a clickable path (BKP-F26)
            else
                emit backupNotification(exported, true);
            return;
        }
        emit backupPreviewReady(mappingId, success, cancelled);
    };

    BackupMappingManager manager(m_connectionName);
    MappingInfo mapping = manager.getMappingById(mappingId);
    if (mapping.mappingId < 0) {
        result[QStringLiteral("error")] = tr("Link not found.");
        m_lastPreviewSummary = result;
        emit backupNotification(tr("Link not found."), true);
        finish(false, false);
        return;
    }

    Device sourceDevice;
    sourceDevice.ID = mapping.sourceDeviceId;
    sourceDevice.loadDevice(m_connectionName);
    Device targetDevice;
    targetDevice.ID = mapping.targetDeviceId;
    targetDevice.loadDevice(m_connectionName);

    if (sourceDevice.type != QLatin1String("Catalog") || targetDevice.type != QLatin1String("Catalog")) {
        result[QStringLiteral("error")] = tr("Both source and target must be Catalog devices.");
        m_lastPreviewSummary = result;
        emit backupNotification(tr("Both source and target must be Catalog devices."), true);
        finish(false, false);
        return;
    }

    sourceDevice.updateActiveState(m_connectionName);
    targetDevice.updateActiveState(m_connectionName);

    if (collection->databaseMode == QLatin1String("Memory")) {
        QMutex mutex;
        sourceDevice.catalog->loadCatalogFileListToTable(mutex, m_previewStopRequested);
        targetDevice.catalog->loadCatalogFileListToTable(mutex, m_previewStopRequested);
    }
    if (m_previewStopRequested) { finish(false, true); return; }

    CatalogDifferenceEngine cmpEngine(m_connectionName);
    const bool isResultsCopy = isResultsLinkType(mapping.mappingType);
    const BackupCompareResult cmp = isResultsCopy
        ? cmpEngine.compareForBackup(sourceDevice, targetDevice, mapping.strictCopy, false,
                                     &m_previewStopRequested, true, mapping.flat)   // BKP-F33/F34/F38
        : cmpEngine.compareForBackup(sourceDevice, targetDevice, mapping.strictCopy,
                                     mapping.sourceDrive, &m_previewStopRequested);
    if (m_previewStopRequested) { finish(false, true); return; }

    const bool                isArchive = isArchiveLinkType(mapping.mappingType);

    const BackupSpaceCheck spaceCheck = evaluateBackupSpace(
        Storage::availableSpace(targetDevice.path),
        cmp.filesToCopy, cmp.fileConflicts, mapping.conflictMode);

    QString spaceStatusStr;
    switch (spaceCheck.status) {
        case BackupSpaceStatus::OK:           spaceStatusStr = QStringLiteral("OK");           break;
        case BackupSpaceStatus::Low:          spaceStatusStr = QStringLiteral("Low");          break;
        case BackupSpaceStatus::Insufficient: spaceStatusStr = QStringLiteral("Insufficient"); break;
        default:                              spaceStatusStr = QStringLiteral("Unknown");      break;
    }

    m_lastPreviewRows.clear();
    QVariantList filesToCopy;
    for (const DifferenceFileEntry &e : cmp.filesToCopy) {
        QVariantMap row;
        row[QStringLiteral("status")]      = isArchive ? tr("Move") : tr("Copy");
        row[QStringLiteral("fileName")]    = e.fileName;
        row[QStringLiteral("folderPath")]  = e.folderPath;
        row[QStringLiteral("fileSize")]    = e.fileSize;
        row[QStringLiteral("fileSizeStr")] = QLocale().formattedDataSize(e.fileSize);
        filesToCopy.append(row);
        BackupPreviewRow pr;
        pr.status    = isArchive ? tr("Move") : tr("Copy");
        pr.fileName  = e.fileName;
        pr.folderPath= e.folderPath;
        pr.fileSize  = e.fileSize;
        m_lastPreviewRows.append(pr);
    }
    QVariantList fileConflicts;
    for (const DifferenceFileEntry &e : cmp.fileConflicts) {
        QVariantMap row;
        row[QStringLiteral("status")]      = tr("Conflict");
        row[QStringLiteral("fileName")]    = e.fileName;
        row[QStringLiteral("folderPath")]  = e.folderPath;
        row[QStringLiteral("fileSize")]    = e.fileSize;
        row[QStringLiteral("fileSizeStr")] = QLocale().formattedDataSize(e.fileSize);
        fileConflicts.append(row);
        BackupPreviewRow pr;
        pr.status    = tr("Conflict");
        pr.fileName  = e.fileName;
        pr.folderPath= e.folderPath;
        pr.fileSize  = e.fileSize;
        m_lastPreviewRows.append(pr);
    }

    // Feed the resizable-column preview table (BKP-F15): copy/move rows first, then
    // conflicts — the trailing fileConflicts rows are flagged so the table can style them.
    if (m_backupPreviewModel)
        m_backupPreviewModel->populate(m_lastPreviewRows, static_cast<int>(cmp.fileConflicts.size()));

    result[QStringLiteral("hasData")]        = true;
    result[QStringLiteral("isArchive")]      = isArchive;
    result[QStringLiteral("filesToCopy")]    = filesToCopy;
    result[QStringLiteral("fileConflicts")]  = fileConflicts;
    result[QStringLiteral("skippedCount")]   = cmp.skippedCount;
    result[QStringLiteral("spaceStatus")]    = spaceStatusStr;
    result[QStringLiteral("spaceAvailable")] = spaceCheck.available;
    result[QStringLiteral("spaceRequired")]  = spaceCheck.required;
    result[QStringLiteral("sourceName")]     = sourceDevice.name;
    result[QStringLiteral("targetName")]     = targetDevice.name;
    // Results Copy: no single source device to be offline (BKP-F35)
    result[QStringLiteral("sourceActive")]   = sourceDevice.active || isResultsCopy;
    result[QStringLiteral("targetActive")]   = targetDevice.active;
    result[QStringLiteral("mappingName")]    = mapping.mappingName;

    m_lastPreviewSummary = result;
    finish(true, false);
}
//----------------------------------------------------------------------
bool AppManager::isResultsCopyMapping(int mappingId) const
{
    BackupMappingManager manager(m_connectionName);
    return isResultsLinkType(manager.getMappingById(mappingId).mappingType);
}
//----------------------------------------------------------------------
void AppManager::runBackup(int mappingId)
{
    if (m_backupJob) return;
    if (mappingUsesArchivedDevice(mappingId)) {   // hidden link: on to the next one (DAR-F12)
        startNextListedBackup();
        return;
    }

    // Claimed here rather than in executeBackupJob() so the card is marked running for
    // the catalog-update phase too, which is when the page's own click handler used to
    // set it. executeBackupJob() releases it again on every refusal (BKP-C10).
    setRunningBackupMappingId(mappingId);

    // If "update before" is on, update both catalogs first then call executeBackupJob().
    // A Results Copy always refreshes its target first: resume depends on it (BKP-F42).
    if ((updateBeforeBackup() || isResultsCopyMapping(mappingId)) && !m_catalogUpdateForBackupRunning) {
        m_pendingBackupAfterUpdate = mappingId;
        prepareCatalogsForMapping(mappingId);
        return;
    }

    executeBackupJob(mappingId);
}
//----------------------------------------------------------------------
void AppManager::setRunningBackupMappingId(int mappingId)
{
    if (m_runningBackupMappingId == mappingId)
        return;
    m_runningBackupMappingId = mappingId;
    emit runningBackupMappingIdChanged();
}
//----------------------------------------------------------------------
void AppManager::runListedBackups(const QVariantList &mappingIds)
{
    // One sequence at a time; a second request while one runs is ignored rather than
    // appended, so the confirmed list is always the list that runs (SpecBackup.md BKP-F18).
    if (m_backupJob || !m_pendingBackupMappings.isEmpty())
        return;

    for (const QVariant &id : mappingIds)
        m_pendingBackupMappings.append(id.toInt());

    startNextListedBackup();
}
//----------------------------------------------------------------------
void AppManager::startNextListedBackup()
{
    if (m_pendingBackupMappings.isEmpty()) {
        deleteFinishedResultsLinks();   // the run, or the whole sequence, has ended (BKP-F48)
        return;
    }

    const int next = m_pendingBackupMappings.takeFirst();
    // Through runBackup(), never executeBackupJob(): each link keeps its own
    // update-before-backup phase (BKP-F7) and its own last-run record (BKP-F10).
    // Deferred by a turn of the event loop so the finished job's thread has been
    // deleteLater'd before the next one is built (BKP-C10).
    QTimer::singleShot(0, this, [this, next]() { runBackup(next); });
}
//----------------------------------------------------------------------
void AppManager::deleteFinishedResultsLinks()
{
    // Delete when done (BKP-F48): no dialog; the link goes with its generated catalogs (BKP-C23)
    const QList<int> ids = m_resultsLinksToDelete;
    m_resultsLinksToDelete.clear();
    for (int id : ids) {
        const QString err = deleteResultsLink(id);
        if (!err.isEmpty())
            qWarning() << "AppManager::deleteFinishedResultsLinks: link" << id << err;
    }
}
//----------------------------------------------------------------------
QString AppManager::deleteResultsLink(int mappingId)
{
    BackupMappingManager manager(m_connectionName);
    const MappingInfo m = manager.getMappingById(mappingId);
    if (m.mappingId < 0 || !isResultsLinkType(m.mappingType))
        return tr("Link not found.");
    // Only a catalog directly under the Search Results device, found by its ID, is
    // deleted with the link; any other one is kept (BKP-C23). No holder: none is.
    const int holderId = collection->getHolderDeviceId(
        QString::fromLatin1(Collection::SEARCH_RESULTS_DEVICE_PARAMETER));
    for (int deviceId : { m.targetDeviceId, m.sourceDeviceId }) {
        Device dev;
        dev.ID = deviceId;
        dev.loadDevice(m_connectionName);
        if (holderId <= 0 || dev.type != QLatin1String("Catalog") || dev.parentID != holderId
            || dev.archived)
            continue;
        const QString err = deleteDevice(deviceId);
        if (!err.isEmpty())
            return err;
    }
    // Deleting a device deletes the links that use it (BKP-F44); with both kept, the
    // link is still there
    if (manager.getMappingById(mappingId).mappingId >= 0 && !deleteBackupMapping(mappingId))
        return tr("Deletion failed");
    return QString();
}
//----------------------------------------------------------------------
void AppManager::executeBackupJob(int mappingId)
{
    BackupMappingManager manager(m_connectionName);
    MappingInfo mapping = manager.getMappingById(mappingId);
    if (mapping.mappingId < 0) {
        setRunningBackupMappingId(-1);
        return;
    }

    Device sourceDevice;
    sourceDevice.ID = mapping.sourceDeviceId;
    sourceDevice.loadDevice(m_connectionName);
    Device targetDevice;
    targetDevice.ID = mapping.targetDeviceId;
    targetDevice.loadDevice(m_connectionName);

    if (sourceDevice.type != QLatin1String("Catalog") || targetDevice.type != QLatin1String("Catalog")) {
        setRunningBackupMappingId(-1);
        emit backupNotification(tr("Both source and target must be Catalog devices."), true);
        return;
    }

    // A Results Copy source spans several devices and its path is empty: its
    // availability is checked file by file during the run instead (BKP-F35)
    const bool isResultsCopy = isResultsLinkType(mapping.mappingType);

    sourceDevice.updateActiveState(m_connectionName);
    targetDevice.updateActiveState(m_connectionName);
    if (!sourceDevice.active && !isResultsCopy) {
        setRunningBackupMappingId(-1);
        emit backupNotification(tr("Source not available: %1").arg(sourceDevice.name), true);
        return;
    }
    if (!targetDevice.active) {
        setRunningBackupMappingId(-1);
        emit backupNotification(tr("Target not available: %1").arg(targetDevice.name), true);
        return;
    }

    m_backupSourceDevice     = sourceDevice;
    m_backupTargetDevice     = targetDevice;
    setRunningBackupMappingId(mappingId);
    // Delete when done applies to the first run that reaches this stage, whatever its
    // outcome, a start refused for lack of space included (BKP-F48)
    m_backupAutoDelete = m_resultsAutoDeleteIds.remove(mappingId);

    if (collection->databaseMode == QLatin1String("Memory")) {
        QMutex mutex;
        bool stopRequested = false;
        sourceDevice.catalog->loadCatalogFileListToTable(mutex, stopRequested);
        targetDevice.catalog->loadCatalogFileListToTable(mutex, stopRequested);
    }

    //Replicate the full directory tree first (preserves empty directories).
    //Not for a Results Copy: the job creates each file's folder (BKP-C19, Include empty off)
    if (isResultsCopy) {
        // nothing to replicate
    } else if (mapping.sourceDrive) {
        //Drive mode: walk the source filesystem directly
        DirectoryReplicator replicator(m_connectionName);
        replicator.replicateFromDrive(sourceDevice.path, targetDevice.path, mapping.includeEmptyDirs);
    } else {
        //Catalog mode: replicate from the folder table (includes empty directories)
        if (collection->databaseMode == QLatin1String("Memory"))
            sourceDevice.catalog->loadFoldersToTable();
        DirectoryReplicator replicator(m_connectionName);
        replicator.replicate({sourceDevice.externalID}, sourceDevice.path, targetDevice.path, mapping.includeEmptyDirs);
    }

    CatalogDifferenceEngine cmpEngine(m_connectionName);
    const BackupCompareResult cmp = isResultsCopy
        ? cmpEngine.compareForBackup(sourceDevice, targetDevice, mapping.strictCopy, false, nullptr,
                                     true, mapping.flat)   // BKP-F33/F34/F38
        : cmpEngine.compareForBackup(sourceDevice, targetDevice, mapping.strictCopy, mapping.sourceDrive);
    clearBackupReport();   // a new run replaces the last report (BKP-F29)
    if (cmp.filesToCopy.isEmpty() && cmp.fileConflicts.isEmpty()) {
        setRunningBackupMappingId(-1);
        if (isResultsCopy && m_backupAutoDelete)   // nothing left over (BKP-F48)
            m_resultsLinksToDelete.append(mappingId);
        emit backupFinished(0, 0, 0, 0, 0, 0, false);
        startNextListedBackup();
        return;
    }

    const bool isArchive = isArchiveLinkType(mapping.mappingType);
    m_backupIsArchive = isArchive;

    // Space check at run time, as K2 (BKP-F8): insufficient blocks the run;
    // low space already showed in the preview, so the run proceeds
    const BackupSpaceCheck spaceCheck = evaluateBackupSpace(
        Storage::availableSpace(targetDevice.path),
        cmp.filesToCopy, cmp.fileConflicts, mapping.conflictMode);
    if (spaceCheck.status == BackupSpaceStatus::Insufficient) {
        setRunningBackupMappingId(-1);
        emit backupNotification(
            StatusBarMessageBuilder()
                .setOperation(mapping.mappingType == kResultsArchiveType ? tr("Results Archive")
                              : mapping.mappingType == kResultsCopyType ? tr("Results Backup")
                              : isArchive ? tr("Catalog Archive")
                              : tr("Catalog Backup"))   // BKP-F45, BKP-F46
                .setStatus(tr("Cancelled"))
                .build()
            + QStringLiteral(" | \u26a0 ")
            + tr("Insufficient disk space - Required: %1, Available: %2, Missing: %3")
                  .arg(QLocale().formattedDataSize(spaceCheck.required))
                  .arg(QLocale().formattedDataSize(spaceCheck.available))
                  .arg(QLocale().formattedDataSize(spaceCheck.required - spaceCheck.available)),
            true);
        startNextListedBackup();
        return;
    }

    m_backupJob = new BackupJobStoppable();
    m_backupSkippedConflicts = (mapping.conflictMode == ConflictMode::RenameOldest)
                                   ? 0 : int(cmp.fileConflicts.size());
    m_backupJob->setFiles(cmp.filesToCopy);
    m_backupJob->setConflictMode(mapping.conflictMode);
    if (mapping.conflictMode == ConflictMode::RenameOldest)
        m_backupJob->setConflictFiles(cmp.fileConflicts);
    m_backupJob->setSourcePath(sourceDevice.path);
    m_backupJob->setTargetPath(targetDevice.path);
    m_backupJob->setArchiveMode(isArchive);
    m_backupJob->setFullHierarchy(isResultsCopy);
    m_backupJob->setFlat(isResultsCopy && mapping.flat);   // BKP-F38

    m_backupThread = new QThread();
    m_backupJob->moveToThread(m_backupThread);
    connect(m_backupThread, &QThread::started,   m_backupJob,    &BackupJobStoppable::runBackup);
    connect(m_backupJob,    &BackupJobStoppable::backupProgress, this, &AppManager::onBackupProgressInternal);
    connect(m_backupJob,    &BackupJobStoppable::backupFinished, this, &AppManager::onBackupFinishedInternal);
    connect(m_backupJob,    &BackupJobStoppable::backupFinished, m_backupThread, &QThread::quit);
    connect(m_backupThread, &QThread::finished,  m_backupJob,    &QObject::deleteLater);
    connect(m_backupThread, &QThread::finished,  m_backupThread, &QObject::deleteLater);

    m_backupTimer.start();
    m_backupThread->start();
}
//----------------------------------------------------------------------
void AppManager::stopBackup()
{
    // Stop ends the whole sequence, not just this link. The waiting links are not shown
    // anywhere, so letting them fire on after a Stop would be a surprise (BKP-F20).
    m_pendingBackupMappings.clear();
    if (m_backupJob) m_backupJob->stopBackup();
}
//----------------------------------------------------------------------
void AppManager::pauseBackup()
{
    if (m_backupJob) m_backupJob->pauseBackup();
}
//----------------------------------------------------------------------
void AppManager::resumeBackup()
{
    if (m_backupJob) m_backupJob->resumeBackup();
}
//----------------------------------------------------------------------
void AppManager::onBackupProgressInternal(int filesDone, int totalFiles,
    qint64 bytesCopied, qint64 totalBytes, const QString &currentFile)
{
    emit backupProgress(filesDone, totalFiles, bytesCopied, totalBytes, currentFile);
}
//----------------------------------------------------------------------
void AppManager::clearBackupReport()
{
    m_lastReportRows.clear();
    m_lastReportFlaggedCount = 0;
    m_lastReportSummary.clear();
    emit backupReportChanged();
}
//----------------------------------------------------------------------
QString AppManager::showLastBackupReport()
{
    if (m_backupPreviewModel)
        m_backupPreviewModel->populate(m_lastReportRows, m_lastReportFlaggedCount);
    return m_lastReportSummary;
}
//----------------------------------------------------------------------
void AppManager::onBackupFinishedInternal(const BackupReport &report)
{
    // Per-file report, in K2's order: copied, moved, archived & copied,
    // conflicts, errors (BKP-F29, K2 showBackupReport)
    m_lastReportRows.clear();
    const QString archivedCopied = tr("Archived") + " & " + tr("Copied");
    auto addRows = [this](const QList<DifferenceFileEntry> &entries, const QString &status) {
        for (const DifferenceFileEntry &e : entries)
            m_lastReportRows.append({ status, e.fileName, e.folderPath, e.fileSize });
    };
    addRows(report.copied,    tr("Copied"));
    addRows(report.moved,     tr("Moved"));
    addRows(report.renamed,   archivedCopied);
    // Flat Results link: copied or moved under a new name, shown with that name (BKP-F38)
    const QString renamedStatus = (m_backupIsArchive ? tr("Moved") : tr("Copied"))
                                  + " & " + tr("Renamed");
    for (const RenamedCopy &r : report.renamedCopies)
        m_lastReportRows.append({ renamedStatus, r.newName, r.entry.folderPath, r.entry.fileSize });
    addRows(report.conflicts, tr("Conflict"));
    for (const QString &err : report.errors)
        m_lastReportRows.append({ tr("Error"), err, QString(), 0 });
    // Results Copy files whose source is missing: Error rows with the reason, counted
    // in Errors (BKP-F35)
    for (const UnavailableFile &u : report.unavailable) {
        const QString fullPath = u.entry.folderPath + QLatin1Char('/') + u.entry.fileName;
        const QString reason   = (u.reason == UnavailableReason::FolderNotFound)
                                     ? tr("Folder not found.") + QLatin1Char(' ') + fullPath
                                     : tr("File not found:") + QLatin1Char(' ') + fullPath;
        m_lastReportRows.append({ tr("Error"), reason, QString(), 0 });
    }
    const int errorTotal = report.errorCount() + report.unavailableCount();
    m_lastReportFlaggedCount = report.conflictCount() + errorTotal;
    StatusBarMessageBuilder summary;
    summary.setOperation(tr("Report"))
        .setStatus(report.wasCancelled ? tr("Cancelled") : tr("Completed"))
        .addResult(tr("Copied"),     report.copiedCount(), report.totalBytesCopied)
        .addResult(archivedCopied,   report.renamedCount());
    if (report.renamedCopyCount() > 0)   // flat Results link only (BKP-F38)
        summary.addResult(renamedStatus, report.renamedCopyCount());
    m_lastReportSummary = summary
        .addResult(tr("Conflicts"),  report.conflictCount())
        .addResult(tr("Errors"),     errorTotal)
        .build();
    emit backupReportChanged();

    const int finishedMappingId = m_runningBackupMappingId;
    m_backupJob              = nullptr;
    m_backupThread           = nullptr;
    setRunningBackupMappingId(-1);
    // A renamed copy (flat Results link, BKP-F38) is a transferred file too
    emit backupFinished(
        report.copiedCount() + (m_backupIsArchive ? 0 : report.renamedCopyCount()),
        report.movedCount()  + (m_backupIsArchive ? report.renamedCopyCount() : 0),
        report.renamedCount(),
        report.conflictCount(),
        errorTotal,
        report.totalBytesCopied,
        report.wasCancelled);

    // Record the completed run on the mapping (date + bytes transferred) so the card can
    // show "Last backup". Done for any completed (non-cancelled) run, including 0 files.
    if (!report.wasCancelled && finishedMappingId >= 0) {
        BackupMappingManager manager(m_connectionName);
        manager.setLastBackup(finishedMappingId,
                              QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd hh:mm:ss")),
                              report.totalBytesCopied);
        collection->saveMappingTableToFile();
        emit backupMappingsChanged();
    }

    // Re-scan the affected catalogs after a successful backup so the card's totals/diff
    // refresh (same rule as K2: the "Update catalogs" checkbox controls before AND after).
    // Backup only changes the target; Archive moves files out of the source, so re-scan
    // both — source first so the visible "To move" count updates, then target.
    const bool resultsCopyRun = isResultsCopyMapping(finishedMappingId);
    // Move files, even stopped: the files moved leave their original catalogs (SRS-F17)
    if (resultsCopyRun && m_backupIsArchive)
        removeMovedFilesFromCatalogs(report);
    // First run with delete when done, nothing left over (no error, unavailable file or
    // conflict): delete the link and its catalogs once the run or sequence ends;
    // otherwise keep it for a resume (BKP-F48)
    if (resultsCopyRun && m_backupAutoDelete && !report.wasCancelled && errorTotal == 0
        && report.conflictCount() == 0 && m_backupSkippedConflicts == 0)
        m_resultsLinksToDelete.append(finishedMappingId);
    if (!report.wasCancelled && (updateBeforeBackup() || resultsCopyRun) && !m_catalogUpdateForBackupRunning) {
        m_postBackupUpdateQueue.clear();
        // A results link's source is the results catalog: never rescanned (BKP-F36, F46)
        if (m_backupIsArchive && !resultsCopyRun)
            m_postBackupUpdateQueue.append(m_backupSourceDevice.ID);
        m_postBackupUpdateQueue.append(m_backupTargetDevice.ID);
        // Defer past DeviceUpdateManager's ~10 ms post-operation cleanup window (same
        // singleShot guard used in onCatalogUpdateForBackupStep) so the update runs
        // against a fully idle manager rather than erroring out.
        QTimer::singleShot(60, this, [this]() { runNextPostBackupUpdate(); });
        return;   // the next link starts once those updates have drained
    }

    if (report.wasCancelled)
        m_pendingBackupMappings.clear();
    startNextListedBackup();
}
//----------------------------------------------------------------------
void AppManager::runNextPostBackupUpdate()
{
    if (m_postBackupUpdateQueue.isEmpty()) {
        emit backupMappingsChanged();
        // Only now is the device-update manager idle again, so this is where the next
        // link of a "Run listed links" sequence can safely start (BKP-C11).
        startNextListedBackup();
        return;
    }
    const int id = m_postBackupUpdateQueue.takeFirst();
    setupDeviceUpdateManager();   // clean, idle manager
    disconnect(m_deviceUpdateManager, nullptr, this, nullptr);
    // Refresh after each catalog (on any outcome) and chain to the next one, deferring
    // past the cleanup window so the manager is idle before the next update.
    auto onDone = [this]() {
        setupDeviceUpdateManager();
        emit backupMappingsChanged();
        QTimer::singleShot(60, this, [this]() { runNextPostBackupUpdate(); });
    };
    connect(m_deviceUpdateManager, &DeviceUpdateManager::operationCompleted, this, [onDone]() { onDone(); });
    connect(m_deviceUpdateManager, &DeviceUpdateManager::operationError,     this, [onDone](const QString &) { onDone(); });
    connect(m_deviceUpdateManager, &DeviceUpdateManager::operationCancelled, this, [onDone]() { onDone(); });

    Device *dev = new Device();
    dev->ID = id;
    dev->loadDevice(m_connectionName);
    m_deviceUpdateManager->updateDeviceHierarchy(dev, collection->databaseMode, collection->folder, "update");
}
//----------------------------------------------------------------------
QVariantMap AppManager::replicateDirectories(int mappingId)
{
    QVariantMap result;
    BackupMappingManager manager(m_connectionName);
    MappingInfo mapping = manager.getMappingById(mappingId);
    if (mapping.mappingId < 0 || mappingUsesArchivedDevice(mappingId)) {
        result[QStringLiteral("error")] = tr("Link not found.");
        return result;
    }

    Device sourceDevice;
    sourceDevice.ID = mapping.sourceDeviceId;
    sourceDevice.loadDevice(m_connectionName);
    Device targetDevice;
    targetDevice.ID = mapping.targetDeviceId;
    targetDevice.loadDevice(m_connectionName);

    if (sourceDevice.type != QLatin1String("Catalog") || targetDevice.type != QLatin1String("Catalog")) {
        result[QStringLiteral("error")] = tr("Both source and target must be Catalog devices.");
        return result;
    }
    sourceDevice.updateActiveState(m_connectionName);
    targetDevice.updateActiveState(m_connectionName);
    // Results link: the folders come from the results catalog, whose path is empty;
    // its sources need not be connected (BKP-F11)
    const bool isResults = isResultsLinkType(mapping.mappingType);
    if (!sourceDevice.active && !isResults) {
        result[QStringLiteral("error")] = tr("Source not available: %1").arg(sourceDevice.name);
        return result;
    }
    if (!targetDevice.active) {
        result[QStringLiteral("error")] = tr("Target not available: %1").arg(targetDevice.name);
        return result;
    }

    DirectoryReplicator replicator(m_connectionName);
    ReplicationResult repResult;
    if (mapping.sourceDrive && !isResults) {
        repResult = replicator.replicateFromDrive(sourceDevice.path, targetDevice.path, mapping.includeEmptyDirs);
    } else {
        if (collection->databaseMode == QLatin1String("Memory"))
            sourceDevice.catalog->loadFoldersToTable();
        repResult = replicator.replicate({sourceDevice.externalID}, sourceDevice.path, targetDevice.path,
                                         mapping.includeEmptyDirs || isResults, false, isResults);
    }

    result[QStringLiteral("error")]   = QString();
    result[QStringLiteral("created")] = repResult.createdCount();
    result[QStringLiteral("skipped")] = repResult.skippedCount();
    result[QStringLiteral("errors")]  = repResult.errorCount();
    return result;
}
//----------------------------------------------------------------------
QString AppManager::exportLastBackupPreviewToCsv()
{
    if (m_lastPreviewRows.isEmpty())
        return tr("No preview data to export.");
    // Browse folder: Hosted mode has no collection folder
    const QString filePath = BackupMappingManager::exportPreviewToCsv(m_lastPreviewRows, getCollectionBrowsePath());
    if (filePath.isEmpty())
        return tr("Export failed.");
    return filePath;
}
//----------------------------------------------------------------------
QString AppManager::generateLuckyBackupProfile(const QVariantList &mappingIds)
{
    QList<int> ids;
    for (const QVariant &v : mappingIds)
        ids.append(v.toInt());

    BackupProfileGenerator generator(m_connectionName);
    const BackupProfileResult result = generator.generateProfile(ids);
    if (!result.success) {
        const QString msg = tr("Failed to generate Backup profile") + ": " + result.errorMessage;
        emit backupNotification(msg, true);
        return msg;
    }
    const QString msg = tr("Backup profile created.") + " " + result.profilePath;
    emit backupNotification(msg, false);
    return msg;
}
//----------------------------------------------------------------------
QString AppManager::getBackupSetting(const QString &key) const
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    return settings.value("BackUp/" + key).toString();
}
//----------------------------------------------------------------------
void AppManager::setBackupSetting(const QString &key, const QVariant &value)
{
    QSettings settings(collection->settingsFilePath, QSettings::IniFormat);
    settings.setValue("BackUp/" + key, value);
    settings.sync();
}
//----------------------------------------------------------------------
bool AppManager::updateBeforeBackup() const
{
    return getBackupSetting(QStringLiteral("UpdateBeforeBackup")) == QLatin1String("true");
}
//----------------------------------------------------------------------
void AppManager::setUpdateBeforeBackup(bool v)
{
    setBackupSetting(QStringLiteral("UpdateBeforeBackup"), v ? QStringLiteral("true") : QStringLiteral("false"));
    emit updateBeforeBackupChanged();
}
//----------------------------------------------------------------------
// Async: updates source catalog then target catalog for the given mapping.
// Emits catalogsForMappingPrepared() when both are done (or on error).
// runBackup() uses this internally; QML preview page calls it directly.
void AppManager::prepareCatalogsForMapping(int mappingId)
{
    if (m_catalogUpdateForBackupRunning) {
        emit catalogsForMappingPrepared(mappingId, false,
            tr("A catalog update is already in progress. Please wait and try again."));
        return;
    }

    if (mappingUsesArchivedDevice(mappingId)) {   // hidden link (DAR-F11)
        emit catalogsForMappingPrepared(mappingId, false, tr("Mapping not found."));
        return;
    }

    BackupMappingManager manager(m_connectionName);
    MappingInfo mapping = manager.getMappingById(mappingId);
    if (mapping.mappingId < 0) {
        emit catalogsForMappingPrepared(mappingId, false, tr("Mapping not found."));
        return;
    }

    Device sourceDevice;
    sourceDevice.ID = mapping.sourceDeviceId;
    sourceDevice.loadDevice(m_connectionName);
    Device targetDevice;
    targetDevice.ID = mapping.targetDeviceId;
    targetDevice.loadDevice(m_connectionName);

    m_pendingCatalogUpdateMappingId    = mappingId;
    m_pendingCatalogUpdateSourceDevice = sourceDevice;
    m_pendingCatalogUpdateTargetDevice = targetDevice;
    m_backupCatalogUpdatePhase         = BackupCatalogUpdatePhase::UpdatingSource;
    m_catalogUpdateForBackupRunning    = true;
    emit catalogUpdateForBackupRunningChanged();

    // A Results Copy source is the results catalog (empty path): never rescanned,
    // only the target is refreshed (BKP-F36)
    if (isResultsLinkType(mapping.mappingType))
        m_backupCatalogUpdatePhase = BackupCatalogUpdatePhase::UpdatingTarget;

    setupCatalogUpdateForBackupConnections();

    Device *dev = new Device();
    *dev = (m_backupCatalogUpdatePhase == BackupCatalogUpdatePhase::UpdatingTarget)
               ? m_pendingCatalogUpdateTargetDevice : m_pendingCatalogUpdateSourceDevice;
    m_deviceUpdateManager->updateDeviceHierarchy(dev, collection->databaseMode, collection->folder, "update");
}
//----------------------------------------------------------------------
void AppManager::setupCatalogUpdateForBackupConnections()
{
    if (!m_deviceUpdateManager)
        setupDeviceUpdateManager();
    disconnect(m_deviceUpdateManager, nullptr, this, nullptr);

    // Route catalog-update progress to the backup-specific status text so the Backup
    // page can show the same StatusBarMessageBuilder messages as other screens. Wire
    // this explicitly (not via setupDeviceUpdateManager) so it is deterministic even
    // if a device/create update ran earlier and pointed the progress manager elsewhere.
    if (!m_catalogProgressManager)
        m_catalogProgressManager = new CatalogProgressManager(this);
    disconnect(m_catalogProgressManager, nullptr, this, nullptr);
    connect(m_catalogProgressManager, &CatalogProgressManager::statusMessageChanged,
            this, [this](const QString &message, int /*timeout*/) {
                m_catalogUpdateForBackupStatusText = message;
                emit catalogUpdateForBackupStatusChanged();
            });
    m_deviceUpdateManager->setCatalogProgressManager(m_catalogProgressManager);

    connect(m_deviceUpdateManager, &DeviceUpdateManager::operationCompleted,
            this, &AppManager::onCatalogUpdateForBackupStep);

    auto onFail = [this](const QString &error) {
        m_catalogUpdateForBackupRunning = false;
        m_catalogUpdateForBackupStatusText.clear();
        m_backupCatalogUpdatePhase      = BackupCatalogUpdatePhase::None;
        m_pendingBackupAfterUpdate      = -1;
        int id                          = m_pendingCatalogUpdateMappingId;
        m_pendingCatalogUpdateMappingId = -1;
        setupDeviceUpdateManager();
        emit catalogUpdateForBackupRunningChanged();
        emit catalogUpdateForBackupStatusChanged();
        emit catalogsForMappingPrepared(id, false, error);

        // If a preview was waiting on this update, report it as a failed preview so the
        // Backup page clears and the Preview page does not open.
        if (m_previewAfterUpdateMappingId == id) {
            m_previewAfterUpdateMappingId = -1;
            if (!error.isEmpty())
                emit backupNotification(error, true);
            emit backupPreviewReady(id, false, false);
        }
    };
    connect(m_deviceUpdateManager, &DeviceUpdateManager::operationError,     this, onFail);
    connect(m_deviceUpdateManager, &DeviceUpdateManager::operationCancelled, this,
            [onFail]() { onFail(QString()); });
}
//----------------------------------------------------------------------
void AppManager::onCatalogUpdateForBackupStep()
{
    if (m_backupCatalogUpdatePhase == BackupCatalogUpdatePhase::UpdatingSource) {
        // Source done — update target next.
        // DeviceUpdateManager defers cleanup ~10 ms after operationCompleted; delay
        // past that window so the manager is fully reset before the next operation.
        m_backupCatalogUpdatePhase = BackupCatalogUpdatePhase::UpdatingTarget;
        QTimer::singleShot(50, this, [this]() {
            Device *dev = new Device();
            *dev = m_pendingCatalogUpdateTargetDevice;
            m_deviceUpdateManager->updateDeviceHierarchy(dev, collection->databaseMode, collection->folder, "update");
        });
        return;
    }

    // Both catalogs updated — reload device data then continue
    m_backupCatalogUpdatePhase = BackupCatalogUpdatePhase::None;
    m_pendingCatalogUpdateSourceDevice.loadDevice(m_connectionName);
    m_pendingCatalogUpdateTargetDevice.loadDevice(m_connectionName);

    int id                          = m_pendingCatalogUpdateMappingId;
    m_pendingCatalogUpdateMappingId = -1;
    int pendingBackup               = m_pendingBackupAfterUpdate;
    m_pendingBackupAfterUpdate      = -1;
    m_catalogUpdateForBackupRunning = false;
    m_catalogUpdateForBackupStatusText.clear();   // backup/archive run shows its own progress next

    setupDeviceUpdateManager();  // restore normal catalog/device connections
    emit catalogUpdateForBackupRunningChanged();
    emit catalogUpdateForBackupStatusChanged();
    emit catalogsForMappingPrepared(id, true, QString());

    if (pendingBackup >= 0)
        executeBackupJob(pendingBackup);
    else if (m_previewAfterUpdateMappingId == id) {
        // Preview flow: catalogs are updated — now run the (cancellable) compare, then
        // backupPreviewReady opens the Preview page.
        m_previewAfterUpdateMappingId = -1;
        runPreviewCompare(id);
    }
}

