#include "devicelistmodel.h"
#include "core/device.h"
#include <QDebug>
#include <QLocale>
#include <algorithm>
#include <functional>
#include <qdatetime.h>

DeviceListModel::DeviceListModel(QObject *parent)
    : QAbstractListModel(parent)
{
    loadDevicesFromDatabase();
}

int DeviceListModel::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED(parent)
    return m_devices.count();
}

QVariant DeviceListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_devices.count()) {
        return QVariant();
    }

    const DeviceItem &device = m_devices.at(index.row());

    switch (role) {
    case TypeRole:
        return device.type;
    case NameRole:
        return device.name;
    case DescriptionRole:
        return device.description;
    case IsActiveRole:
        return device.isActive;
    case DeviceIdRole:
        return device.id;
    case LevelRole:
        return device.level;
    case HasChildrenRole:
        return device.hasChildren;
    case IsCollapsedRole:
        return device.isCollapsed;
    case GroupIdRole:
        return device.groupId;
    case ExternalIdRole:
        return device.externalId;
    case SingleCatalogIdRole:
        return device.singleCatalogId;
    case SearchResultsRole:
        return device.isSearchResults;
    case ArchivedRole:
        return device.isArchived;
    default:
        return QVariant();
    }
}

QHash<int, QByteArray> DeviceListModel::roleNames() const
{
    QHash<int, QByteArray> roles;
    roles[TypeRole] = "type";
    roles[NameRole] = "name";
    roles[DescriptionRole] = "description";
    roles[IsActiveRole] = "isActive";
    roles[DeviceIdRole] = "deviceId";
    roles[LevelRole] = "level";
    roles[HasChildrenRole] = "hasChildren";
    roles[IsCollapsedRole] = "isCollapsed";
    roles[GroupIdRole] = "groupId";
    roles[ExternalIdRole] = "externalId";
    roles[SingleCatalogIdRole] = "singleCatalogId";
    roles[SearchResultsRole] = "isSearchResults";
    roles[ArchivedRole] = "isArchived";
    return roles;
}

QString DeviceListModel::formatDescription(const DeviceItem &device) const
{
    QLocale locale;
    QStringList lines;

    // Built from whichever parts the device actually has, rather than only when
    // it holds files: a Storage with no catalog under it still knows its own
    // space, and used to show an empty second line because the file count gated
    // everything below it.
    QStringList parts;

    // Reported even when the device holds nothing: an empty catalog is a fact
    // worth showing ("0 files · 0 bytes"), and gating on a non-zero count left
    // its card with a blank second line, indistinguishable from a card whose
    // counts had simply never been computed.
    // The word goes through tr() and is the bare "files" - the same source text
    // the Devices card and the Backup form already ship, so it resolves to a
    // translation that exists in every language (SEL-C10). Not tr("%1 files"):
    // that would be a new source string for wording K3 already has.
    QString filesPart = QString("%1 %2").arg(locale.toString(device.totalFileCount),
                                             tr("files"));
    filesPart += QString(" · %1").arg(locale.formattedDataSize(device.totalFileSize));
    parts << filesPart;

    // Space details — Storage and Virtual only, and independent of the file count.
    // Used space alone: with the total appended as well, the line wrapped onto a
    // second row at the default card size, which is what SEL-F8 recovers.
    if ((device.type == "Storage" || device.type == "Virtual") && device.totalSpace > 0) {
        qint64 usedSpace = device.totalSpace - device.freeSpace;
        parts << locale.formattedDataSize(usedSpace);
    }

    if (!parts.isEmpty())
        lines << parts.join(QStringLiteral("  · "));

    return lines.join("\n");
}

void DeviceListModel::refreshData()
{
    emit refreshStarted();

    beginResetModel();

    // Clear existing data
    m_devices.clear();
    m_lastError.clear();

    // Reload from database
    loadDevicesFromDatabase();

    endResetModel();

    int newCount = m_devices.count();
    m_lastRefresh = QDateTime::currentDateTime();

    if (!m_lastError.isEmpty()) {
        emit refreshFailed(m_lastError);
        qWarning() << "DeviceListModel refresh failed:" << m_lastError;
    } else {
        emit refreshCompleted(newCount);
    }
}

void DeviceListModel::refreshDataSilently()
{
    // Refresh without emitting UI notification signals
    beginResetModel();
    m_devices.clear();
    loadDevicesFromDatabase();
    endResetModel();
    m_lastRefresh = QDateTime::currentDateTime();
}

bool DeviceListModel::hasData() const
{
    return !m_devices.isEmpty();
}

QString DeviceListModel::getRefreshStatus() const
{
    if (!m_lastError.isEmpty()) {
        return QString("Error: %1").arg(m_lastError);
    }

    if (m_lastRefresh.isValid()) {
        return QString("Last updated: %1").arg(m_lastRefresh.toString("hh:mm:ss"));
    }

    return "Not loaded";
}

void DeviceListModel::loadFromConnection(const QString &connectionName)
{
    m_connectionName = connectionName;
    refreshDataSilently();
}
//----------------------------------------------------------------------
void DeviceListModel::setIncludeCollectionRoot(bool value)
{
    m_includeCollectionRoot = value;
}
//----------------------------------------------------------------------
void DeviceListModel::clear()
{
    m_connectionName.clear();
    beginResetModel();
    m_devices.clear();
    endResetModel();
}
//----------------------------------------------------------------------
void DeviceListModel::loadDevicesFromDatabase()
{
    const QList<Device::DeviceTreeNode> nodes = Device::loadDeviceTree(m_connectionName);
    if (nodes.isEmpty() && !m_includeCollectionRoot) {
        // Could be a genuine empty collection or a DB error — either way nothing to show.
        // loadDeviceTree already logs a warning on query failure.
        return;
    }

    // Build parent → children map from the DFS-ordered core result.
    // We preserve the already-correct DFS order by building an ordered list per parent.
    QMap<int, QList<DeviceItem>> childrenOf;
    for (const Device::DeviceTreeNode &node : nodes) {
        DeviceItem dev;
        dev.id             = node.id;
        dev.name           = node.name;
        dev.type           = node.type;
        dev.groupId        = node.groupId;
        dev.externalId     = node.externalId;
        dev.totalFileSize  = node.totalFileSize;
        dev.totalFileCount = node.totalFileCount;
        dev.totalSpace     = node.totalSpace;
        dev.freeSpace      = node.freeSpace;
        dev.isActive       = node.isActive;
        dev.isArchived     = node.isArchived;
        dev.isSearchResults = node.catalogSourceType == Catalog::SOURCE_SEARCH_RESULTS;
        childrenOf[node.parentId].append(dev);
    }

    // Devices listed under the active / inactive filter: those matching it, and
    // the parents of a listed device whatever their own status (SEL-F14). Decided
    // on the whole tree, before collapse, so a collapsed parent is kept too.
    const bool filterActive = m_activeFilter != ActiveFilter::All;
    QSet<int> listedIds;
    std::function<bool(int)> collectListed = [&](int parentId) {
        bool anyListed = false;
        for (const DeviceItem &dev : std::as_const(childrenOf[parentId])) {
            if (dev.isArchived && !m_showArchived)
                continue; // not listed, so it keeps no parent listed either
            const bool childListed = collectListed(dev.id);
            const bool matches = dev.type != QLatin1String("Virtual")
                && dev.isActive == (m_activeFilter == ActiveFilter::ActiveOnly);
            if (childListed || matches) {
                listedIds.insert(dev.id);
                anyListed = true;
            }
        }
        return anyListed;
    };
    if (filterActive)
        collectListed(0);
    auto isListed = [&](const DeviceItem &dev) {
        if (dev.isArchived && !m_showArchived)
            return false;
        // Only here, after the status filter: a device kept because of a hidden
        // catalog stays listed (SEL-F19)
        if (m_hideCatalogs && dev.type == QLatin1String("Catalog"))
            return false;
        return !filterActive || listedIds.contains(dev.id);
    };

    // Depth-first traversal → flat list in correct visual order with levels.
    // Children are visited when:
    //   1. device is NOT in m_collapsedIds (explicit collapse wins over everything), AND
    //   2. device IS in m_expandedIds (explicit expand overrides level), OR level allows it
    std::function<void(int, int)> traverse = [&](int parentId, int level) {
        for (DeviceItem &dev : childrenOf[parentId]) {
            if (!isListed(dev))
                continue;
            dev.level       = level;
            // Only children that can be shown, so no expand button leads to nothing
            const QList<DeviceItem> allChildren = childrenOf.value(dev.id);
            dev.hasChildren = std::any_of(allChildren.cbegin(), allChildren.cend(), isListed);

            // Counted here, on every child, so a collapsed card or a list
            // filter does not change the answer (EXP-F27).
            if (dev.type == QLatin1String("Storage")) {
                int catalogCount = 0;
                for (const DeviceItem &child : allChildren) {
                    if (child.type == QLatin1String("Catalog") && !child.isArchived) { // DAR-F25
                        ++catalogCount;
                        dev.singleCatalogId = child.id;
                    }
                }
                if (catalogCount != 1)
                    dev.singleCatalogId = 0;
            }

            bool explicitlyCollapsed = m_collapsedIds.contains(dev.id);
            bool explicitlyExpanded  = m_expandedIds.contains(dev.id);
            bool levelAllows         = (m_maxLevel == -1) || (level < m_maxLevel);
            bool recurse             = !explicitlyCollapsed && (explicitlyExpanded || levelAllows);

            dev.isCollapsed = dev.hasChildren && !recurse;
            dev.description = formatDescription(dev);
            m_devices.append(dev);
            if (recurse)
                traverse(dev.id, level + 1);
        }
    };
    traverse(0, 0);

    if (m_includeCollectionRoot) {
        DeviceItem root;
        root.id           = 0;
        root.level        = 0;
        root.name         = tr("Collection");
        root.type         = "Virtual";
        root.isActive     = true;
        root.hasChildren  = !m_devices.isEmpty();
        root.isCollapsed  = false;
        m_devices.prepend(root);
    }
}
//----------------------------------------------------------------------
void DeviceListModel::setActiveFilter(ActiveFilter filter)
{
    if (m_activeFilter == filter)
        return;
    m_activeFilter = filter;
    refreshData(); // reads the stored status, never probes the drives (SEL-C16)
}
//----------------------------------------------------------------------
void DeviceListModel::setHideCatalogs(bool hide)
{
    if (m_hideCatalogs == hide)
        return;
    m_hideCatalogs = hide;
    refreshData();
}
//----------------------------------------------------------------------
void DeviceListModel::setShowArchived(bool show)
{
    if (m_showArchived == show)
        return;
    m_showArchived = show;
    refreshData();
}
//----------------------------------------------------------------------
void DeviceListModel::setMaxLevel(int level)
{
    m_maxLevel = level;
    refreshData();
}
//----------------------------------------------------------------------
void DeviceListModel::clearCollapsedUpToLevel(int maxLevel)
{
    if (maxLevel == -1) {
        m_collapsedIds.clear();
        return;
    }
    // A device at level L has children at L+1. Remove it from m_collapsedIds
    // when the new level allows L+1, i.e. when L < maxLevel.
    for (const DeviceItem &dev : m_devices) {
        if (dev.level < maxLevel)
            m_collapsedIds.remove(dev.id);
    }
}
//----------------------------------------------------------------------
void DeviceListModel::collapseDevice(int deviceId)
{
    m_collapsedIds.insert(deviceId);
    m_expandedIds.remove(deviceId);
    refreshData();
}
//----------------------------------------------------------------------
void DeviceListModel::expandDevice(int deviceId)
{
    m_expandedIds.insert(deviceId);
    m_collapsedIds.remove(deviceId);
    refreshData();
}
